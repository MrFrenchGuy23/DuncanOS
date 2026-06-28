#include "settings-pane-generic.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <duc-log.h>
#include <gtk/gtk.h>

struct _SettingsPaneGeneric {
    GtkWidget parent;
    GtkBox *content_box;
    GtkBox *sections_box;
    GtkLabel *title_label;
    GtkLabel *desc_label;
    GtkBox *header_box;
    gboolean built;
};

G_DEFINE_TYPE(SettingsPaneGeneric, settings_pane_generic, GTK_TYPE_WIDGET)

static void send_setting_change(const char *key, const char *value) {
    duc_info("Setting change: %s = %s", key, value);
}

static void on_switch_activate(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    const char *key = (const char *)user_data;
    gboolean active = gtk_switch_get_active(GTK_SWITCH(obj));
    send_setting_change(key, active ? "true" : "false");
}

static void on_scale_value_changed(GtkRange *range, gpointer user_data) {
    const char *key = (const char *)user_data;
    double val = gtk_range_get_value(range);
    char buf[64];
    g_snprintf(buf, sizeof(buf), "%.3f", val);
    send_setting_change(key, buf);
}

static void on_dropdown_activate(GtkDropDown *dd, gpointer user_data) {
    const char *key = (const char *)user_data;
    guint pos = gtk_drop_down_get_selected(dd);
    char buf[32];
    g_snprintf(buf, sizeof(buf), "%u", pos);
    send_setting_change(key, buf);
}

static void on_color_set(GtkColorButton *btn, gpointer user_data) {
    const char *key = (const char *)user_data;
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(btn), &rgba);
    char buf[64];
    g_snprintf(buf, sizeof(buf), "#%02x%02x%02x",
               (int)(rgba.red * 255), (int)(rgba.green * 255), (int)(rgba.blue * 255));
    send_setting_change(key, buf);
}

static void on_font_set(GtkWidget *btn, gpointer user_data) {
    const char *key = (const char *)user_data;
    (void)btn;
    send_setting_change(key, "");
}

static void on_entry_activate(GtkEntry *entry, gpointer user_data) {
    const char *key = (const char *)user_data;
    const char *text = gtk_editable_get_text(GTK_EDITABLE(entry));
    send_setting_change(key, text);
}



static void settings_pane_generic_finalize(GObject *obj) {
    G_OBJECT_CLASS(settings_pane_generic_parent_class)->finalize(obj);
}

static void settings_pane_generic_init(SettingsPaneGeneric *self) {
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);

    self->header_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    gtk_widget_set_margin_start(GTK_WIDGET(self->header_box), 24);
    gtk_widget_set_margin_end(GTK_WIDGET(self->header_box), 24);
    gtk_widget_set_margin_top(GTK_WIDGET(self->header_box), 20);
    gtk_widget_set_margin_bottom(GTK_WIDGET(self->header_box), 8);

    self->title_label = GTK_LABEL(gtk_label_new(NULL));
    gtk_label_set_xalign(self->title_label, 0.0);
    gtk_widget_add_css_class(GTK_WIDGET(self->title_label), "title");
    gtk_label_set_wrap(self->title_label, FALSE);

    self->desc_label = GTK_LABEL(gtk_label_new(NULL));
    gtk_label_set_xalign(self->desc_label, 0.0);
    gtk_widget_add_css_class(GTK_WIDGET(self->desc_label), "dim-label");

    GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_box_append(GTK_BOX(title_box), GTK_WIDGET(self->title_label));
    gtk_box_append(GTK_BOX(title_box), GTK_WIDGET(self->desc_label));

    gtk_box_append(self->header_box, title_box);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scroll), TRUE);

    self->sections_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_widget_set_margin_start(GTK_WIDGET(self->sections_box), 24);
    gtk_widget_set_margin_end(GTK_WIDGET(self->sections_box), 24);
    gtk_widget_set_margin_bottom(GTK_WIDGET(self->sections_box), 24);

    self->content_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_box_append(self->content_box, GTK_WIDGET(self->header_box));
    gtk_box_append(self->content_box, GTK_WIDGET(self->sections_box));

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(self->content_box));

    gtk_box_append(GTK_BOX(outer), scroll);
    gtk_widget_set_parent(outer, GTK_WIDGET(self));
}

static void settings_pane_generic_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_generic_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_generic_class_init(SettingsPaneGenericClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
    obj_class->finalize = settings_pane_generic_finalize;
}

SettingsPaneGeneric *settings_pane_generic_new(const char *title, const char *description, const char *icon_name) {
    SettingsPaneGeneric *pane = g_object_new(SETTINGS_PANE_GENERIC_TYPE, NULL);
    gtk_label_set_text(pane->title_label, title);
    gtk_label_set_text(pane->desc_label, description);
    pane->built = FALSE;
    return pane;
}

