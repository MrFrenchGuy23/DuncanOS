#ifndef SETTINGS_PANE_SOUND_H
#define SETTINGS_PANE_SOUND_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"

#define SETTINGS_PANE_SOUND_TYPE (settings_pane_sound_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneSound, settings_pane_sound, SETTINGS, PANE_SOUND, GtkWidget)


SettingsPaneSound *settings_pane_sound_new(void);

#endif
