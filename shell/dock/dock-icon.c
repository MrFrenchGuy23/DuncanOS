#include "dock-icon.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"
#include <math.h>

extern gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len);

struct _DockIcon {
    GtkButton parent_instance;

    char *app_id;
    char *icon_name;
    GtkWidget *icon;
    GtkWidget *badge;
    GtkWidget *dot;
    gboolean is_running;
    gboolean is_pinned;
    int badge_count;
    gboolean hovered;
    guint anim_id;
};

G_DEFINE_TYPE(DockIcon, dock_icon, GTK_TYPE_BUTTON)

static void on_quit_clicked(GtkButton *b, gpointer d) {
    DockIcon *icon = DOCK_ICON(d);
    struct duc_ipc_payload_app_entry entry;
    memset(&entry, 0, sizeof(entry));
    strncpy(entry.id, icon->app_id, sizeof(entry.id) - 1);
    duc_ipc_send(DUC_IPC_APP_QUIT, 0, &entry, sizeof(entry));
}

static void on_show_all_clicked(GtkButton *b, gpointer d) {
    DockIcon *icon = DOCK_ICON(d);
    duc_info("Show all windows for %s", icon->app_id);
}

static void on_options_clicked(GtkButton *b, gpointer d) {
    DockIcon *icon = DOCK_ICON(d);
    struct duc_ipc_payload_app_entry entry;
    memset(&entry, 0, sizeof(entry));
    strncpy(entry.id, icon->app_id, sizeof(entry.id) - 1);
    duc_ipc_send(DUC_IPC_APP_INFO, 0, &entry, sizeof(entry));
}

static void on_right_click(GtkGestureClick *gesture, gint n_press, gdouble x, gdouble y, gpointer data) {
    DockIcon *self = DOCK_ICON(data);
    if (gtk_gesture_single_get_button(GTK_GESTURE_SINGLE(gesture)) != 3) return;

    GtkWidget *menu = gtk_popover_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);

    GtkWidget *quit_btn = gtk_button_new_with_label("Quit");
    g_signal_connect(quit_btn, "clicked", G_CALLBACK(on_quit_clicked), self);

    GtkWidget *show_all_btn = gtk_button_new_with_label("Show All Windows");
    g_signal_connect(show_all_btn, "clicked", G_CALLBACK(on_show_all_clicked), self);

    GtkWidget *options_btn = gtk_button_new_with_label("Options");
    g_signal_connect(options_btn, "clicked", G_CALLBACK(on_options_clicked), self);

    gtk_box_append(GTK_BOX(box), quit_btn);
    gtk_box_append(GTK_BOX(box), show_all_btn);
    gtk_box_append(GTK_BOX(box), options_btn);
    gtk_popover_set_child(GTK_POPOVER(menu), box);
    gtk_popover_present(GTK_POPOVER(menu));
}

static gboolean on_hover_enter(GtkEventControllerMotion *controller, gdouble x, gdouble y, gpointer data) {
    DockIcon *self = DOCK_ICON(data);
    self->hovered = TRUE;
    gtk_widget_add_css_class(GTK_WIDGET(self), "hovered");
    return GDK_EVENT_PROPAGATE;
}

static gboolean on_hover_leave(GtkEventControllerMotion *controller, gpointer data) {
    DockIcon *self = DOCK_ICON(data);
    self->hovered = FALSE;
    gtk_widget_remove_css_class(GTK_WIDGET(self), "hovered");
    return GDK_EVENT_PROPAGATE;
}

static void on_clicked(GtkButton *btn, gpointer data) {
    DockIcon *self = DOCK_ICON(data);
    duc_info("Dock icon clicked: %s", self->app_id);
    struct duc_ipc_payload_app_entry entry;
    memset(&entry, 0, sizeof(entry));
    strncpy(entry.id, self->app_id, sizeof(entry.id) - 1);
    duc_ipc_send(DUC_IPC_APP_LAUNCH, 0, &entry, sizeof(entry));
}

