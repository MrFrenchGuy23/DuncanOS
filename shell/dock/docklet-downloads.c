#include "docklet-downloads.h"
#include <duncanos.h>

struct _DockletDownloads {
    GtkWidget parent;
    GtkImage *icon;
    GtkLabel *badge;
    GFileMonitor *monitor;
    int download_count;
};

G_DEFINE_TYPE(DockletDownloads, docklet_downloads, GTK_TYPE_WIDGET)

static void
on_downloads_clicked(GtkGestureClick *gesture, int n_press, double x, double y,
                     DockletDownloads *self) {
    g_autofree char *path = g_strdup_printf("%s/Downloads", g_getenv("HOME"));
    gchar *argv[] = {"duc-files", path, NULL};
    g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH,
                  NULL, NULL, NULL, NULL);
}

static void
docklet_downloads_init(DockletDownloads *self) {
    gtk_widget_set_name(GTK_WIDGET(self), "docklet-downloads");
    gtk_widget_set_size_request(GTK_WIDGET(self), 48, 48);

    self->icon = GTK_IMAGE(gtk_image_new_from_icon_name(
        "folder-download-symbolic"));
    gtk_widget_set_halign(GTK_WIDGET(self->icon), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(self->icon), GTK_ALIGN_CENTER);

    self->badge = GTK_LABEL(gtk_label_new(""));
    gtk_widget_set_halign(GTK_WIDGET(self->badge), GTK_ALIGN_END);
    gtk_widget_set_valign(GTK_WIDGET(self->badge), GTK_ALIGN_START);
    gtk_widget_add_css_class(GTK_WIDGET(self->badge), "badge");
    gtk_widget_set_visible(GTK_WIDGET(self->badge), FALSE);

    GtkBox *box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_box_append(box, GTK_WIDGET(self->badge));
    gtk_box_append(box, GTK_WIDGET(self->icon));
    gtk_widget_set_parent(GTK_WIDGET(box), GTK_WIDGET(self));

    GtkGestureClick *click = GTK_GESTURE_CLICK(gtk_gesture_click_new());
    g_signal_connect(click, "pressed", G_CALLBACK(on_downloads_clicked), self);
    gtk_widget_add_controller(GTK_WIDGET(self),
        GTK_EVENT_CONTROLLER(click));
}

static void
docklet_downloads_finalize(GObject *obj) {
    DockletDownloads *self = DUC_DOCKLET_DOWNLOADS(obj);
    if (self->monitor) g_object_unref(self->monitor);
    G_OBJECT_CLASS(docklet_downloads_parent_class)->finalize(obj);
}

static void
docklet_downloads_class_init(DockletDownloadsClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = docklet_downloads_finalize;
}

DockletDownloads *
docklet_downloads_new(void) {
    return g_object_new(DUC_TYPE_DOCKLET_DOWNLOADS, NULL);
}
