#include "settings-categories.h"
#include "duncanos.h"
#include <gtk/gtk.h>

struct _SettingsCategories {
    GtkWidget parent;
    GtkListView *list_view;
    GListStore *model;
    GtkSelectionModel *selection;
    GtkStringFilter *string_filter;
    GtkFilterListModel *filter_model;
    const char *filter_text;
};

G_DEFINE_TYPE(SettingsCategories, settings_categories, GTK_TYPE_WIDGET)

static void settings_categories_finalize(GObject *obj) {
    SettingsCategories *self = SETTINGS_CATEGORIES(obj);
    G_OBJECT_CLASS(settings_categories_parent_class)->finalize(obj);
}

static void cat_setup_cb(GtkListItemFactory *fac, GtkListItem *item) {
    GtkWidget *box = GTK_WIDGET(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *icon = GTK_WIDGET(gtk_image_new());
    GtkWidget *label = GTK_WIDGET(gtk_label_new(NULL));
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    g_object_set_data(G_OBJECT(item), "icon", icon);
    g_object_set_data(G_OBJECT(item), "label", label);
    gtk_box_append(GTK_BOX(box), icon);
    gtk_box_append(GTK_BOX(box), label);
    gtk_list_item_set_child(item, box);
}

static void cat_bind_cb(GtkListItemFactory *fac, GtkListItem *item) {
    GtkWidget *icon = g_object_get_data(G_OBJECT(item), "icon");
    GtkLabel *label = g_object_get_data(G_OBJECT(item), "label");
    GtkStringObject *obj = GTK_STRING_OBJECT(gtk_list_item_get_item(item));
    const char *str = gtk_string_object_get_string(obj);
    if (str) {
        gtk_label_set_text(label, str);
    }
}

static void settings_categories_init(SettingsCategories *self) {
    self->filter_text = "";
    self->model = g_list_store_new(G_TYPE_STRING);

    self->string_filter = gtk_string_filter_new(NULL);
    gtk_string_filter_set_match_mode(self->string_filter, GTK_STRING_FILTER_MATCH_MODE_SUBSTRING);

    self->filter_model = gtk_filter_list_model_new(G_LIST_MODEL(self->model), GTK_FILTER(self->string_filter));

    GtkSingleSelection *sel = gtk_single_selection_new(G_LIST_MODEL(self->filter_model));
    self->selection = GTK_SELECTION_MODEL(sel);

    GtkListItemFactory *factory = GTK_LIST_ITEM_FACTORY(gtk_signal_list_item_factory_new());
    g_signal_connect(factory, "setup", G_CALLBACK(cat_setup_cb), NULL);
    g_signal_connect(factory, "bind", G_CALLBACK(cat_bind_cb), NULL);

    self->list_view = GTK_LIST_VIEW(gtk_list_view_new(GTK_SELECTION_MODEL(sel), factory));
    gtk_list_view_set_single_click_activate(self->list_view, TRUE);

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(self->list_view));
    gtk_widget_set_size_request(scroll, 220, -1);

    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_append(GTK_BOX(outer), scroll);
    gtk_widget_set_parent(outer, GTK_WIDGET(self));
}

static void settings_categories_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    GtkAllocation alloc = {0, 0, width, height};
    if (child) gtk_widget_size_allocate(child, &alloc, baseline);
    GTK_WIDGET_CLASS(settings_categories_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_categories_class_init(SettingsCategoriesClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = settings_categories_finalize;
}

SettingsCategories *settings_categories_new(void) {
    return g_object_new(SETTINGS_CATEGORIES_TYPE, NULL);
}

void settings_categories_set_filter(SettingsCategories *cat, const char *text) {
    gtk_string_filter_set_search(cat->string_filter, text ? text : "");
}

void settings_categories_add_category(SettingsCategories *cat, const char *id, const char *label, const char *icon_name) {
    g_list_store_append(cat->model, g_strdup(label));
}

const SettingsCategory *settings_categories_get_selected(SettingsCategories *cat) {
    return NULL;
}

gboolean settings_categories_select_id(SettingsCategories *cat, const char *id) {
    return FALSE;
}
