#include "duc-ipc-client.h"
#include "duc-log.h"
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>

DucIPCConnection *
duc_ipc_connect(const char *socket_path) {
    DucIPCConnection *conn = g_new0(DucIPCConnection, 1);
    conn->fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (conn->fd < 0) {
        duc_error("Failed to create socket: %s", strerror(errno));
        g_free(conn);
        return NULL;
    }

    memset(&conn->addr, 0, sizeof(conn->addr));
    conn->addr.sun_family = AF_UNIX;
    strncpy(conn->addr.sun_path, socket_path, sizeof(conn->addr.sun_path) - 1);

    if (connect(conn->fd, (struct sockaddr *)&conn->addr,
                sizeof(conn->addr)) < 0) {
        duc_error("Failed to connect to %s: %s", socket_path, strerror(errno));
        close(conn->fd);
        g_free(conn);
        return NULL;
    }

    strncpy(conn->socket_path, socket_path, sizeof(conn->socket_path) - 1);
    conn->next_id = 1;
    duc_info("Connected to %s (fd=%d)", socket_path, conn->fd);
    return conn;
}

void
duc_ipc_disconnect(DucIPCConnection *conn) {
    if (!conn) return;
    if (conn->fd >= 0) close(conn->fd);
    duc_info("Disconnected from %s", conn->socket_path);
    g_free(conn);
}

int
duc_ipc_send(DucIPCConnection *conn, uint32_t type,
             const char *payload, uint32_t payload_len) {
    if (!conn || conn->fd < 0) return -1;

    struct duc_ipc_header hdr = {
        .magic       = DUC_IPC_MAGIC,
        .type        = type,
        .id          = conn->next_id++,
        .flags       = 0,
        .payload_len = payload_len,
        .pad         = 0,
    };

    struct iovec iov[2];
    iov[0].iov_base = &hdr;
    iov[0].iov_len  = sizeof(hdr);
    iov[1].iov_base = (void *)payload;
    iov[1].iov_len  = payload_len;

    struct msghdr msg = {0};
    msg.msg_iov    = iov;
    msg.msg_iovlen = payload ? 2 : 1;

    ssize_t ret = sendmsg(conn->fd, &msg, MSG_NOSIGNAL);
    if (ret < 0) {
        duc_error("sendmsg failed: %s", strerror(errno));
        return -1;
    }
    return 0;
}

int
duc_ipc_send_json(DucIPCConnection *conn, uint32_t type,
                  JsonBuilder *builder) {
    g_autoptr(JsonNode) root = json_builder_get_root(builder);
    g_autoptr(JsonGenerator) gen = json_generator_new();
    json_generator_set_root(gen, root);
    g_autofree char *text = json_generator_to_data(gen, NULL);
    if (!text) return -1;
    return duc_ipc_send(conn, type, text, strlen(text));
}

char *
duc_ipc_recv(DucIPCConnection *conn, uint32_t *out_type,
             uint32_t *out_id, uint32_t *out_flags, size_t *out_len) {
    if (!conn || conn->fd < 0) return NULL;

    struct duc_ipc_header hdr;
    ssize_t ret = recv(conn->fd, &hdr, sizeof(hdr), MSG_WAITALL);
    if (ret != sizeof(hdr)) {
        if (ret < 0) duc_error("recv header failed: %s", strerror(errno));
        else duc_error("recv header truncated: %zd", ret);
        return NULL;
    }

    if (hdr.magic != DUC_IPC_MAGIC) {
        duc_error("bad magic: 0x%x", hdr.magic);
        return NULL;
    }

    if (out_type)  *out_type  = hdr.type;
    if (out_id)    *out_id    = hdr.id;
    if (out_flags) *out_flags = hdr.flags;

    char *payload = NULL;
    if (hdr.payload_len > 0 && hdr.payload_len < DUC_IPC_MAX_MSG) {
        payload = g_malloc(hdr.payload_len + 1);
        ret = recv(conn->fd, payload, hdr.payload_len, MSG_WAITALL);
        if (ret != (ssize_t)hdr.payload_len) {
            g_free(payload);
            duc_error("recv payload truncated: %zd != %u", ret, hdr.payload_len);
            return NULL;
        }
        payload[hdr.payload_len] = '\0';
    }

    if (out_len) *out_len = hdr.payload_len;
    return payload;
}

char *
duc_ipc_request(DucIPCConnection *conn, uint32_t type,
                const char *payload, uint32_t payload_len) {
    if (duc_ipc_send(conn, type, payload, payload_len) < 0)
        return NULL;

    uint32_t rtype, rid, rflags;
    size_t rlen;
    char *response = duc_ipc_recv(conn, &rtype, &rid, &rflags, &rlen);

    if (!response) return NULL;
    if (rflags & DUC_IPC_FLAG_ERROR) {
        duc_warn("IPC error: %s", response ? response : "unknown");
        g_free(response);
        return NULL;
    }

    return response;
}

char *
duc_ipc_request_json(DucIPCConnection *conn, uint32_t type,
                     JsonBuilder *builder) {
    g_autoptr(JsonNode) root = json_builder_get_root(builder);
    g_autoptr(JsonGenerator) gen = json_generator_new();
    json_generator_set_root(gen, root);
    g_autofree char *text = json_generator_to_data(gen, NULL);
    if (!text) return NULL;
    return duc_ipc_request(conn, type, text, strlen(text));
}
