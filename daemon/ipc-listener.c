#include "ipc-listener.h"
#include "duc-log.h"
#include <string.h>
#include <unistd.h>
#include <sys/un.h>
#include <sys/stat.h>

#define DUC_IPC_MAX_CONNECTIONS 128

typedef struct {
    uint8_t *data;
    size_t len;
    size_t sent;
} WriteBuf;

struct _DucIpcConnection {
    DucIpcListener *listener;
    GSocket *socket;
    GSource *source;
    uint8_t read_buf[DUC_IPC_MAX_MSG];
    size_t read_offset;
    gboolean header_done;
    gboolean writing;
    GQueue *outbox;
    uint32_t remote_id;
};

typedef struct {
    uint32_t first;
    uint32_t last;
    DucIpcHandlerFunc handler;
    gpointer user_data;
} HandlerEntry;

struct _DucIpcListener {
    char *socket_path;
    GSocket *listen_socket;
    GSource *accept_source;
    GPtrArray *handlers;
    GPtrArray *connections;
    GMainContext *context;
};

static gboolean on_accept(GSocket *socket, GIOCondition condition, gpointer user_data);
static gboolean on_connection_data(GSocket *socket, GIOCondition condition, gpointer user_data);
static void connection_cleanup(DucIpcConnection *conn);
static gboolean try_process_message(DucIpcConnection *conn);
static void dispatch_message(DucIpcConnection *conn, uint32_t type, uint32_t id, JsonNode *params);
static gboolean try_flush_outbox(DucIpcConnection *conn);
static void write_buf_free(gpointer ptr);

DucIpcListener *duc_ipc_listener_new(const char *socket_path)
{
    DucIpcListener *listener = g_new0(DucIpcListener, 1);
    listener->socket_path = g_strdup(socket_path);
    listener->handlers = g_ptr_array_new_with_free_func(g_free);
    listener->connections = g_ptr_array_new_with_free_func(NULL);
    return listener;
}

gboolean duc_ipc_listener_start(DucIpcListener *listener, GMainContext *context)
{
    GError *error = NULL;
    GSocketAddress *address;

    unlink(listener->socket_path);

    listener->context = context;

    listener->listen_socket = g_socket_new(G_SOCKET_FAMILY_UNIX, G_SOCKET_TYPE_STREAM, G_SOCKET_PROTOCOL_DEFAULT, &error);
    if (!listener->listen_socket) {
        duc_error("Failed to create socket: %s", error->message);
        g_error_free(error);
        return FALSE;
    }

    address = g_unix_socket_address_new(listener->socket_path);
    if (!g_socket_bind(listener->listen_socket, address, FALSE, &error)) {
        duc_error("Failed to bind socket %s: %s", listener->socket_path, error->message);
        g_error_free(error);
        g_object_unref(listener->listen_socket);
        return FALSE;
    }

    if (!g_socket_listen(listener->listen_socket, &error)) {
        duc_error("Failed to listen on socket: %s", error->message);
        g_error_free(error);
        g_object_unref(listener->listen_socket);
        return FALSE;
    }

    g_socket_set_blocking(listener->listen_socket, FALSE);

    listener->accept_source = g_socket_create_source(listener->listen_socket, G_IO_IN, NULL);
    g_source_set_callback(listener->accept_source, (GSourceFunc)on_accept, listener, NULL);
    g_source_attach(listener->accept_source, context);

    chmod(listener->socket_path, 0777);

    duc_info("IPC listener started on %s", listener->socket_path);
    return TRUE;
}

void duc_ipc_listener_register(DucIpcListener *listener, uint32_t msg_type, DucIpcHandlerFunc handler, gpointer user_data)
{
    HandlerEntry *entry = g_new0(HandlerEntry, 1);
    entry->first = msg_type;
    entry->last = msg_type;
    entry->handler = handler;
    entry->user_data = user_data;
    g_ptr_array_add(listener->handlers, entry);
}

void duc_ipc_listener_register_range(DucIpcListener *listener, uint32_t first, uint32_t last, DucIpcHandlerFunc handler, gpointer user_data)
{
    HandlerEntry *entry = g_new0(HandlerEntry, 1);
    entry->first = first;
    entry->last = last;
    entry->handler = handler;
    entry->user_data = user_data;
    g_ptr_array_add(listener->handlers, entry);
}

void duc_ipc_listener_broadcast(DucIpcListener *listener, uint32_t type, JsonNode *payload)
{
    for (uint32_t i = 0; i < listener->connections->len; i++) {
        DucIpcConnection *conn = g_ptr_array_index(listener->connections, i);
        duc_ipc_connection_send(conn, type, 0, DUC_IPC_FLAG_EVENT, payload);
    }
}

