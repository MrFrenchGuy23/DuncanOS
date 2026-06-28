#include "ipc.h"
#include "workspace.h"
#include "xdg_shell.h"
#include <duc-log.h>
#include <duc-ipc.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <unistd.h>

static const char *ipc_type_name(uint32_t type) {
    switch (type) {
    case DUC_IPC_PING: return "PING";
    case DUC_IPC_GET_VERSION: return "GET_VERSION";
    case DUC_IPC_WINDOW_LIST: return "WINDOW_LIST";
    case DUC_IPC_WINDOW_FOCUS: return "WINDOW_FOCUS";
    case DUC_IPC_WINDOW_CLOSE: return "WINDOW_CLOSE";
    case DUC_IPC_WORKSPACE_LIST: return "WORKSPACE_LIST";
    case DUC_IPC_WORKSPACE_SWITCH: return "WORKSPACE_SWITCH";
    case DUC_IPC_WORKSPACE_CREATE: return "WORKSPACE_CREATE";
    case DUC_IPC_WORKSPACE_REMOVE: return "WORKSPACE_REMOVE";
    case DUC_IPC_WORKSPACE_RENAME: return "WORKSPACE_RENAME";
    case DUC_IPC_WORKSPACE_MOVE_WINDOW: return "WORKSPACE_MOVE_WINDOW";
    case DUC_IPC_OUTPUT_LIST: return "OUTPUT_LIST";
    case DUC_IPC_INPUT_LIST: return "INPUT_LIST";
    default: return "UNKNOWN";
    }
}

static void ipc_client_disconnect(struct duc_ipc_client *client) {
    if (!client) return;
    duc_info("IPC client disconnected (fd=%d)", client->fd);
    wl_list_remove(&client->link);
    if (client->source) {
        wl_event_source_remove(client->source);
    }
    if (client->fd >= 0) {
        close(client->fd);
    }
    free(client);
}

static int ipc_client_data_handler(int fd, uint32_t mask, void *data) {
    struct duc_ipc_client *client = data;

    if (mask & WL_EVENT_ERROR || mask & WL_EVENT_HANGUP) {
        ipc_client_disconnect(client);
        return 0;
    }

    if (mask & WL_EVENT_READABLE) {
        ssize_t n = read(fd, client->buf + client->offset,
                         sizeof(client->buf) - client->offset);
        if (n <= 0) {
            ipc_client_disconnect(client);
            return 0;
        }
        client->offset += (size_t)n;

        while (client->offset >= sizeof(struct duc_ipc_header)) {
            struct duc_ipc_header *hdr = (struct duc_ipc_header *)client->buf;
            if (hdr->magic != DUC_IPC_MAGIC) {
                duc_warn("IPC bad magic from fd=%d", fd);
                ipc_client_disconnect(client);
                return 0;
            }

            size_t total = sizeof(struct duc_ipc_header) + hdr->payload_len;
            if (total > DUC_IPC_MAX_MSG) {
                duc_warn("IPC message too large from fd=%d", fd);
                ipc_client_disconnect(client);
                return 0;
            }

            if (client->offset < total) break;

            struct duc_server *server = client->ipc->server;
            (void)server;

            switch (hdr->type) {
            case DUC_IPC_PING: {
                struct duc_ipc_header resp = {
                    .magic = DUC_IPC_MAGIC,
                    .type = DUC_IPC_PONG,
                    .id = hdr->id,
                    .flags = DUC_IPC_FLAG_RESPONSE,
                    .payload_len = 0,
                };
                write(fd, &resp, sizeof(resp));
                break;
            }
            case DUC_IPC_GET_VERSION: {
                char ver[64];
                snprintf(ver, sizeof(ver),
                         "{\"major\":%d,\"minor\":%d,\"patch\":%d}",
                         DUC_VERSION_MAJOR, DUC_VERSION_MINOR, DUC_VERSION_PATCH);
                uint32_t plen = (uint32_t)strlen(ver) + 1;
                struct duc_ipc_header resp = {
                    .magic = DUC_IPC_MAGIC,
                    .type = DUC_IPC_GET_VERSION,
                    .id = hdr->id,
                    .flags = DUC_IPC_FLAG_RESPONSE,
                    .payload_len = plen,
                };
                write(fd, &resp, sizeof(resp));
                write(fd, ver, plen);
                break;
            }
            case DUC_IPC_WINDOW_LIST: {
                duc_ipc_broadcast_window_list(client->ipc);
                break;
            }
            case DUC_IPC_WINDOW_CLOSE: {
                if (hdr->payload_len >= sizeof(struct duc_ipc_payload_window)) {
                    struct duc_ipc_payload_window *pw = (void *)(client->buf + sizeof(*hdr));
                    struct duc_workspace *ws;
                    struct duc_view *view;
                    wl_list_for_each(ws, &server->workspace_manager->workspaces, link) {
                        wl_list_for_each(view, &ws->views, link) {
                            if (view->mapped && pw->id == (uint64_t)(uintptr_t)view) {
                                duc_view_close(view);
                                goto closed;
                            }
                        }
                    }
                closed:
                    break;
                }
                break;
            }
            case DUC_IPC_WORKSPACE_LIST: {
                duc_ipc_broadcast_workspace_list(client->ipc);
                break;
            }
            case DUC_IPC_WORKSPACE_SWITCH: {
                if (hdr->payload_len >= sizeof(struct duc_ipc_payload_workspace)) {
                    struct duc_ipc_payload_workspace *pw = (void *)(client->buf + sizeof(*hdr));
                    duc_workspace_switch(server->workspace_manager, pw->id);
                }
                break;
            }
            case DUC_IPC_WORKSPACE_CREATE: {
                if (hdr->payload_len > 0) {
                    const char *name = (const char *)(client->buf + sizeof(*hdr));
                    duc_workspace_create(server->workspace_manager, name);
                }
                break;
            }
            case DUC_IPC_WORKSPACE_REMOVE: {
                if (hdr->payload_len >= sizeof(int32_t)) {
                    int32_t *id = (void *)(client->buf + sizeof(*hdr));
                    duc_workspace_remove(server->workspace_manager, *id);
                }
                break;
            }
            case DUC_IPC_WORKSPACE_RENAME: {
                if (hdr->payload_len > 0) {
                    const char *name = (const char *)(client->buf + sizeof(*hdr));
                    int32_t *id = (int32_t *)name;
                    const char *wname = name + sizeof(int32_t);
                    if (hdr->payload_len > sizeof(int32_t)) {
                        duc_workspace_rename(server->workspace_manager, *id, wname);
                    }
                }
                break;
            }
            default:
                duc_debug("IPC unhandled type %s (%d)", ipc_type_name(hdr->type), hdr->type);
                break;
            }

            size_t remaining = client->offset - total;
            if (remaining > 0) {
                memmove(client->buf, client->buf + total, remaining);
            }
            client->offset = remaining;
        }
    }

    return 0;
}

