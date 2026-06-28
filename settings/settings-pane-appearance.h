#ifndef SETTINGS_PANE_APPEARANCE_H
#define SETTINGS_PANE_APPEARANCE_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"
#include "settings-live-preview.h"

#define SETTINGS_PANE_APPEARANCE_TYPE (settings_pane_appearance_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneAppearance, settings_pane_appearance, SETTINGS, PANE_APPEARANCE, GtkWidget)


SettingsPaneAppearance *settings_pane_appearance_new(void);

#endif
