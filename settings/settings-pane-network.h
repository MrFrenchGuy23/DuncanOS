#ifndef SETTINGS_PANE_NETWORK_H
#define SETTINGS_PANE_NETWORK_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"

#define SETTINGS_PANE_NETWORK_TYPE (settings_pane_network_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneNetwork, settings_pane_network, SETTINGS, PANE_NETWORK, GtkWidget)


SettingsPaneNetwork *settings_pane_network_new(void);

#endif
