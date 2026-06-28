#ifndef DUC_IPC_CLIENT_H
#define DUC_IPC_CLIENT_H

#include "duc-ipc.h"
#include <glib.h>
#include <json-glib/json-glib.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/un.h>
#include <sys/socket.h>

typedef struct {
    int fd;
    struct sockaddr_un addr;
    char socket_path[108];
    uint32_t next_id;
} DucIPCConnection;

DucIPCConnection *duc_ipc_connect(const char *socket_path);
void              duc_ipc_disconnect(DucIPCConnection *conn);

int  duc_ipc_send(DucIPCConnection *conn, uint32_t type,
                  const char *payload, uint32_t payload_len);
int  duc_ipc_send_json(DucIPCConnection *conn, uint32_t type,
                       JsonBuilder *builder);

char *duc_ipc_recv(DucIPCConnection *conn, uint32_t *out_type,
                   uint32_t *out_id, uint32_t *out_flags, size_t *out_len);

char *duc_ipc_request(DucIPCConnection *conn, uint32_t type,
                      const char *payload, uint32_t payload_len);

char *duc_ipc_request_json(DucIPCConnection *conn, uint32_t type,
                           JsonBuilder *builder);

static inline DucIPCConnection *
duc_ipc_connect_compositor(void) {
    char path[108];
    snprintf(path, sizeof(path),
        "/run/user/%d/duc/compositor.sock", getuid());
    return duc_ipc_connect(path);
}

static inline DucIPCConnection *
duc_ipc_connect_daemon(void) {
    char path[108];
    snprintf(path, sizeof(path),
        "/run/user/%d/duc/daemon.sock", getuid());
    return duc_ipc_connect(path);
}

#endif