static int ipc_listen_handler(int fd, uint32_t mask, void *data) {
    struct duc_ipc *ipc = data;

    if (mask & WL_EVENT_READABLE) {
        int client_fd = accept(fd, NULL, NULL);
        if (client_fd < 0) {
            duc_warn("IPC accept failed: %s", strerror(errno));
            return 0;
        }

        fcntl(client_fd, F_SETFL, O_NONBLOCK);

        struct duc_ipc_client *client = calloc(1, sizeof(struct duc_ipc_client));
        if (!client) {
            close(client_fd);
            return 0;
        }
        client->ipc = ipc;
        client->fd = client_fd;

        client->source = wl_event_loop_add_fd(ipc->server->loop, client_fd,
            WL_EVENT_READABLE, ipc_client_data_handler, client);
        if (!client->source) {
            close(client_fd);
            free(client);
            return 0;
        }

        wl_list_insert(&ipc->clients, &client->link);
        duc_info("IPC client connected (fd=%d)", client_fd);
    }

    return 0;
}

struct duc_ipc *duc_ipc_create(struct duc_server *server, const char *path) {
    if (!path || !path[0]) return NULL;

    struct duc_ipc *ipc = calloc(1, sizeof(struct duc_ipc));
    if (!ipc) return NULL;
    ipc->server = server;
    strncpy(ipc->socket_path, path, sizeof(ipc->socket_path) - 1);
    wl_list_init(&ipc->clients);

    // Ensure directory exists
    char dir[256];
    strncpy(dir, path, sizeof(dir) - 1);
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        mkdir(dir, 0755);
    }

    // Remove old socket if exists
    unlink(path);

    ipc->listen_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (ipc->listen_fd < 0) {
        duc_error("IPC socket create failed: %s", strerror(errno));
        free(ipc);
        return NULL;
    }

    struct sockaddr_un addr = {
        .sun_family = AF_UNIX,
    };
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    if (bind(ipc->listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        duc_error("IPC bind failed: %s", strerror(errno));
        close(ipc->listen_fd);
        free(ipc);
        return NULL;
    }

    chmod(path, 0666);

    if (listen(ipc->listen_fd, 8) < 0) {
        duc_error("IPC listen failed: %s", strerror(errno));
        close(ipc->listen_fd);
        free(ipc);
        return NULL;
    }

    ipc->listen_source = wl_event_loop_add_fd(server->loop, ipc->listen_fd,
        WL_EVENT_READABLE, ipc_listen_handler, ipc);
    if (!ipc->listen_source) {
        close(ipc->listen_fd);
        free(ipc);
        return NULL;
    }

    duc_info("IPC socket at %s", path);
    return ipc;
}