void duc_ipc_listener_free(DucIpcListener *listener)
{
    if (!listener) return;

    for (uint32_t i = 0; i < listener->connections->len; i++) {
        DucIpcConnection *conn = g_ptr_array_index(listener->connections, i);
        connection_cleanup(conn);
    }
    g_ptr_array_unref(listener->connections);

    if (listener->accept_source) {
        g_source_destroy(listener->accept_source);
        g_source_unref(listener->accept_source);
    }
    if (listener->listen_socket) {
        g_socket_close(listener->listen_socket, NULL);
        g_object_unref(listener->listen_socket);
    }

    unlink(listener->socket_path);
    g_free(listener->socket_path);
    g_ptr_array_unref(listener->handlers);
    g_free(listener);
}

static gboolean on_accept(GSocket *socket, GIOCondition condition, gpointer user_data)
{
    DucIpcListener *listener = user_data;
    GError *error = NULL;
    GSocket *client_socket;

    if (condition & (G_IO_HUP | G_IO_ERR))
        return G_SOURCE_CONTINUE;

    client_socket = g_socket_accept(socket, NULL, NULL);
    if (!client_socket) {
        return G_SOURCE_CONTINUE;
    }

    if (listener->connections->len >= DUC_IPC_MAX_CONNECTIONS) {
        duc_warn("Max connections reached, rejecting");
        g_object_unref(client_socket);
        return G_SOURCE_CONTINUE;
    }

    DucIpcConnection *conn = g_new0(DucIpcConnection, 1);
    conn->listener = listener;
    conn->socket = client_socket;
    conn->outbox = g_queue_new();
    conn->read_offset = 0;
    conn->header_done = FALSE;

    g_socket_set_blocking(client_socket, FALSE);

    conn->source = g_socket_create_source(client_socket, G_IO_IN | G_IO_OUT | G_IO_HUP | G_IO_ERR, NULL);
    g_source_set_callback(conn->source, (GSourceFunc)on_connection_data, conn, NULL);
    g_source_attach(conn->source, listener->context);

    g_ptr_array_add(listener->connections, conn);
    duc_debug("New IPC connection accepted");

    return G_SOURCE_CONTINUE;
}

static gboolean on_connection_data(GSocket *socket, GIOCondition condition, gpointer user_data)
{
    DucIpcConnection *conn = user_data;

    if (condition & (G_IO_HUP | G_IO_ERR)) {
        connection_cleanup(conn);
        return G_SOURCE_REMOVE;
    }

    if (condition & G_IO_IN) {
        gssize ret = g_socket_receive(conn->socket, conn->read_buf + conn->read_offset,
                                       sizeof(conn->read_buf) - conn->read_offset, NULL, NULL);
        if (ret > 0) {
            conn->read_offset += ret;
            while (try_process_message(conn)) {
            }
        } else if (ret == 0) {
            connection_cleanup(conn);
            return G_SOURCE_REMOVE;
        }
    }

    if (condition & G_IO_OUT) {
        try_flush_outbox(conn);
    }

    return G_SOURCE_CONTINUE;
}

static gboolean try_process_message(DucIpcConnection *conn)
{
    size_t hdr_size = sizeof(struct duc_ipc_header);

    if (!conn->header_done) {
        if (conn->read_offset < hdr_size)
            return FALSE;

        struct duc_ipc_header *hdr = (struct duc_ipc_header *)conn->read_buf;
        if (hdr->magic != DUC_IPC_MAGIC) {
            duc_warn("Bad magic from IPC client");
            connection_cleanup(conn);
            return FALSE;
        }

        if (hdr->payload_len > DUC_IPC_MAX_MSG - hdr_size) {
            duc_warn("Payload too large: %u", hdr->payload_len);
            connection_cleanup(conn);
            return FALSE;
        }

        conn->header_done = TRUE;
        memcpy(&conn->read_buf[hdr_size], conn->read_buf + hdr_size, conn->read_offset - hdr_size);
    }

    struct duc_ipc_header *hdr = (struct duc_ipc_header *)conn->read_buf;
    size_t total = hdr_size + hdr->payload_len;

    if (conn->read_offset < total)
        return FALSE;

    JsonNode *params = NULL;
    if (hdr->payload_len > 0) {
        char *payload = g_malloc0(hdr->payload_len + 1);
        memcpy(payload, conn->read_buf + hdr_size, hdr->payload_len);
        payload[hdr->payload_len] = '\0';

        JsonParser *parser = json_parser_new();
        if (json_parser_load_from_data(parser, payload, hdr->payload_len, NULL))
            params = json_node_copy(json_parser_get_root(parser));
        g_object_unref(parser);
        g_free(payload);
    }

    dispatch_message(conn, hdr->type, hdr->id, params);

    if (params)
        json_node_unref(params);

    size_t remaining = conn->read_offset - total;
    if (remaining > 0)
        memmove(conn->read_buf, conn->read_buf + total, remaining);
    conn->read_offset = remaining;
    conn->header_done = FALSE;

    return TRUE;
}

