#include "dock-app-list.h"
#include "dock-icon.h"
#include <json-glib/json-glib.h>
#include <duncanos.h>

struct _DockAppList {
    GObject parent;
    GtkFlowBox *box;
    GPtrArray *pinned;     /* app_id strings */
    GPtrArray *running;    /* window payloads */
    char *config_path;
};

G_DEFINE_TYPE(DockAppList, dock_app_list, G_TYPE_OBJECT)

static void
load_pinned(DockAppList *self) {
    g_autoptr(JsonParser) parser = json_parser_new();
    if (!json_parser_load_from_file(parser, self->config_path, NULL))
        return;

    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root))
        return;

    JsonObject *obj = json_node_get_object(root);
    JsonArray *arr = json_object_get_array_member(obj, "pinned_apps");
    if (!arr) return;

    for (guint i = 0; i < json_array_get_length(arr); i++) {
        const char *app = json_array_get_string_element(arr, i);
        if (app) g_ptr_array_add(self->pinned, g_strdup(app));
    }
}

void
dock_app_list_connect_box(DockAppList *self, GtkFlowBox *box) {
    self->box = box;
    load_pinned(self);
    dock_app_list_refresh(self);
}

void
dock_app_list_refresh(DockAppList *self) {
    if (!self->box) return;

    while (gtk_flow_box_get_child_at_index(self->box, 0))
        gtk_flow_box_remove(self->box,
            gtk_widget_get_first_child(GTK_WIDGET(self->box)));

    for (guint i = 0; i < self->pinned->len; i++) {
        const char *app_id = g_ptr_array_index(self->pinned, i);
        gboolean is_running = FALSE;
        for (guint j = 0; j < self->running->len; j++) {
            /* check if app_id matches a running window */
        }
        DockIcon *icon = dock_icon_new(app_id, "application-x-executable-symbolic", app_id);
        gtk_flow_box_insert(self->box, GTK_WIDGET(icon), -1);
    }
}

void
dock_app_list_pin(DockAppList *self, const char *app_id) {
    g_ptr_array_add(self->pinned, g_strdup(app_id));
    dock_app_list_save(self);
    dock_app_list_refresh(self);
}

void
dock_app_list_unpin(DockAppList *self, const char *app_id) {
    for (guint i = 0; i < self->pinned->len; i++) {
        if (g_strcmp0(g_ptr_array_index(self->pinned, i), app_id) == 0) {
            g_ptr_array_remove_index(self->pinned, i);
            break;
        }
    }
    dock_app_list_save(self);
    dock_app_list_refresh(self);
}

gboolean
dock_app_list_is_pinned(DockAppList *self, const char *app_id) {
    for (guint i = 0; i < self->pinned->len; i++) {
        if (g_strcmp0(g_ptr_array_index(self->pinned, i), app_id) == 0)
            return TRUE;
    }
    return FALSE;
}

void
dock_app_list_save(DockAppList *self) {
    g_autoptr(JsonBuilder) builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "pinned_apps");
    json_builder_begin_array(builder);
    for (guint i = 0; i < self->pinned->len; i++)
        json_builder_add_string_value(builder, g_ptr_array_index(self->pinned, i));
    json_builder_end_array(builder);
    json_builder_end_object(builder);

    g_autoptr(JsonNode) root = json_builder_get_root(builder);
    g_autoptr(JsonGenerator) gen = json_generator_new();
    json_generator_set_root(gen, root);
    json_generator_set_pretty(gen, TRUE);
    g_autofree char *text = json_generator_to_data(gen, NULL);
    if (text) g_file_set_contents(self->config_path, text, -1, NULL);
}

static void
dock_app_list_init(DockAppList *self) {
    self->pinned = g_ptr_array_new_with_free_func(g_free);
    self->running = g_ptr_array_new_with_free_func(g_free);
    self->config_path = g_strdup_printf(
        "%s/.config/duncanos/dock.json", g_getenv("HOME"));
}

static void
dock_app_list_finalize(GObject *obj) {
    DockAppList *self = DUC_DOCK_APP_LIST(obj);
    g_ptr_array_unref(self->pinned);
    g_ptr_array_unref(self->running);
    g_free(self->config_path);
    G_OBJECT_CLASS(dock_app_list_parent_class)->finalize(obj);
}

static void
dock_app_list_class_init(DockAppListClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = dock_app_list_finalize;
}

DockAppList *
dock_app_list_new(void) {
    return g_object_new(DUC_TYPE_DOCK_APP_LIST, NULL);
}