void duc_ipc_destroy(struct duc_ipc *ipc) {
    if (!ipc) return;
    if (ipc->listen_source) {
        wl_event_source_remove(ipc->listen_source);
    }
    struct duc_ipc_client *client, *tmp;
    wl_list_for_each_safe(client, tmp, &ipc->clients, link) {
        ipc_client_disconnect(client);
    }
    if (ipc->listen_fd >= 0) {
        close(ipc->listen_fd);
        unlink(ipc->socket_path);
    }
    free(ipc);
}

void duc_ipc_send_event(struct duc_ipc *ipc, uint32_t type,
                        const void *payload, uint32_t payload_len) {
    if (!ipc) return;

    struct duc_ipc_header hdr = {
        .magic = DUC_IPC_MAGIC,
        .type = type,
        .id = 0,
        .flags = DUC_IPC_FLAG_EVENT,
        .payload_len = payload_len,
    };

    struct duc_ipc_client *client, *tmp;
    wl_list_for_each_safe(client, tmp, &ipc->clients, link) {
        write(client->fd, &hdr, sizeof(hdr));
        if (payload && payload_len > 0) {
            write(client->fd, payload, payload_len);
        }
    }
}

static void append_window_json(char *buf, size_t size, struct duc_view *view,
                               struct duc_workspace *ws) {
    snprintf(buf, size,
        "{\"id\":%lu,\"title\":\"%s\",\"app_id\":\"%s\","
        "\"workspace\":%d,\"state\":%d,\"mapped\":%s,"
        "\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d}",
        (unsigned long)(uintptr_t)view,
        view->title, view->app_id,
        ws ? ws->id : -1,
        (int)view->state,
        view->mapped ? "true" : "false",
        view->x, view->y, view->width, view->height);
}

void duc_ipc_broadcast_window_list(struct duc_ipc *ipc) {
    if (!ipc || !ipc->server->workspace_manager) return;

    char payload[DUC_IPC_MAX_MSG];
    size_t offset = 0;

    offset += snprintf(payload + offset, sizeof(payload) - offset, "[");
    bool first = true;

    struct duc_workspace *ws;
    struct duc_view *view;
    wl_list_for_each(ws, &ipc->server->workspace_manager->workspaces, link) {
        wl_list_for_each(view, &ws->views, link) {
            if (!view->mapped) continue;
            char entry[512];
            append_window_json(entry, sizeof(entry), view, ws);
            if (!first) {
                offset += snprintf(payload + offset, sizeof(payload) - offset, ",");
            }
            offset += snprintf(payload + offset, sizeof(payload) - offset, "%s", entry);
            first = false;
        }
    }

    offset += snprintf(payload + offset, sizeof(payload) - offset, "]");

    uint32_t plen = (uint32_t)offset + 1;
    if (plen > DUC_IPC_MAX_MSG) plen = DUC_IPC_MAX_MSG;
    payload[plen - 1] = '\0';

    duc_ipc_send_event(ipc, DUC_IPC_WINDOW_LIST, payload, plen);
}

void duc_ipc_broadcast_workspace_list(struct duc_ipc *ipc) {
    if (!ipc || !ipc->server->workspace_manager) return;

    char payload[DUC_IPC_MAX_MSG];
    size_t offset = 0;

    offset += snprintf(payload + offset, sizeof(payload) - offset, "[");
    bool first = true;

    struct duc_workspace *ws;
    wl_list_for_each(ws, &ipc->server->workspace_manager->workspaces, link) {
        char entry[256];
        snprintf(entry, sizeof(entry),
            "{\"id\":%d,\"name\":\"%s\",\"active\":%s,\"windows\":%d}",
            ws->id, ws->name,
            ws->id == ipc->server->workspace_manager->active_id ? "true" : "false",
            wl_list_length(&ws->views));
        if (!first) {
            offset += snprintf(payload + offset, sizeof(payload) - offset, ",");
        }
        offset += snprintf(payload + offset, sizeof(payload) - offset, "%s", entry);
        first = false;
    }
    offset += snprintf(payload + offset, sizeof(payload) - offset, "]");

    uint32_t plen = (uint32_t)offset + 1;
    if (plen > DUC_IPC_MAX_MSG) plen = DUC_IPC_MAX_MSG;
    payload[plen - 1] = '\0';

    duc_ipc_send_event(ipc, DUC_IPC_WORKSPACE_LIST, payload, plen);
}
