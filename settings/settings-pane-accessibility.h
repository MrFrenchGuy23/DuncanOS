#ifndef SETTINGS_PANE_ACCESSIBILITY_H
#define SETTINGS_PANE_ACCESSIBILITY_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"

#define SETTINGS_PANE_ACCESSIBILITY_TYPE (settings_pane_accessibility_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneAccessibility, settings_pane_accessibility, SETTINGS, PANE_ACCESSIBILITY, GtkWidget)


SettingsPaneAccessibility *settings_pane_accessibility_new(void);

#endif