void settings_pane_generic_add_section(SettingsPaneGeneric *pane, const char *section_title) {
    if (!pane->sections_box) return;
    GtkWidget *label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(label), section_title);
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    gtk_widget_add_css_class(label, "heading");
    gtk_widget_set_margin_top(label, 16);
    gtk_widget_set_margin_bottom(label, 4);
    gtk_box_append(pane->sections_box, label);
}

void settings_pane_generic_add_widget(SettingsPaneGeneric *pane, const SettingsField *field) {
    if (!pane->sections_box) return;
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    gtk_widget_set_margin_top(row, 4);
    gtk_widget_set_margin_bottom(row, 4);

    GtkWidget *label_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *lbl = gtk_label_new(field->label);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
    gtk_box_append(GTK_BOX(label_box), lbl);
    if (field->description && field->description[0]) {
        GtkWidget *desc = gtk_label_new(field->description);
        gtk_label_set_xalign(GTK_LABEL(desc), 0.0);
        gtk_widget_add_css_class(desc, "dim-label");
        gtk_box_append(GTK_BOX(label_box), desc);
    }
    gtk_box_append(GTK_BOX(row), label_box);

    GtkWidget *ctrl = NULL;
    switch (field->type) {
        case SETTINGS_WIDGET_SWITCH: {
            GtkWidget *sw = gtk_switch_new();
            g_object_set_data(G_OBJECT(sw), "setting-key", (gpointer)field->key);
            g_signal_connect(sw, "notify::active", G_CALLBACK(on_switch_activate), (gpointer)field->key);
            ctrl = sw;
            break;
        }
        case SETTINGS_WIDGET_SCALE: {
            GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, field->min, field->max, field->step);
            gtk_widget_set_size_request(scale, 200, -1);
            g_object_set_data(G_OBJECT(scale), "setting-key", (gpointer)field->key);
            g_signal_connect(scale, "value-changed", G_CALLBACK(on_scale_value_changed), (gpointer)field->key);
            ctrl = scale;
            break;
        }
        case SETTINGS_WIDGET_DROPDOWN: {
            GtkStringList *sl = gtk_string_list_new((const char *const *)field->options);
            GtkWidget *dd = gtk_drop_down_new(G_LIST_MODEL(sl), NULL);
            g_object_set_data(G_OBJECT(dd), "setting-key", (gpointer)field->key);
            g_signal_connect(dd, "notify::selected", G_CALLBACK(on_dropdown_activate), (gpointer)field->key);
            ctrl = dd;
            break;
        }
        case SETTINGS_WIDGET_COLOR_BUTTON: {
            GtkWidget *btn = gtk_color_button_new();
            g_object_set_data(G_OBJECT(btn), "setting-key", (gpointer)field->key);
            g_signal_connect(btn, "notify::rgba", G_CALLBACK(on_color_set), (gpointer)field->key);
            ctrl = btn;
            break;
        }
        case SETTINGS_WIDGET_FONT_BUTTON: {
            GtkWidget *btn = gtk_button_new_with_label("Choose Font...");
            g_object_set_data(G_OBJECT(btn), "setting-key", (gpointer)field->key);
            g_signal_connect(btn, "clicked", G_CALLBACK(on_font_set), (gpointer)field->key);
            ctrl = btn;
            break;
        }
        case SETTINGS_WIDGET_ENTRY: {
            GtkWidget *entry = gtk_entry_new();
            g_signal_connect(entry, "activate", G_CALLBACK(on_entry_activate), (gpointer)field->key);
            ctrl = entry;
            break;
        }
        case SETTINGS_WIDGET_FILE_CHOOSER: {
            GtkWidget *btn = gtk_button_new_with_label("Choose File...");
            ctrl = btn;
            break;
        }
        case SETTINGS_WIDGET_SPINNER: {
            GtkWidget *spin = gtk_spin_button_new_with_range(field->min, field->max, field->step);
            ctrl = spin;
            break;
        }
    }
    if (ctrl) {
        gtk_box_append(GTK_BOX(row), ctrl);
    }
    gtk_box_append(pane->sections_box, row);
}

void settings_pane_generic_build(SettingsPaneGeneric *pane, const SettingsField *fields, int num_fields) {
    if (pane->built) return;
    pane->built = TRUE;
    for (int i = 0; i < num_fields; i++)
        settings_pane_generic_add_widget(pane, &fields[i]);
}

void settings_pane_generic_clear(SettingsPaneGeneric *pane) {
    if (pane->sections_box) {
        GtkWidget *child;
        while ((child = gtk_widget_get_first_child(GTK_WIDGET(pane->sections_box))))
            gtk_box_remove(pane->sections_box, child);
    }
    pane->built = FALSE;
}

GtkBox *settings_pane_generic_get_content_box(SettingsPaneGeneric *pane) {
    return pane->content_box;
}
