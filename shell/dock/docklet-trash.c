#include "docklet-trash.h"
#include <duncanos.h>

struct _DockletTrash {
    GtkWidget parent;
    GtkImage *icon;
    GtkLabel *badge;
    int item_count;
};

G_DEFINE_TYPE(DockletTrash, docklet_trash, GTK_TYPE_WIDGET)

static void
on_trash_clicked(GtkGestureClick *gesture, int n_press, double x, double y,
                 DockletTrash *self) {
    GtkWidget *parent = gtk_widget_get_ancestor(GTK_WIDGET(self), GTK_TYPE_WINDOW);
    GMenu *menu = g_menu_new();

    g_menu_append(menu, "Open Trash...", "app.open-trash");
    if (self->item_count > 0) {
        g_menu_append(menu, "Empty Trash", "app.empty-trash");
    }

    GtkWidget *popover = gtk_popover_menu_new_from_model(G_MENU_MODEL(menu));
    gtk_popover_set_autohide(GTK_POPOVER(popover), TRUE);
    gtk_popover_present(GTK_POPOVER(popover));
}

static void
docklet_trash_init(DockletTrash *self) {
    gtk_widget_set_name(GTK_WIDGET(self), "docklet-trash");
    gtk_widget_set_size_request(GTK_WIDGET(self), 48, 48);

    GtkOverlay *overlay = GTK_OVERLAY(gtk_overlay_new());

    self->icon = GTK_IMAGE(gtk_image_new_from_icon_name(
        "user-trash-symbolic"));
    gtk_widget_set_halign(GTK_WIDGET(self->icon), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(self->icon), GTK_ALIGN_CENTER);

    self->badge = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_halign(GTK_WIDGET(self->badge), GTK_ALIGN_END);
    gtk_widget_set_valign(GTK_WIDGET(self->badge), GTK_ALIGN_START);
    gtk_widget_add_css_class(GTK_WIDGET(self->badge), "badge");

    gtk_overlay_set_child(overlay, GTK_WIDGET(self->icon));
    gtk_overlay_add_overlay(overlay, GTK_WIDGET(self->badge));

    gtk_widget_set_parent(GTK_WIDGET(overlay), GTK_WIDGET(self));

    GtkGestureClick *click = GTK_GESTURE_CLICK(gtk_gesture_click_new());
    g_signal_connect(click, "pressed", G_CALLBACK(on_trash_clicked), self);
    gtk_widget_add_controller(GTK_WIDGET(self),
        GTK_EVENT_CONTROLLER(click));
}

static void
docklet_trash_finalize(GObject *obj) {
    G_OBJECT_CLASS(docklet_trash_parent_class)->finalize(obj);
}

static void
docklet_trash_class_init(DockletTrashClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = docklet_trash_finalize;
}

DockletTrash *
docklet_trash_new(void) {
    return g_object_new(DUC_TYPE_DOCKLET_TRASH, NULL);
}

void
docklet_trash_update_count(DockletTrash *self, int count) {
    self->item_count = count;
    if (count > 0) {
        gtk_label_set_label(self->badge,
            count > 99 ? "99+" : g_strdup_printf("%d", count));
        gtk_widget_set_visible(GTK_WIDGET(self->badge), TRUE);
    } else {
        gtk_widget_set_visible(GTK_WIDGET(self->badge), FALSE);
    }
}
