#ifndef DUC_IPC_LISTENER_H
#define DUC_IPC_LISTENER_H

#include <glib.h>
#include <gio/gio.h>
#include <json-glib/json-glib.h>
#include "duc-ipc.h"

typedef struct _DucIpcConnection DucIpcConnection;
typedef struct _DucIpcListener DucIpcListener;

typedef void (*DucIpcHandlerFunc)(DucIpcConnection *conn, uint32_t type, uint32_t id, JsonNode *params, gpointer user_data);

DucIpcListener *duc_ipc_listener_new(const char *socket_path);
gboolean duc_ipc_listener_start(DucIpcListener *listener, GMainContext *context);
void duc_ipc_listener_register(DucIpcListener *listener, uint32_t msg_type, DucIpcHandlerFunc handler, gpointer user_data);
void duc_ipc_listener_register_range(DucIpcListener *listener, uint32_t first, uint32_t last, DucIpcHandlerFunc handler, gpointer user_data);
void duc_ipc_listener_broadcast(DucIpcListener *listener, uint32_t type, JsonNode *payload);
void duc_ipc_listener_free(DucIpcListener *listener);

gboolean duc_ipc_connection_send(DucIpcConnection *conn, uint32_t type, uint32_t id, uint32_t flags, JsonNode *payload);
void duc_ipc_connection_close(DucIpcConnection *conn);

#endif
