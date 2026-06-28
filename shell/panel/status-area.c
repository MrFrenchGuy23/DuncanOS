#include "status-area.h"
#include "clock-widget.h"
#include "control-center.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"

extern gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len);

struct _StatusArea {
    GtkBox parent_instance;

    GtkWidget *network_btn;
    GtkWidget *volume_btn;
    GtkWidget *battery_box;
    GtkWidget *battery_icon;
    GtkWidget *battery_label;
    ClockWidget *clock;
    GtkWidget *control_center_btn;
    ControlCenter *control_center;
};

G_DEFINE_TYPE(StatusArea, status_area, GTK_TYPE_BOX)

static void on_volume_value_changed(GtkRange *range, gpointer data) {
    uint32_t v = (uint32_t)gtk_range_get_value(range);
    duc_ipc_send(DUC_IPC_VOLUME_SET, 0, &v, sizeof(v));
}

static void on_network_clicked(GtkButton *btn, gpointer data) {
    GtkWidget *popover = gtk_popover_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *sw = gtk_switch_new();
    GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_append(GTK_BOX(row), gtk_label_new("WiFi"));
    gtk_box_append(GTK_BOX(row), sw);
    gtk_box_append(GTK_BOX(box), row);
    gtk_widget_set_margin_top(box, 8);
    gtk_widget_set_margin_bottom(box, 8);
    gtk_widget_set_margin_start(box, 12);
    gtk_widget_set_margin_end(box, 12);
    gtk_popover_set_child(GTK_POPOVER(popover), box);
    gtk_popover_present(GTK_POPOVER(popover));
}

static void on_volume_clicked(GtkButton *btn, gpointer data) {
    StatusArea *self = STATUS_AREA(data);
    GtkWidget *popover = gtk_popover_new();
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_widget_set_size_request(scale, 150, -1);
    g_signal_connect(scale, "value-changed", G_CALLBACK(on_volume_value_changed), NULL);
    gtk_box_append(GTK_BOX(box), scale);
    gtk_widget_set_margin_top(box, 8);
    gtk_widget_set_margin_bottom(box, 8);
    gtk_widget_set_margin_start(box, 12);
    gtk_widget_set_margin_end(box, 12);
    gtk_popover_set_child(GTK_POPOVER(popover), box);
    gtk_popover_present(GTK_POPOVER(popover));
}

static void on_control_center_clicked(GtkButton *btn, gpointer data) {
    StatusArea *self = STATUS_AREA(data);
    gtk_popover_present(GTK_POPOVER(self->control_center));
}

static void status_area_init(StatusArea *self) {
    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_set_halign(GTK_WIDGET(self), GTK_ALIGN_END);

    self->network_btn = gtk_button_new_from_icon_name("network-wireless-symbolic");
    gtk_widget_add_css_class(self->network_btn, "status-button");
    g_signal_connect(self->network_btn, "clicked", G_CALLBACK(on_network_clicked), self);
    gtk_box_append(GTK_BOX(self), self->network_btn);

    self->volume_btn = gtk_button_new_from_icon_name("audio-volume-medium-symbolic");
    gtk_widget_add_css_class(self->volume_btn, "status-button");
    g_signal_connect(self->volume_btn, "clicked", G_CALLBACK(on_volume_clicked), self);
    gtk_box_append(GTK_BOX(self), self->volume_btn);

    self->battery_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    self->battery_icon = gtk_image_new_from_icon_name("battery-good-symbolic");
    self->battery_label = gtk_label_new("");
    gtk_widget_add_css_class(self->battery_label, "clock");
    gtk_box_append(GTK_BOX(self->battery_box), self->battery_icon);
    gtk_box_append(GTK_BOX(self->battery_box), self->battery_label);
    gtk_box_append(GTK_BOX(self), self->battery_box);

    self->clock = clock_widget_new();
    gtk_box_append(GTK_BOX(self), GTK_WIDGET(self->clock));

    self->control_center = control_center_new();
    self->control_center_btn = gtk_button_new_from_icon_name("preferences-system-symbolic");
    gtk_widget_add_css_class(self->control_center_btn, "status-button");
    g_signal_connect(self->control_center_btn, "clicked", G_CALLBACK(on_control_center_clicked), self);
    gtk_box_append(GTK_BOX(self), self->control_center_btn);
}

static void status_area_class_init(StatusAreaClass *klass) {}

StatusArea *status_area_new(void) {
    return g_object_new(STATUS_TYPE_AREA, NULL);
}

void status_area_set_battery(StatusArea *self, int percent, gboolean charging) {
    g_return_if_fail(STATUS_IS_AREA(self));
    char buf[16];
    snprintf(buf, sizeof(buf), "%d%%", percent);
    gtk_label_set_text(GTK_LABEL(self->battery_label), buf);

    const char *icon = "battery-good-symbolic";
    if (charging) icon = "battery-charging-symbolic";
    else if (percent < 15) icon = "battery-caution-symbolic";
    else if (percent < 40) icon = "battery-low-symbolic";
    gtk_image_set_from_icon_name(GTK_IMAGE(self->battery_icon), icon);
}

void status_area_set_network(StatusArea *self, gboolean connected, const char *ssid) {
    g_return_if_fail(STATUS_IS_AREA(self));
    gtk_image_set_from_icon_name(GTK_IMAGE(self->network_btn),
        connected ? "network-wireless-symbolic" : "network-wireless-offline-symbolic");
}

void status_area_set_volume(StatusArea *self, int percent) {
    g_return_if_fail(STATUS_IS_AREA(self));
    const char *icon = "audio-volume-medium-symbolic";
    if (percent == 0) icon = "audio-volume-muted-symbolic";
    else if (percent < 33) icon = "audio-volume-low-symbolic";
    else if (percent > 66) icon = "audio-volume-high-symbolic";
    gtk_image_set_from_icon_name(GTK_IMAGE(self->volume_btn), icon);
}

void status_area_update_clock_format(StatusArea *self, gboolean use_24h) {
    clock_widget_set_24h(self->clock, use_24h);
}