static void dock_icon_init(DockIcon *self) {
    self->is_running = FALSE;
    self->is_pinned = FALSE;
    self->badge_count = 0;
    self->hovered = FALSE;
    self->anim_id = 0;

    gtk_widget_add_css_class(GTK_WIDGET(self), "dock-icon");
    gtk_button_set_has_frame(GTK_BUTTON(self), FALSE);

    GtkWidget *overlay = gtk_overlay_new();
    gtk_widget_set_halign(overlay, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(overlay, GTK_ALIGN_CENTER);

    self->icon = gtk_image_new();
    gtk_image_set_pixel_size(GTK_IMAGE(self->icon), 48);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), self->icon);

    self->badge = gtk_label_new("");
    gtk_widget_add_css_class(self->badge, "dock-badge");
    gtk_widget_set_halign(self->badge, GTK_ALIGN_END);
    gtk_widget_set_valign(self->badge, GTK_ALIGN_START);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), self->badge);

    self->dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(self->dot, "running-dot");
    gtk_widget_set_halign(self->dot, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(self->dot, GTK_ALIGN_END);
    gtk_widget_set_margin_bottom(self->dot, 2);
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), self->dot);

    gtk_button_set_child(GTK_BUTTON(self), overlay);

    GtkGesture *right_click = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(right_click), 3);
    g_signal_connect(right_click, "pressed", G_CALLBACK(on_right_click), self);
    gtk_widget_add_controller(GTK_WIDGET(self), GTK_EVENT_CONTROLLER(right_click));

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "enter", G_CALLBACK(on_hover_enter), self);
    g_signal_connect(motion, "leave", G_CALLBACK(on_hover_leave), self);
    gtk_widget_add_controller(GTK_WIDGET(self), motion);

    g_signal_connect(self, "clicked", G_CALLBACK(on_clicked), self);

    gtk_widget_set_visible(self->badge, FALSE);
    gtk_widget_set_visible(self->dot, FALSE);
}

static void dock_icon_finalize(GObject *object) {
    DockIcon *self = DOCK_ICON(object);
    g_free(self->app_id);
    g_free(self->icon_name);
    G_OBJECT_CLASS(dock_icon_parent_class)->finalize(object);
}

static void dock_icon_class_init(DockIconClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = dock_icon_finalize;
}

DockIcon *dock_icon_new(const char *app_id, const char *icon_name, const char *label) {
    DockIcon *self = g_object_new(DOCK_TYPE_ICON, NULL);
    self->app_id = g_strdup(app_id);
    self->icon_name = g_strdup(icon_name);
    if (icon_name)
        gtk_image_set_from_icon_name(GTK_IMAGE(self->icon), icon_name);
    else
        gtk_image_set_from_icon_name(GTK_IMAGE(self->icon), "application-x-executable-symbolic");
    gtk_widget_set_tooltip_text(GTK_WIDGET(self), label ? label : app_id);
    return self;
}

void dock_icon_set_running(DockIcon *self, gboolean running) {
    g_return_if_fail(DOCK_IS_ICON(self));
    self->is_running = running;
    gtk_widget_set_visible(self->dot, running);
}

void dock_icon_set_badge(DockIcon *self, int count) {
    g_return_if_fail(DOCK_IS_ICON(self));
    self->badge_count = count;
    if (count > 0) {
        char buf[16];
        snprintf(buf, sizeof(buf), "%d", count);
        gtk_label_set_text(GTK_LABEL(self->badge), buf);
        gtk_widget_set_visible(self->badge, TRUE);
    } else {
        gtk_widget_set_visible(self->badge, FALSE);
    }
}

void dock_icon_set_app_id(DockIcon *self, const char *app_id) {
    g_return_if_fail(DOCK_IS_ICON(self));
    g_free(self->app_id);
    self->app_id = g_strdup(app_id);
}

const char *dock_icon_get_app_id(DockIcon *self) {
    g_return_val_if_fail(DOCK_IS_ICON(self), NULL);
    return self->app_id;
}

void dock_icon_set_icon(DockIcon *self, const char *icon_name) {
    g_return_if_fail(DOCK_IS_ICON(self));
    g_free(self->icon_name);
    self->icon_name = g_strdup(icon_name);
    if (icon_name)
        gtk_image_set_from_icon_name(GTK_IMAGE(self->icon), icon_name);
}

gboolean dock_icon_get_running(DockIcon *self) {
    g_return_val_if_fail(DOCK_IS_ICON(self), FALSE);
    return self->is_running;
}

gboolean dock_icon_get_pinned(DockIcon *self) {
    g_return_val_if_fail(DOCK_IS_ICON(self), FALSE);
    return self->is_pinned;
}

void dock_icon_set_pinned(DockIcon *self, gboolean pinned) {
    g_return_if_fail(DOCK_IS_ICON(self));
    self->is_pinned = pinned;
}
