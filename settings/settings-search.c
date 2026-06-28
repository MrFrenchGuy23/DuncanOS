#include "settings-search.h"
#include "duncanos.h"
#include <gtk/gtk.h>

struct _SettingsSearch {
    GtkWidget parent;
    GtkSearchEntry *entry;
    GtkStringFilter *filter;
    guint debounce_id;
    SettingsCategories *categories;
};

G_DEFINE_TYPE(SettingsSearch, settings_search, GTK_TYPE_WIDGET)

static gboolean debounce_cb(gpointer user_data) {
    SettingsSearch *self = SETTINGS_SEARCH(user_data);
    self->debounce_id = 0;
    const char *text = gtk_editable_get_text(GTK_EDITABLE(self->entry));
    if (self->filter)
        gtk_string_filter_set_search(self->filter, text);
    if (self->categories)
        settings_categories_set_filter(self->categories, text);
    return G_SOURCE_REMOVE;
}

static void on_search_changed(GtkEditable *ed, gpointer user_data) {
    SettingsSearch *self = SETTINGS_SEARCH(user_data);
    if (self->debounce_id) {
        g_source_remove(self->debounce_id);
        self->debounce_id = 0;
    }
    self->debounce_id = g_timeout_add(50, debounce_cb, self);
}

static void settings_search_finalize(GObject *obj) {
    SettingsSearch *self = SETTINGS_SEARCH(obj);
    if (self->debounce_id)
        g_source_remove(self->debounce_id);
    G_OBJECT_CLASS(settings_search_parent_class)->finalize(obj);
}

static void settings_search_init(SettingsSearch *self) {
    self->entry = GTK_SEARCH_ENTRY(gtk_search_entry_new());
    gtk_widget_set_hexpand(GTK_WIDGET(self->entry), TRUE);
    gtk_widget_set_margin_start(GTK_WIDGET(self->entry), 8);
    gtk_widget_set_margin_end(GTK_WIDGET(self->entry), 8);
    gtk_widget_set_margin_top(GTK_WIDGET(self->entry), 4);
    gtk_widget_set_margin_bottom(GTK_WIDGET(self->entry), 4);
    g_signal_connect(self->entry, "changed", G_CALLBACK(on_search_changed), self);
    gtk_widget_set_parent(GTK_WIDGET(self->entry), GTK_WIDGET(self));
}

static void settings_search_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, 36}, baseline);
    GTK_WIDGET_CLASS(settings_search_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_search_class_init(SettingsSearchClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
    obj_class->finalize = settings_search_finalize;
}

SettingsSearch *settings_search_new(SettingsCategories *categories) {
    SettingsSearch *s = g_object_new(SETTINGS_SEARCH_TYPE, NULL);
    s->categories = categories;
    return s;
}

GtkSearchEntry *settings_search_get_entry(SettingsSearch *search) {
    return search->entry;
}

void settings_search_focus(SettingsSearch *search) {
    gtk_widget_grab_focus(GTK_WIDGET(search->entry));
}