static void dispatch_message(DucIpcConnection *conn, uint32_t type, uint32_t id, JsonNode *params)
{
    DucIpcListener *listener = conn->listener;

    for (uint32_t i = 0; i < listener->handlers->len; i++) {
        HandlerEntry *entry = g_ptr_array_index(listener->handlers, i);
        if (type >= entry->first && type <= entry->last) {
            entry->handler(conn, type, id, params, entry->user_data);
            return;
        }
    }

    JsonBuilder *builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "success");
    json_builder_add_boolean_value(builder, FALSE);
    json_builder_set_member_name(builder, "error");
    json_builder_add_string_value(builder, "Unhandled message type");
    json_builder_end_object(builder);
    JsonNode *resp = json_builder_get_root(builder);
    duc_ipc_connection_send(conn, type, id, DUC_IPC_FLAG_RESPONSE | DUC_IPC_FLAG_ERROR, resp);
    json_node_unref(resp);
    g_object_unref(builder);
}

gboolean duc_ipc_connection_send(DucIpcConnection *conn, uint32_t type, uint32_t id, uint32_t flags, JsonNode *payload)
{
    gchar *json_str = NULL;
    size_t json_len = 0;

    if (payload) {
        JsonGenerator *gen = json_generator_new();
        json_generator_set_root(gen, payload);
        json_str = json_generator_to_data(gen, &json_len);
        g_object_unref(gen);
    } else {
        json_str = g_strdup("");
        json_len = 0;
    }

    size_t hdr_size = sizeof(struct duc_ipc_header);
    size_t total = hdr_size + json_len;

    struct duc_ipc_header hdr;
    hdr.magic = DUC_IPC_MAGIC;
    hdr.type = type;
    hdr.id = id;
    hdr.flags = flags;
    hdr.payload_len = (uint32_t)json_len;
    hdr.pad = 0;

    uint8_t *msg = g_malloc(total);
    memcpy(msg, &hdr, hdr_size);
    memcpy(msg + hdr_size, json_str, json_len);

    WriteBuf *wbuf = g_new(WriteBuf, 1);
    wbuf->data = msg;
    wbuf->len = total;
    wbuf->sent = 0;

    g_queue_push_tail(conn->outbox, wbuf);
    try_flush_outbox(conn);

    g_free(json_str);
    return TRUE;
}

static gboolean try_flush_outbox(DucIpcConnection *conn)
{
    while (!g_queue_is_empty(conn->outbox)) {
        WriteBuf *wbuf = g_queue_peek_head(conn->outbox);
        GError *error = NULL;

        gssize ret = g_socket_send(conn->socket, wbuf->data + wbuf->sent,
                                    wbuf->len - wbuf->sent, NULL, &error);
        if (ret > 0) {
            wbuf->sent += ret;
            if (wbuf->sent >= wbuf->len) {
                g_queue_pop_head(conn->outbox);
                write_buf_free(wbuf);
            }
        } else {
            if (error) {
                if (!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_WOULD_BLOCK)) {
                    duc_error("Send error: %s", error->message);
                    g_error_free(error);
                    connection_cleanup(conn);
                    return FALSE;
                }
                g_error_free(error);
            }
            return FALSE;
        }
    }
    return TRUE;
}

void duc_ipc_connection_close(DucIpcConnection *conn)
{
    connection_cleanup(conn);
}

static void connection_cleanup(DucIpcConnection *conn)
{
    if (!conn) return;

    if (conn->source) {
        g_source_destroy(conn->source);
        g_source_unref(conn->source);
    }
    if (conn->socket) {
        g_socket_close(conn->socket, NULL);
        g_object_unref(conn->socket);
    }

    if (conn->listener) {
        DucIpcListener *listener = conn->listener;
        for (uint32_t i = 0; i < listener->connections->len; i++) {
            if (g_ptr_array_index(listener->connections, i) == conn) {
                g_ptr_array_remove_index(listener->connections, i);
                break;
            }
        }
    }

    while (!g_queue_is_empty(conn->outbox)) {
        write_buf_free(g_queue_pop_head(conn->outbox));
    }
    g_queue_free(conn->outbox);
    g_free(conn);
}

static void write_buf_free(gpointer ptr)
{
    WriteBuf *wbuf = ptr;
    g_free(wbuf->data);
    g_free(wbuf);
}
