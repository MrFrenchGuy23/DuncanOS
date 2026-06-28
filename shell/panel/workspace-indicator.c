#include "workspace-indicator.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"
#include <stdlib.h>

extern gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len);

struct _WorkspaceIndicator {
    GtkBox parent_instance;

    GPtrArray *buttons;
    int active_id;
};

G_DEFINE_TYPE(WorkspaceIndicator, workspace_indicator, GTK_TYPE_BOX)

static void on_workspace_clicked(GtkButton *btn, gpointer data) {
    int ws_id = GPOINTER_TO_INT(data);
    int payload = ws_id;
    duc_ipc_send(DUC_IPC_WORKSPACE_SWITCH, 0, &payload, sizeof(payload));
}

static void workspace_indicator_init(WorkspaceIndicator *self) {
    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_halign(GTK_WIDGET(self), GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(GTK_WIDGET(self), TRUE);
    self->buttons = g_ptr_array_new_with_free_func(g_object_unref);
    self->active_id = -1;
}

static void workspace_indicator_finalize(GObject *object) {
    WorkspaceIndicator *self = WORKSPACE_INDICATOR(object);
    g_ptr_array_unref(self->buttons);
    G_OBJECT_CLASS(workspace_indicator_parent_class)->finalize(object);
}

static void workspace_indicator_class_init(WorkspaceIndicatorClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = workspace_indicator_finalize;
}

WorkspaceIndicator *workspace_indicator_new(void) {
    return g_object_new(WORKSPACE_TYPE_INDICATOR, NULL);
}

void workspace_indicator_set_workspaces(WorkspaceIndicator *self, const struct duc_ipc_payload_workspace *workspaces, int count) {
    g_return_if_fail(WORKSPACE_IS_INDICATOR(self));

    for (guint i = 0; i < self->buttons->len; i++) {
        GtkWidget *btn = g_ptr_array_index(self->buttons, i);
        gtk_box_remove(GTK_BOX(self), btn);
    }
    g_ptr_array_set_size(self->buttons, 0);

    for (int i = 0; i < count; i++) {
        GtkWidget *btn = gtk_button_new_with_label(workspaces[i].name);
        gtk_widget_add_css_class(btn, "workspace-button");
        if (workspaces[i].active)
            gtk_widget_add_css_class(btn, "active");
        g_signal_connect(btn, "clicked", G_CALLBACK(on_workspace_clicked), GINT_TO_POINTER(workspaces[i].id));
        gtk_box_append(GTK_BOX(self), btn);
        g_ptr_array_add(self->buttons, btn);
    }

    self->active_id = -1;
    for (int i = 0; i < count; i++) {
        if (workspaces[i].active) {
            self->active_id = workspaces[i].id;
            break;
        }
    }
}

void workspace_indicator_set_active(WorkspaceIndicator *self, int workspace_id) {
    g_return_if_fail(WORKSPACE_IS_INDICATOR(self));
    for (guint i = 0; i < self->buttons->len; i++) {
        GtkWidget *btn = g_ptr_array_index(self->buttons, i);
        gtk_widget_remove_css_class(btn, "active");
    }
    for (guint i = 0; i < self->buttons->len; i++) {
        GtkWidget *btn = g_ptr_array_index(self->buttons, i);
        int btn_id = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "workspace-id"));
        if (btn_id == workspace_id) {
            gtk_widget_add_css_class(btn, "active");
            break;
        }
    }
    self->active_id = workspace_id;
}
