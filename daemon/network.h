#ifndef DUC_NETWORK_H
#define DUC_NETWORK_H

#include <glib.h>
#include <gio/gio.h>

typedef struct _DucNetwork DucNetwork;

typedef struct {
    char ssid[256];
    uint32_t strength;
    uint32_t frequency;
    gboolean secured;
    char security[64];
    char path[512];
} DucNetworkSSID;

typedef struct {
    uint32_t state;
    uint32_t connectivity;
    char default_interface[256];
    char default_device_path[512];
} DucNetworkState;

DucNetwork *duc_network_new(GDBusConnection *system_bus);
void duc_network_free(DucNetwork *network);

gboolean duc_network_get_state(DucNetwork *network, DucNetworkState *state);
GPtrArray *duc_network_get_ssids(DucNetwork *network, GError **error);
gboolean duc_network_connect(DucNetwork *network, const char *ssid, const char *password, GError **error);
gboolean duc_network_disconnect(DucNetwork *network, GError **error);

typedef void (*DucNetworkStateCallback)(DucNetworkState *state, gpointer user_data);
void duc_network_watch(DucNetwork *network, DucNetworkStateCallback callback, gpointer user_data);

#endif
