#include "network.h"
#include "duc-log.h"
#include <string.h>

#define NM_DBUS_NAME "org.freedesktop.NetworkManager"
#define NM_DBUS_PATH "/org/freedesktop/NetworkManager"
#define NM_DBUS_IFACE "org.freedesktop.NetworkManager"
#define NM_DEVICE_IFACE "org.freedesktop.NetworkManager.Device"
#define NM_WIRELESS_IFACE "org.freedesktop.NetworkManager.Device.Wireless"
#define NM_AP_IFACE "org.freedesktop.NetworkManager.AccessPoint"
#define NM_CONNECTION_IFACE "org.freedesktop.NetworkManager.Settings.Connection"
#define NM_SETTINGS_IFACE "org.freedesktop.NetworkManager.Settings"

struct _DucNetwork {
    GDBusConnection *system_bus;
    DucNetworkState last_state;
    DucNetworkStateCallback callback;
    gpointer callback_data;
    char *default_device_path;
    char *wireless_device_path;
};

static gboolean read_property_string(GDBusConnection *bus, const char *path, const char *iface, const char *prop, char *out, size_t out_len)
{
    GVariant *result = g_dbus_connection_call_sync(bus, NM_DBUS_NAME, path,
        "org.freedesktop.DBus.Properties", "Get",
        g_variant_new("(ss)", iface, prop),
        G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL);
    if (!result) return FALSE;

    GVariant *val = g_variant_get_variant(g_variant_get_child_value(result, 0));
    if (g_variant_is_of_type(val, G_VARIANT_TYPE_STRING)) {
        g_strlcpy(out, g_variant_get_string(val, NULL), out_len);
    }
    g_variant_unref(val);
    g_variant_unref(result);
    return TRUE;
}

static gboolean read_property_uint32(GDBusConnection *bus, const char *path, const char *iface, const char *prop, uint32_t *out)
{
    GVariant *result = g_dbus_connection_call_sync(bus, NM_DBUS_NAME, path,
        "org.freedesktop.DBus.Properties", "Get",
        g_variant_new("(ss)", iface, prop),
        G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL);
    if (!result) return FALSE;

    GVariant *val = g_variant_get_variant(g_variant_get_child_value(result, 0));
    *out = g_variant_get_uint32(val);
    g_variant_unref(val);
    g_variant_unref(result);
    return TRUE;
}

static void nstate_from_nm(DucNetwork *network, DucNetworkState *state)
{
    uint32_t s = 0, c = 0;
    char iface[256] = {0};
    char devpath[512] = {0};

    if (read_property_uint32(network->system_bus, NM_DBUS_PATH, NM_DBUS_IFACE, "State", &s))
        state->state = s;
    if (read_property_uint32(network->system_bus, NM_DBUS_PATH, NM_DBUS_IFACE, "Connectivity", &c))
        state->connectivity = c;
    if (read_property_string(network->system_bus, NM_DBUS_PATH, NM_DBUS_IFACE, "PrimaryConnection", iface, sizeof(iface)))
        g_strlcpy(state->default_interface, iface, sizeof(state->default_interface));
}

DucNetwork *duc_network_new(GDBusConnection *system_bus)
{
    DucNetwork *network = g_new0(DucNetwork, 1);
    network->system_bus = system_bus;
    memset(&network->last_state, 0, sizeof(network->last_state));
    nstate_from_nm(network, &network->last_state);
    return network;
}

void duc_network_free(DucNetwork *network)
{
    if (!network) return;
    g_free(network->default_device_path);
    g_free(network->wireless_device_path);
    g_free(network);
}

gboolean duc_network_get_state(DucNetwork *network, DucNetworkState *state)
{
    nstate_from_nm(network, state);
    return TRUE;
}

