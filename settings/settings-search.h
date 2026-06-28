#ifndef SETTINGS_SEARCH_H
#define SETTINGS_SEARCH_H

#include <gtk/gtk.h>
#include "settings-categories.h"

#define SETTINGS_SEARCH_TYPE (settings_search_get_type())
G_DECLARE_FINAL_TYPE(SettingsSearch, settings_search, SETTINGS, SEARCH, GtkWidget)


SettingsSearch *settings_search_new(SettingsCategories *categories);
GtkSearchEntry *settings_search_get_entry(SettingsSearch *search);
void settings_search_focus(SettingsSearch *search);

#endif
