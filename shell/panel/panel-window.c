#include "panel-window.h"
#include "app-menu.h"
#include "workspace-indicator.h"
#include "status-area.h"
#include "duc-log.h"
#include <gdk/wayland/gdkwayland.h>
#include <wayland-client.h>
#include <wlr-layer-shell-unstable-v1-client-protocol.h>

struct _PanelWindow {
    GtkWindow parent_instance;

    GtkWidget *box;
    AppMenu *app_menu;
    WorkspaceIndicator *ws_indicator;
    StatusArea *status_area;
    struct zwlr_layer_surface_v1 *layer_surface;
};

G_DEFINE_TYPE(PanelWindow, panel_window, GTK_TYPE_WINDOW)

static void handle_layer_surface_configure(void *data, struct zwlr_layer_surface_v1 *surface, uint32_t serial, uint32_t width, uint32_t height) {
    zwlr_layer_surface_v1_ack_configure(surface, serial);
}

static void handle_layer_surface_closed(void *data, struct zwlr_layer_surface_v1 *surface) {}

static const struct zwlr_layer_surface_v1_listener layer_surface_listener = {
    .configure = handle_layer_surface_configure,
    .closed = handle_layer_surface_closed,
};

struct reg_data { struct zwlr_layer_shell_v1 *shell; };

static void registry_global(void *data, struct wl_registry *registry, uint32_t name, const char *interface, uint32_t version) {
    struct reg_data *rd = data;
    if (strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0)
        rd->shell = wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, 1);
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name) {}

static const struct wl_registry_listener registry_listener = {
    .global = registry_global,
    .global_remove = registry_global_remove,
};

static void on_window_realize(GtkWidget *widget, gpointer data) {
    PanelWindow *self = PANEL_WINDOW(data);
    GdkDisplay *display = gtk_widget_get_display(GTK_WIDGET(self));
    if (!GDK_IS_WAYLAND_DISPLAY(display)) {
        duc_warn("Panel requires Wayland display");
        return;
    }
    struct wl_display *wl_display = gdk_wayland_display_get_wl_display(GDK_WAYLAND_DISPLAY(display));
    GdkSurface *gdk_surface = gtk_native_get_surface(gtk_widget_get_native(GTK_WIDGET(self)));
    struct wl_surface *wl_surface = gdk_wayland_surface_get_wl_surface(gdk_surface);
    struct reg_data rd = {NULL};
    struct wl_registry *registry = wl_display_get_registry(wl_display);
    wl_registry_add_listener(registry, &registry_listener, &rd);
    wl_display_roundtrip(wl_display);
    wl_registry_destroy(registry);
    if (!rd.shell) {
        duc_error("Compositor does not support zwlr_layer_shell_v1");
        return;
    }
    self->layer_surface = zwlr_layer_shell_v1_get_layer_surface(
        rd.shell, wl_surface, NULL,
        ZWLR_LAYER_SHELL_V1_LAYER_TOP, "panel");
    zwlr_layer_surface_v1_add_listener(self->layer_surface, &layer_surface_listener, self);
    zwlr_layer_surface_v1_set_anchor(self->layer_surface,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
        ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
        ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
    zwlr_layer_surface_v1_set_exclusive_zone(self->layer_surface, 32);
    zwlr_layer_surface_v1_set_size(self->layer_surface, 0, 32);
    wl_surface_commit(wl_surface);
    wl_display_roundtrip(wl_display);
}

static void panel_window_init(PanelWindow *self) {
    gtk_window_set_decorated(GTK_WINDOW(self), FALSE);
    gtk_window_set_resizable(GTK_WINDOW(self), FALSE);
    gtk_widget_set_size_request(GTK_WIDGET(self), -1, 32);
    gtk_widget_set_name(GTK_WIDGET(self), "duc-panel-window");
    g_signal_connect(self, "realize", G_CALLBACK(on_window_realize), self);

    self->box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(self->box, TRUE);

    self->app_menu = app_menu_new();
    gtk_box_append(GTK_BOX(self->box), GTK_WIDGET(self->app_menu));

    self->ws_indicator = workspace_indicator_new();
    gtk_box_append(GTK_BOX(self->box), GTK_WIDGET(self->ws_indicator));

    self->status_area = status_area_new();
    gtk_box_append(GTK_BOX(self->box), GTK_WIDGET(self->status_area));

    gtk_window_set_child(GTK_WINDOW(self), self->box);
}

static void panel_window_finalize(GObject *object) {
    PanelWindow *self = PANEL_WINDOW(object);
    if (self->layer_surface)
        zwlr_layer_surface_v1_destroy(self->layer_surface);
    G_OBJECT_CLASS(panel_window_parent_class)->finalize(object);
}

static void panel_window_class_init(PanelWindowClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = panel_window_finalize;
}

PanelWindow *panel_window_new(GtkApplication *app) {
    PanelWindow *win = g_object_new(PANEL_TYPE_WINDOW, "application", app, NULL);
    return win;
}

void panel_window_handle_event(PanelWindow *self, const struct duc_ipc_msg *msg) {
    switch (msg->hdr.type) {
        case DUC_IPC_WORKSPACE_LIST: {
            int count = msg->hdr.payload_len / sizeof(struct duc_ipc_payload_workspace);
            workspace_indicator_set_workspaces(self->ws_indicator,
                (const struct duc_ipc_payload_workspace *)msg->payload, count);
            break;
        }
        case DUC_IPC_WINDOW_FOCUS: {
            if (msg->hdr.payload_len >= sizeof(struct duc_ipc_payload_window)) {
                const struct duc_ipc_payload_window *pw = (const struct duc_ipc_payload_window *)msg->payload;
                app_menu_set_active_app(self->app_menu, pw->title, pw->app_id);
            }
            break;
        }
        case DUC_IPC_BATTERY: {
            if (msg->hdr.payload_len >= 8) {
                int percent = *(const int *)msg->payload;
                int charging = *(const int *)(msg->payload + 4);
                status_area_set_battery(self->status_area, percent, !!charging);
            }
            break;
        }
        case DUC_IPC_VOLUME: {
            if (msg->hdr.payload_len >= 4) {
                int vol = *(const int *)msg->payload;
                status_area_set_volume(self->status_area, vol);
            }
            break;
        }
        case DUC_IPC_NETWORK_STATE: {
            if (msg->hdr.payload_len >= 4) {
                int connected = *(const int *)msg->payload;
                const char *ssid = msg->hdr.payload_len > 4 ? msg->payload + 4 : "";
                status_area_set_network(self->status_area, !!connected, ssid);
            }
            break;
        }
    }
}
