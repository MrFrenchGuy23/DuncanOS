#include "power.h"
#include "duc-log.h"

#define LOGIND_DBUS_NAME "org.freedesktop.login1"
#define LOGIND_DBUS_PATH "/org/freedesktop/login1"
#define LOGIND_DBUS_IFACE "org.freedesktop.login1.Manager"
#define LOGIND_SESSION_IFACE "org.freedesktop.login1.Session"

struct _DucPower {
    GDBusConnection *system_bus;
    char *session_path;
};

static gboolean call_logind(DucPower *power, const char *method, GError **error)
{
    GVariant *result = g_dbus_connection_call_sync(power->system_bus,
        LOGIND_DBUS_NAME, LOGIND_DBUS_PATH, LOGIND_DBUS_IFACE,
        method, g_variant_new("(b)", TRUE),
        G_VARIANT_TYPE("()"), G_DBUS_CALL_FLAGS_NONE, 10000, NULL, error);
    if (!result) return FALSE;
    g_variant_unref(result);
    return TRUE;
}

static gboolean get_session_path(DucPower *power)
{
    if (power->session_path)
        return TRUE;

    GVariant *result = g_dbus_connection_call_sync(power->system_bus,
        LOGIND_DBUS_NAME, LOGIND_DBUS_PATH, "org.freedesktop.DBus.Properties",
        "Get", g_variant_new("(ss)", LOGIND_DBUS_IFACE, "Sessions"),
        G_VARIANT_TYPE("(v)"), G_DBUS_CALL_FLAGS_NONE, 5000, NULL, NULL);
    if (!result) return FALSE;

    GVariant *val = g_variant_get_variant(g_variant_get_child_value(result, 0));
    const char **paths = g_variant_get_objv(val, NULL);
    g_variant_unref(val);
    g_variant_unref(result);

    if (paths && paths[0]) {
        g_autofree char *session_path = g_strdup(paths[0]);
        power->session_path = g_strdup(paths[0]);
        g_free(paths);
        return TRUE;
    }
    g_free(paths);
    return FALSE;
}

DucPower *duc_power_new(GDBusConnection *system_bus)
{
    DucPower *power = g_new0(DucPower, 1);
    power->system_bus = system_bus;
    return power;
}

void duc_power_free(DucPower *power)
{
    if (!power) return;
    g_free(power->session_path);
    g_free(power);
}

gboolean duc_power_suspend(DucPower *power, GError **error)
{
    duc_info("Suspending system");
    return call_logind(power, "Suspend", error);
}

gboolean duc_power_hibernate(DucPower *power, GError **error)
{
    duc_info("Hibernating system");
    return call_logind(power, "Hibernate", error);
}

gboolean duc_power_reboot(DucPower *power, GError **error)
{
    duc_info("Rebooting system");
    return call_logind(power, "Reboot", error);
}

gboolean duc_power_shutdown(DucPower *power, GError **error)
{
    duc_info("Shutting down system");
    return call_logind(power, "PowerOff", error);
}

gboolean duc_power_lock(DucPower *power, GError **error)
{
    if (!get_session_path(power)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "No login session found");
        return FALSE;
    }

    duc_info("Locking session");
    GVariant *result = g_dbus_connection_call_sync(power->system_bus,
        LOGIND_DBUS_NAME, power->session_path, LOGIND_SESSION_IFACE,
        "Lock", NULL, G_VARIANT_TYPE("()"),
        G_DBUS_CALL_FLAGS_NONE, 10000, NULL, error);
    if (!result) return FALSE;
    g_variant_unref(result);
    return TRUE;
}

gboolean duc_power_logout(DucPower *power, GError **error)
{
    if (!get_session_path(power)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "No login session found");
        return FALSE;
    }

    duc_info("Logging out");
    GVariant *result = g_dbus_connection_call_sync(power->system_bus,
        LOGIND_DBUS_NAME, power->session_path, LOGIND_SESSION_IFACE,
        "Terminate", NULL, G_VARIANT_TYPE("()"),
        G_DBUS_CALL_FLAGS_NONE, 10000, NULL, error);
    if (!result) return FALSE;
    g_variant_unref(result);
    return TRUE;
}
