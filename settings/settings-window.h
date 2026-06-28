#ifndef SETTINGS_WINDOW_H
#define SETTINGS_WINDOW_H

#include <gtk/gtk.h>
#include "settings-categories.h"
#include "settings-pane-generic.h"

#define SETTINGS_WINDOW_TYPE (settings_window_get_type())
G_DECLARE_FINAL_TYPE(SettingsWindow, settings_window, SETTINGS, WINDOW, GtkApplicationWindow)


SettingsWindow *settings_window_new(GtkApplication *app);
void settings_window_switch_pane(SettingsWindow *win, const char *pane_name);
void settings_window_focus_search(SettingsWindow *win);

#endif
