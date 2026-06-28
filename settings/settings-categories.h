#ifndef SETTINGS_CATEGORIES_H
#define SETTINGS_CATEGORIES_H

#include <gtk/gtk.h>

#define SETTINGS_CATEGORIES_TYPE (settings_categories_get_type())
G_DECLARE_FINAL_TYPE(SettingsCategories, settings_categories, SETTINGS, CATEGORIES, GtkWidget)

typedef struct {
    const char *id;
    const char *label;
    const char *icon_name;
} SettingsCategory;

SettingsCategories *settings_categories_new(void);
void settings_categories_set_filter(SettingsCategories *cat, const char *text);
const SettingsCategory *settings_categories_get_selected(SettingsCategories *cat);
gboolean settings_categories_select_id(SettingsCategories *cat, const char *id);
void settings_categories_add_category(SettingsCategories *cat, const char *id, const char *label, const char *icon_name);

extern const SettingsCategory settings_categories_list[];

#endif
