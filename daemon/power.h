#ifndef DUC_POWER_H
#define DUC_POWER_H

#include <glib.h>
#include <gio/gio.h>

typedef struct _DucPower DucPower;

DucPower *duc_power_new(GDBusConnection *system_bus);
void duc_power_free(DucPower *power);

gboolean duc_power_suspend(DucPower *power, GError **error);
gboolean duc_power_hibernate(DucPower *power, GError **error);
gboolean duc_power_reboot(DucPower *power, GError **error);
gboolean duc_power_shutdown(DucPower *power, GError **error);
gboolean duc_power_lock(DucPower *power, GError **error);
gboolean duc_power_logout(DucPower *power, GError **error);

#endif
