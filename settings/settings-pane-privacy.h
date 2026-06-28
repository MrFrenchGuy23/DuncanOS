#ifndef SETTINGS_PANE_PRIVACY_H
#define SETTINGS_PANE_PRIVACY_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"

#define SETTINGS_PANE_PRIVACY_TYPE (settings_pane_privacy_get_type())
G_DECLARE_FINAL_TYPE(SettingsPanePrivacy, settings_pane_privacy, SETTINGS, PANE_PRIVACY, GtkWidget)


SettingsPanePrivacy *settings_pane_privacy_new(void);

#endif
