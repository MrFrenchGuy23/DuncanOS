#include "control-center.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"
#include <math.h>

extern gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len);

struct _ControlCenter {
    GtkPopover parent_instance;

    GtkWidget *wifi_switch;
    GtkWidget *bt_switch;
    GtkWidget *dnd_switch;
    GtkWidget *night_light_switch;
    GtkWidget *brightness_scale;
    GtkWidget *volume_scale;
    GtkWidget *media_box;
    GtkWidget *media_title;
    GtkWidget *media_artist;
    GtkWidget *media_play_btn;
};

G_DEFINE_TYPE(ControlCenter, control_center, GTK_TYPE_POPOVER)

static void on_toggle_changed(GtkSwitch *sw, gboolean state, gpointer data) {
    const char *key = (const char *)data;
    char buf[16];
    snprintf(buf, sizeof(buf), "%s=%d", key, state ? 1 : 0);
    if (strcmp(key, "wifi") == 0) {
        gboolean on = state;
        if (on) {
            struct duc_ipc_payload_settings_value val = {.type = 1};
            strcpy(val.key, "network.wifi");
            strcpy(val.value, "true");
            duc_ipc_send(DUC_IPC_SETTINGS_SET, 0, &val, sizeof(val));
        } else {
            struct duc_ipc_payload_settings_value val = {.type = 1};
            strcpy(val.key, "network.wifi");
            strcpy(val.value, "false");
            duc_ipc_send(DUC_IPC_SETTINGS_SET, 0, &val, sizeof(val));
        }
    } else if (strcmp(key, "bluetooth") == 0) {
        struct duc_ipc_payload_settings_value val = {.type = 1};
        strcpy(val.key, "bluetooth.enabled");
        strcpy(val.value, state ? "true" : "false");
        duc_ipc_send(DUC_IPC_SETTINGS_SET, 0, &val, sizeof(val));
    } else if (strcmp(key, "dnd") == 0) {
        duc_ipc_send(DUC_IPC_DND_SET, 0, &(int){state ? 1 : 0}, sizeof(int));
    } else if (strcmp(key, "nightlight") == 0) {
        struct duc_ipc_payload_settings_value val = {.type = 1};
        strcpy(val.key, "display.night_light");
        strcpy(val.value, state ? "true" : "false");
        duc_ipc_send(DUC_IPC_SETTINGS_SET, 0, &val, sizeof(val));
    }
}

static void on_brightness_changed(GtkRange *range, gpointer data) {
    gint value = (gint)gtk_range_get_value(range);
    uint32_t v = (uint32_t)value;
    duc_ipc_send(DUC_IPC_BRIGHTNESS_SET, 0, &v, sizeof(v));
}

static void on_volume_changed(GtkRange *range, gpointer data) {
    gint value = (gint)gtk_range_get_value(range);
    uint32_t v = (uint32_t)value;
    duc_ipc_send(DUC_IPC_VOLUME_SET, 0, &v, sizeof(v));
}

static void on_power_action(GtkButton *btn, gpointer data) {
    uintptr_t action = (uintptr_t)data;
    switch (action) {
        case 0: duc_ipc_send(DUC_IPC_POWER_LOCK, 0, NULL, 0); break;
        case 1: duc_ipc_send(DUC_IPC_POWER_REBOOT, 0, NULL, 0); break;
        case 2: duc_ipc_send(DUC_IPC_POWER_SHUTDOWN, 0, NULL, 0); break;
    }
}

static GtkWidget *make_toggle_row(const char *label, GtkWidget **switch_out) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_add_css_class(lbl, "control-center-label");
    GtkWidget *sw = gtk_switch_new();
    gtk_widget_set_valign(sw, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(box), lbl);
    gtk_box_append(GTK_BOX(box), sw);
    *switch_out = sw;
    return box;
}

static GtkWidget *make_slider_row(const char *label, gint min, gint max, gint value, GCallback cb, gpointer data) {
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_add_css_class(lbl, "control-center-label");
    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, min, max, 1);
    gtk_range_set_value(GTK_RANGE(scale), value);
    gtk_widget_set_hexpand(scale, TRUE);
    gtk_widget_add_css_class(scale, "slider");
    g_signal_connect(scale, "value-changed", cb, data);
    gtk_box_append(GTK_BOX(box), lbl);
    gtk_box_append(GTK_BOX(box), scale);
    return box;
}

static void on_media_play(GtkButton *btn, gpointer data) {
    duc_ipc_send(DUC_IPC_SETTINGS_SET, 0, NULL, 0);
}