static char *find_wireless_device(DucNetwork *network)
{
    if (network->wireless_device_path)
        return network->wireless_device_path;

    GVariant *result = g_dbus_connection_call_sync(network->system_bus,
        NM_DBUS_NAME, NM_DBUS_PATH, NM_DBUS_IFACE, "GetAllDevices",
        NULL, G_VARIANT_TYPE("(ao)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL);
    if (!result) return NULL;

    GVariant *devices = g_variant_get_child_value(result, 0);
    const char **paths = g_variant_get_objv(devices, NULL);

    char *wireless_path = NULL;
    for (int i = 0; paths && paths[i]; i++) {
        uint32_t devtype = 0;
        read_property_uint32(network->system_bus, paths[i], NM_DEVICE_IFACE, "DeviceType", &devtype);
        if (devtype == 2) {
            wireless_path = g_strdup(paths[i]);
            break;
        }
    }

    g_free(paths);
    g_variant_unref(devices);
    g_variant_unref(result);

    network->wireless_device_path = wireless_path;
    return network->wireless_device_path;
}

GPtrArray *duc_network_get_ssids(DucNetwork *network, GError **error)
{
    GPtrArray *ssids = g_ptr_array_new_with_free_func(g_free);
    char *wireless_dev = find_wireless_device(network);
    if (!wireless_dev) return ssids;

    GVariant *result = g_dbus_connection_call_sync(network->system_bus,
        NM_DBUS_NAME, wireless_dev, NM_WIRELESS_IFACE, "GetAllAccessPoints",
        NULL, G_VARIANT_TYPE("(ao)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, error);
    if (!result) return ssids;

    GVariant *aps = g_variant_get_child_value(result, 0);
    const char **ap_paths = g_variant_get_objv(aps, NULL);

    for (int i = 0; ap_paths && ap_paths[i]; i++) {
        DucNetworkSSID *ssid_entry = g_new0(DucNetworkSSID, 1);
        g_strlcpy(ssid_entry->path, ap_paths[i], sizeof(ssid_entry->path));

        GVariant *props = g_dbus_connection_call_sync(network->system_bus,
            NM_DBUS_NAME, ap_paths[i], "org.freedesktop.DBus.Properties", "GetAll",
            g_variant_new("(s)", NM_AP_IFACE),
            G_VARIANT_TYPE("(a{sv})"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL);
        if (props) {
            GVariantDict dict;
            g_variant_dict_init(&dict, g_variant_get_child_value(props, 0));

            GVariant *ssid_val = g_variant_dict_lookup_value(&dict, "Ssid", G_VARIANT_TYPE_ARRAY);
            if (ssid_val) {
                gsize len;
                const guint8 *bytes = g_variant_get_fixed_array(ssid_val, &len, 1);
                if (len > 0) {
                    gsize slen = MIN(len, sizeof(ssid_entry->ssid) - 1);
                    memcpy(ssid_entry->ssid, bytes, slen);
                    ssid_entry->ssid[slen] = '\0';
                }
                g_variant_unref(ssid_val);
            }

            GVariant *strength = g_variant_dict_lookup_value(&dict, "Strength", G_VARIANT_TYPE_BYTE);
            if (strength) {
                ssid_entry->strength = g_variant_get_byte(strength);
                g_variant_unref(strength);
            }

            GVariant *freq = g_variant_dict_lookup_value(&dict, "Frequency", G_VARIANT_TYPE_UINT32);
            if (freq) {
                ssid_entry->frequency = g_variant_get_uint32(freq);
                g_variant_unref(freq);
            }

            GVariant *flags = g_variant_dict_lookup_value(&dict, "Flags", G_VARIANT_TYPE_UINT32);
            GVariant *wpa_flags = g_variant_dict_lookup_value(&dict, "WpaFlags", G_VARIANT_TYPE_UINT32);
            uint32_t f = flags ? g_variant_get_uint32(flags) : 0;
            uint32_t wf = wpa_flags ? g_variant_get_uint32(wpa_flags) : 0;
            ssid_entry->secured = (f > 0 || wf > 0);
            if (ssid_entry->secured)
                g_strlcpy(ssid_entry->security, wf > 2 ? "WPA2" : "WPA", sizeof(ssid_entry->security));
            if (flags) g_variant_unref(flags);
            if (wpa_flags) g_variant_unref(wpa_flags);

            g_variant_dict_clear(&dict);
            g_variant_unref(props);
        }

        if (strlen(ssid_entry->ssid) > 0)
            g_ptr_array_add(ssids, ssid_entry);
        else
            g_free(ssid_entry);
    }

    g_free(ap_paths);
    g_variant_unref(aps);
    g_variant_unref(result);
    return ssids;
}

gboolean duc_network_connect(DucNetwork *network, const char *ssid, const char *password, GError **error)
{
    char *wireless_dev = find_wireless_device(network);
    if (!wireless_dev) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "No wireless device found");
        return FALSE;
    }

    GVariantBuilder s_builder, c_builder, setting_builder;
    GVariant *connection;

    g_variant_builder_init(&setting_builder, G_VARIANT_TYPE("a{sa{sv}}"));

    g_variant_builder_init(&c_builder, G_VARIANT_TYPE("a{sv}"));
    g_variant_builder_add(&c_builder, "{sv}", "type", g_variant_new_string("802-11-wireless"));
    g_variant_builder_add(&c_builder, "{sv}", "uuid", g_variant_new_string(""));
    g_variant_builder_add(&c_builder, "{sv}", "id", g_variant_new_string(ssid));
    g_variant_builder_add(&setting_builder, "{sa{sv}}", "connection", &c_builder);

    g_variant_builder_init(&s_builder, G_VARIANT_TYPE("a{sv}"));
    GVariant *ssid_variant = g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, (const guint8 *)ssid, strlen(ssid), 1);
    g_variant_builder_add(&s_builder, "{sv}", "ssid", ssid_variant);
    g_variant_builder_add(&setting_builder, "{sa{sv}}", "802-11-wireless", &s_builder);

    if (password && strlen(password) > 0) {
        g_variant_builder_init(&c_builder, G_VARIANT_TYPE("a{sv}"));
        g_variant_builder_add(&c_builder, "{sv}", "key-mgmt", g_variant_new_string("wpa-psk"));
        g_variant_builder_add(&c_builder, "{sv}", "psk", g_variant_new_string(password));
        g_variant_builder_add(&setting_builder, "{sa{sv}}", "802-11-wireless-security", &c_builder);
    }

    connection = g_variant_new("(a{sa{sv}}ao)", &setting_builder, NULL);
    GVariant *result = g_dbus_connection_call_sync(network->system_bus,
        NM_DBUS_NAME, NM_DBUS_PATH, NM_DBUS_IFACE, "AddAndActivateConnection",
        connection, G_VARIANT_TYPE("(ooo)"), G_DBUS_CALL_FLAGS_NONE, 60000, NULL, error);
    if (!result) return FALSE;
    g_variant_unref(result);
    return TRUE;
}

gboolean duc_network_disconnect(DucNetwork *network, GError **error)
{
    char *wireless_dev = find_wireless_device(network);
    if (!wireless_dev) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "No wireless device found");
        return FALSE;
    }

    GVariant *result = g_dbus_connection_call_sync(network->system_bus,
        NM_DBUS_NAME, wireless_dev, NM_DEVICE_IFACE, "Disconnect",
        NULL, G_VARIANT_TYPE("()"), G_DBUS_CALL_FLAGS_NONE, 10000, NULL, error);
    if (!result) return FALSE;
    g_variant_unref(result);
    return TRUE;
}

void duc_network_watch(DucNetwork *network, DucNetworkStateCallback callback, gpointer user_data)
{
    network->callback = callback;
    network->callback_data = user_data;
}
