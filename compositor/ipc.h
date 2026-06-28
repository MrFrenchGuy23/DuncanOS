#ifndef DUC_COMPOSITOR_IPC_H
#define DUC_COMPOSITOR_IPC_H

#include <duc-ipc.h>
#include "server.h"

struct duc_ipc_client {
    struct wl_list link;
    struct duc_ipc *ipc;
    int fd;
    uint32_t pending;
    struct wl_event_source *source;
    uint8_t buf[DUC_IPC_MAX_MSG];
    size_t offset;
};

struct duc_ipc {
    struct duc_server *server;
    int listen_fd;
    struct wl_event_source *listen_source;
    struct wl_list clients;
    char socket_path[108];
};

struct duc_ipc *duc_ipc_create(struct duc_server *server, const char *path);
void duc_ipc_destroy(struct duc_ipc *ipc);
void duc_ipc_send_event(struct duc_ipc *ipc, uint32_t type, const void *payload, uint32_t payload_len);
void duc_ipc_broadcast_window_list(struct duc_ipc *ipc);
void duc_ipc_broadcast_workspace_list(struct duc_ipc *ipc);

#endif // DUC_COMPOSITOR_IPC_H
