#ifndef SETTINGS_PANE_KEYBOARD_H
#define SETTINGS_PANE_KEYBOARD_H

#include <gtk/gtk.h>
#include "settings-pane-generic.h"

#define SETTINGS_PANE_KEYBOARD_TYPE (settings_pane_keyboard_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneKeyboard, settings_pane_keyboard, SETTINGS, PANE_KEYBOARD, GtkWidget)


SettingsPaneKeyboard *settings_pane_keyboard_new(void);

#endif
