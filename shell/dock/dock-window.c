#include "dock-window.h"
#include "dock-icon.h"
#include "dock-app-list.h"
#include "docklet-trash.h"
#include "docklet-downloads.h"
#include <duncanos.h>

struct _DockWindow {
    GtkWindow parent;
    GtkFlowBox *icon_box;
    GtkRevealer *revealer;
    DockAppList *app_list;
    DockletTrash *trash;
    DockletDownloads *downloads;
    gboolean auto_hide;
    int position;
    int dock_size;
};

G_DEFINE_TYPE(DockWindow, dock_window, GTK_TYPE_WINDOW)

static void
on_window_enter(GtkEventControllerMotion *motion, gdouble x, gdouble y,
                gpointer data) {
    DockWindow *self = DUC_DOCK_WINDOW(data);
    if (self->auto_hide)
        gtk_revealer_set_reveal_child(self->revealer, TRUE);
}

static void
on_window_leave(GtkEventControllerMotion *motion, gpointer data) {
    DockWindow *self = DUC_DOCK_WINDOW(data);
    if (self->auto_hide)
        gtk_revealer_set_reveal_child(self->revealer, FALSE);
}

static void
dock_window_init(DockWindow *self) {
    self->dock_size = 64;
    self->auto_hide = FALSE;
    self->position = DUC_DOCK_BOTTOM;

    gtk_window_set_title(GTK_WINDOW(self), "Duncan Dock");
    gtk_window_set_default_size(GTK_WINDOW(self), -1, self->dock_size + 16);
    gtk_window_set_decorated(GTK_WINDOW(self), FALSE);
    gtk_widget_set_name(GTK_WIDGET(self), "duc-dock");

    gtk_widget_add_css_class(GTK_WIDGET(self), "dock-window");
    gtk_style_context_add_provider_for_display(
        gtk_widget_get_display(GTK_WIDGET(self)),
        GTK_STYLE_PROVIDER(gtk_css_provider_new()),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    GtkBox *outer = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));

    self->revealer = GTK_REVEALER(gtk_revealer_new());
    gtk_revealer_set_transition_type(self->revealer,
        GTK_REVEALER_TRANSITION_TYPE_SLIDE_UP);
    gtk_revealer_set_transition_duration(self->revealer, 200);
    gtk_revealer_set_reveal_child(self->revealer, TRUE);

    GtkBox *dock_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6));
    gtk_widget_set_name(GTK_WIDGET(dock_box), "dock-inner");
    gtk_widget_set_margin_start(GTK_WIDGET(dock_box), 8);
    gtk_widget_set_margin_end(GTK_WIDGET(dock_box), 8);
    gtk_widget_set_margin_top(GTK_WIDGET(dock_box), 4);
    gtk_widget_set_margin_bottom(GTK_WIDGET(dock_box), 4);

    gtk_widget_add_css_class(GTK_WIDGET(dock_box), "dock-box");

    self->icon_box = GTK_FLOW_BOX(gtk_flow_box_new());
    gtk_flow_box_set_selection_mode(self->icon_box, GTK_SELECTION_NONE);
    gtk_flow_box_set_min_children_per_line(self->icon_box, 1);
    gtk_flow_box_set_max_children_per_line(self->icon_box, 20);
    gtk_widget_set_halign(GTK_WIDGET(self->icon_box), GTK_ALIGN_CENTER);
    gtk_widget_set_valign(GTK_WIDGET(self->icon_box), GTK_ALIGN_CENTER);

    self->app_list = dock_app_list_new();
    dock_app_list_connect_box(self->app_list, self->icon_box);

    self->trash = docklet_trash_new();
    self->downloads = docklet_downloads_new();

    gtk_box_append(dock_box, GTK_WIDGET(self->trash));
    gtk_box_append(dock_box, GTK_WIDGET(self->icon_box));
    gtk_box_append(dock_box, GTK_WIDGET(self->downloads));
    gtk_revealer_set_child(self->revealer, GTK_WIDGET(dock_box));
    gtk_box_append(outer, GTK_WIDGET(self->revealer));
    gtk_window_set_child(GTK_WINDOW(self), GTK_WIDGET(outer));

    GtkEventControllerMotion *motion = GTK_EVENT_CONTROLLER_MOTION(
        gtk_event_controller_motion_new());
    g_signal_connect(motion, "enter", G_CALLBACK(on_window_enter), self);
    g_signal_connect(motion, "leave", G_CALLBACK(on_window_leave), self);
    gtk_widget_add_controller(GTK_WIDGET(self), GTK_EVENT_CONTROLLER(motion));
}

static void
dock_window_finalize(GObject *obj) {
    DockWindow *self = DUC_DOCK_WINDOW(obj);
    g_object_unref(self->app_list);
    G_OBJECT_CLASS(dock_window_parent_class)->finalize(obj);
}

static void
dock_window_class_init(DockWindowClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = dock_window_finalize;
}

DockWindow *
dock_window_new(GtkApplication *app) {
    return g_object_new(DUC_TYPE_DOCK_WINDOW,
        "application", app,
        "decorated", FALSE,
        "resizable", FALSE,
        NULL);
}

void
dock_window_set_position(DockWindow *self, int position) {
    self->position = position;
}

void
dock_window_set_auto_hide(DockWindow *self, gboolean enabled) {
    self->auto_hide = enabled;
    gtk_revealer_set_reveal_child(self->revealer, !enabled);
}

void
dock_window_update_apps(DockWindow *self) {
    dock_app_list_refresh(self->app_list);
}
