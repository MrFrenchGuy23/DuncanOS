#ifndef SETTINGS_PANE_DISPLAY_H
#define SETTINGS_PANE_DISPLAY_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"

#define SETTINGS_PANE_DISPLAY_TYPE (settings_pane_display_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneDisplay, settings_pane_display, SETTINGS, PANE_DISPLAY, GtkWidget)


SettingsPaneDisplay *settings_pane_display_new(void);

#endif
