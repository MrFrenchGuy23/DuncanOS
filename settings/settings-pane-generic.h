#ifndef SETTINGS_PANE_GENERIC_H
#define SETTINGS_PANE_GENERIC_H

#include <gtk/gtk.h>

#define SETTINGS_PANE_GENERIC_TYPE (settings_pane_generic_get_type())
G_DECLARE_FINAL_TYPE(SettingsPaneGeneric, settings_pane_generic, SETTINGS, PANE_GENERIC, GtkWidget)

typedef enum {
    SETTINGS_WIDGET_SWITCH,
    SETTINGS_WIDGET_SCALE,
    SETTINGS_WIDGET_DROPDOWN,
    SETTINGS_WIDGET_COLOR_BUTTON,
    SETTINGS_WIDGET_FONT_BUTTON,
    SETTINGS_WIDGET_ENTRY,
    SETTINGS_WIDGET_FILE_CHOOSER,
    SETTINGS_WIDGET_SPINNER,
} SettingsWidgetType;

typedef struct {
    SettingsWidgetType type;
    const char *key;
    const char *label;
    const char *description;
    const char *default_value;
    const char **options;
    int num_options;
    double min, max, step;
} SettingsField;


SettingsPaneGeneric *settings_pane_generic_new(const char *title, const char *description, const char *icon_name);
void settings_pane_generic_build(SettingsPaneGeneric *pane, const SettingsField *fields, int num_fields);
void settings_pane_generic_add_section(SettingsPaneGeneric *pane, const char *section_title);
void settings_pane_generic_add_widget(SettingsPaneGeneric *pane, const SettingsField *field);
void settings_pane_generic_clear(SettingsPaneGeneric *pane);
GtkBox *settings_pane_generic_get_content_box(SettingsPaneGeneric *pane);

#endif
