#include "settings-pane-sound.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <gtk/gtk.h>
#include <duc-log.h>

struct _SettingsPaneSound {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkDropDown *output_device;
    GtkScale *output_volume;
    GtkScale *balance;
    GtkListBox *app_volume_list;
    GtkDropDown *input_device;
    GtkScale *input_gain;
    GtkSwitch *noise_cancellation;
    GtkSwitch *system_sounds;
};

G_DEFINE_TYPE(SettingsPaneSound, settings_pane_sound, GTK_TYPE_WIDGET)

static void on_volume_changed(GtkRange *range, gpointer user_data) {
    double val = gtk_range_get_value(range);
    duc_info("Output volume: %.0f%%", val);
}

static void on_gain_changed(GtkRange *range, gpointer user_data) {
    double val = gtk_range_get_value(range);
    duc_info("Input gain: %.0f%%", val);
}

static void settings_pane_sound_init(SettingsPaneSound *self) {
    self->generic = settings_pane_generic_new("Sound", "Configure audio input and output", "audio-speakers-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    settings_pane_generic_add_section(self->generic, "Output");

    GtkWidget *out_dev_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *out_dev_lbl = gtk_label_new("Device:");
    gtk_box_append(GTK_BOX(out_dev_row), out_dev_lbl);
    const char *out_opts[] = {"Built-in Speakers", "USB Headphones", "HDMI Output", "Bluetooth Speaker", NULL};
    GtkStringList *out_sl = gtk_string_list_new(out_opts);
    self->output_device = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(out_sl), NULL));
    gtk_box_append(GTK_BOX(out_dev_row), GTK_WIDGET(self->output_device));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), out_dev_row);

    GtkWidget *vol_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *vol_lbl = gtk_label_new("Volume:");
    gtk_box_append(GTK_BOX(vol_row), vol_lbl);
    self->output_volume = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1));
    gtk_widget_set_size_request(GTK_WIDGET(self->output_volume), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->output_volume), 75);
    g_signal_connect(self->output_volume, "value-changed", G_CALLBACK(on_volume_changed), self);
    gtk_box_append(GTK_BOX(vol_row), GTK_WIDGET(self->output_volume));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), vol_row);

    GtkWidget *bal_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *bal_lbl = gtk_label_new("Balance:");
    gtk_box_append(GTK_BOX(bal_row), bal_lbl);
    self->balance = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, -1.0, 1.0, 0.1));
    gtk_widget_set_size_request(GTK_WIDGET(self->balance), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->balance), 0.0);
    gtk_box_append(GTK_BOX(bal_row), GTK_WIDGET(self->balance));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), bal_row);

    settings_pane_generic_add_section(self->generic, "Per-App Volume");
    self->app_volume_list = GTK_LIST_BOX(gtk_list_box_new());

    const char *apps[][2] = {{"Browser", "80"}, {"Music Player", "100"}, {"Terminal", "60"}, {"Game", "100"}};
    for (int i = 0; i < G_N_ELEMENTS(apps); i++) {
        GtkWidget *approw = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        GtkWidget *albl = gtk_label_new(apps[i][0]);
        gtk_label_set_xalign(GTK_LABEL(albl), 0.0);
        gtk_widget_set_hexpand(albl, TRUE);
        GtkWidget *ascale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
        gtk_widget_set_size_request(ascale, 120, -1);
        gtk_range_set_value(GTK_RANGE(ascale), atof(apps[i][1]));
        gtk_box_append(GTK_BOX(approw), albl);
        gtk_box_append(GTK_BOX(approw), ascale);
        gtk_list_box_append(self->app_volume_list, approw);
    }
    gtk_widget_set_size_request(GTK_WIDGET(self->app_volume_list), -1, 120);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(self->app_volume_list));

    settings_pane_generic_add_section(self->generic, "Input");

    GtkWidget *in_dev_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *in_dev_lbl = gtk_label_new("Input Device:");
    gtk_box_append(GTK_BOX(in_dev_row), in_dev_lbl);
    const char *in_opts[] = {"Built-in Microphone", "USB Microphone", "Headset", NULL};
    GtkStringList *in_sl = gtk_string_list_new(in_opts);
    self->input_device = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(in_sl), NULL));
    gtk_box_append(GTK_BOX(in_dev_row), GTK_WIDGET(self->input_device));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), in_dev_row);

    GtkWidget *gain_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *gain_lbl = gtk_label_new("Input Gain:");
    gtk_box_append(GTK_BOX(gain_row), gain_lbl);
    self->input_gain = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 200, 5));
    gtk_widget_set_size_request(GTK_WIDGET(self->input_gain), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->input_gain), 100);
    g_signal_connect(self->input_gain, "value-changed", G_CALLBACK(on_gain_changed), self);
    gtk_box_append(GTK_BOX(gain_row), GTK_WIDGET(self->input_gain));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), gain_row);

    GtkWidget *nc_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *nc_lbl = gtk_label_new("Noise Cancellation:");
    gtk_box_append(GTK_BOX(nc_row), nc_lbl);
    self->noise_cancellation = GTK_SWITCH(gtk_switch_new());
    gtk_box_append(GTK_BOX(nc_row), GTK_WIDGET(self->noise_cancellation));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), nc_row);

    GtkWidget *ss_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ss_lbl = gtk_label_new("System Sounds:");
    gtk_box_append(GTK_BOX(ss_row), ss_lbl);
    self->system_sounds = GTK_SWITCH(gtk_switch_new());
    gtk_switch_set_active(self->system_sounds, TRUE);
    gtk_box_append(GTK_BOX(ss_row), GTK_WIDGET(self->system_sounds));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), ss_row);
}

static void settings_pane_sound_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_sound_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_sound_class_init(SettingsPaneSoundClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
}

SettingsPaneSound *settings_pane_sound_new(void) {
    return g_object_new(SETTINGS_PANE_SOUND_TYPE, NULL);
}