static void control_center_init(ControlCenter *self) {
    gtk_widget_add_css_class(GTK_WIDGET(self), "control-center-popover");
    GtkWidget *main_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(main_box, 8);
    gtk_widget_set_margin_end(main_box, 8);
    gtk_widget_set_margin_top(main_box, 8);
    gtk_widget_set_margin_bottom(main_box, 8);

    GtkWidget *toggles_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *wifi_row = make_toggle_row("WiFi", &self->wifi_switch);
    g_signal_connect(self->wifi_switch, "notify::active", G_CALLBACK(on_toggle_changed), (gpointer)"wifi");
    GtkWidget *bt_row = make_toggle_row("Bluetooth", &self->bt_switch);
    g_signal_connect(self->bt_switch, "notify::active", G_CALLBACK(on_toggle_changed), (gpointer)"bluetooth");
    GtkWidget *dnd_row = make_toggle_row("Do Not Disturb", &self->dnd_switch);
    g_signal_connect(self->dnd_switch, "notify::active", G_CALLBACK(on_toggle_changed), (gpointer)"dnd");
    GtkWidget *nl_row = make_toggle_row("Night Light", &self->night_light_switch);
    g_signal_connect(self->night_light_switch, "notify::active", G_CALLBACK(on_toggle_changed), (gpointer)"nightlight");
    gtk_box_append(GTK_BOX(toggles_box), wifi_row);
    gtk_box_append(GTK_BOX(toggles_box), bt_row);
    gtk_box_append(GTK_BOX(toggles_box), dnd_row);
    gtk_box_append(GTK_BOX(toggles_box), nl_row);

    GtkWidget *sliders_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *brightness_row = make_slider_row("Brightness", 0, 100, 80, G_CALLBACK(on_brightness_changed), NULL);
    GtkWidget *volume_row = make_slider_row("Volume", 0, 100, 50, G_CALLBACK(on_volume_changed), NULL);
    gtk_box_append(GTK_BOX(sliders_box), brightness_row);
    gtk_box_append(GTK_BOX(sliders_box), volume_row);

    self->media_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(self->media_box, "media-card");
    self->media_title = gtk_label_new("");
    self->media_artist = gtk_label_new("");
    gtk_widget_add_css_class(self->media_title, "control-center-label");
    gtk_widget_add_css_class(self->media_artist, "control-center-label");
    GtkWidget *media_controls = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    self->media_play_btn = gtk_button_new_from_icon_name("media-playback-start-symbolic");
    g_signal_connect(self->media_play_btn, "clicked", G_CALLBACK(on_media_play), NULL);
    gtk_box_append(GTK_BOX(media_controls), self->media_play_btn);
    gtk_box_append(GTK_BOX(self->media_box), self->media_title);
    gtk_box_append(GTK_BOX(self->media_box), self->media_artist);
    gtk_box_append(GTK_BOX(self->media_box), media_controls);
    gtk_widget_set_visible(self->media_box, FALSE);

    GtkWidget *power_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    GtkWidget *lock_btn = gtk_button_new_with_label("Lock");
    gtk_widget_add_css_class(lock_btn, "power-button");
    g_signal_connect(lock_btn, "clicked", G_CALLBACK(on_power_action), (gpointer)(uintptr_t)0);
    GtkWidget *restart_btn = gtk_button_new_with_label("Restart");
    gtk_widget_add_css_class(restart_btn, "power-button");
    g_signal_connect(restart_btn, "clicked", G_CALLBACK(on_power_action), (gpointer)(uintptr_t)1);
    GtkWidget *shutdown_btn = gtk_button_new_with_label("Shutdown");
    gtk_widget_add_css_class(shutdown_btn, "power-button shutdown");
    g_signal_connect(shutdown_btn, "clicked", G_CALLBACK(on_power_action), (gpointer)(uintptr_t)2);
    gtk_box_append(GTK_BOX(power_box), lock_btn);
    gtk_box_append(GTK_BOX(power_box), restart_btn);
    gtk_box_append(GTK_BOX(power_box), shutdown_btn);

    gtk_box_append(GTK_BOX(main_box), toggles_box);
    gtk_box_append(GTK_BOX(main_box), sliders_box);
    gtk_box_append(GTK_BOX(main_box), self->media_box);
    gtk_box_append(GTK_BOX(main_box), power_box);

    gtk_popover_set_child(GTK_POPOVER(self), main_box);
}

static void control_center_class_init(ControlCenterClass *klass) {}

ControlCenter *control_center_new(void) {
    return g_object_new(CONTROL_TYPE_CENTER, NULL);
}

void control_center_set_brightness(ControlCenter *self, gint value) {
    g_return_if_fail(CONTROL_IS_CENTER(self));
    gtk_range_set_value(GTK_RANGE(self->brightness_scale), value);
}

void control_center_set_volume(ControlCenter *self, gint value) {
    g_return_if_fail(CONTROL_IS_CENTER(self));
    gtk_range_set_value(GTK_RANGE(self->volume_scale), value);
}

void control_center_set_wifi(ControlCenter *self, gboolean enabled) {
    g_return_if_fail(CONTROL_IS_CENTER(self));
    gtk_switch_set_active(GTK_SWITCH(self->wifi_switch), enabled);
}

void control_center_set_bluetooth(ControlCenter *self, gboolean enabled) {
    g_return_if_fail(CONTROL_IS_CENTER(self));
    gtk_switch_set_active(GTK_SWITCH(self->bt_switch), enabled);
}

void control_center_set_dnd(ControlCenter *self, gboolean enabled) {
    g_return_if_fail(CONTROL_IS_CENTER(self));
    gtk_switch_set_active(GTK_SWITCH(self->dnd_switch), enabled);
}

void control_center_set_night_light(ControlCenter *self, gboolean enabled) {
    g_return_if_fail(CONTROL_IS_CENTER(self));
    gtk_switch_set_active(GTK_SWITCH(self->night_light_switch), enabled);
}
