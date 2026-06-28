#include "settings-pane-accessibility.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <gtk/gtk.h>

struct _SettingsPaneAccessibility {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkWidget *voiceover;
    GtkWidget *zoom;
    GtkWidget *zoom_modifier;
    GtkWidget *zoom_style;
    GtkWidget *reduce_motion;
    GtkWidget *reduce_transparency;
    GtkWidget *increase_contrast;
    GtkWidget *audio_flash;
    GtkWidget *mono_audio;
    GtkWidget *sticky_keys;
    GtkWidget *slow_keys;
    GtkWidget *mouse_keys;
    GtkWidget *pointer_size;
    GtkWidget *pointer_color;
};

G_DEFINE_TYPE(SettingsPaneAccessibility, settings_pane_accessibility, GTK_TYPE_WIDGET)

static void settings_pane_accessibility_init(SettingsPaneAccessibility *self) {
    self->generic = settings_pane_generic_new("Accessibility",
        "Make DuncanOS easier to use", "preferences-desktop-accessibility-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    settings_pane_generic_add_section(self->generic, "Vision");

    GtkBox *vo_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *vo_lbl = gtk_label_new("VoiceOver (Screen Reader):");
    gtk_box_append(vo_row, GTK_WIDGET(vo_lbl));
    self->voiceover = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(vo_row, GTK_WIDGET(self->voiceover));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(vo_row));

    GtkBox *zoom_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *zoom_lbl = gtk_label_new("Zoom:");
    gtk_box_append(zoom_row, GTK_WIDGET(zoom_lbl));
    self->zoom = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(zoom_row, GTK_WIDGET(self->zoom));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(zoom_row));

    GtkBox *zm_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *zm_lbl = gtk_label_new("Zoom modifier:");
    gtk_box_append(zm_row, GTK_WIDGET(zm_lbl));
    const char *mod_opts[] = {"Ctrl", "Alt", "Cmd", "Ctrl+Alt", NULL};
    GtkStringList *mod_sl = gtk_string_list_new(mod_opts);
    self->zoom_modifier = GTK_WIDGET(gtk_drop_down_new(G_LIST_MODEL(mod_sl), NULL));
    gtk_box_append(zm_row, GTK_WIDGET(self->zoom_modifier));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(zm_row));

    GtkBox *zs_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *zs_lbl = gtk_label_new("Zoom style:");
    gtk_box_append(zs_row, GTK_WIDGET(zs_lbl));
    const char *style_opts[] = {"Fullscreen", "Windowed", "Split Screen", NULL};
    GtkStringList *style_sl = gtk_string_list_new(style_opts);
    self->zoom_style = GTK_WIDGET(gtk_drop_down_new(G_LIST_MODEL(style_sl), NULL));
    gtk_box_append(zs_row, GTK_WIDGET(self->zoom_style));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(zs_row));

    settings_pane_generic_add_section(self->generic, "Display");

    GtkBox *rm_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *rm_lbl = gtk_label_new("Reduce motion:");
    gtk_box_append(rm_row, GTK_WIDGET(rm_lbl));
    self->reduce_motion = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(rm_row, GTK_WIDGET(self->reduce_motion));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(rm_row));

    GtkBox *rt_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *rt_lbl = gtk_label_new("Reduce transparency:");
    gtk_box_append(rt_row, GTK_WIDGET(rt_lbl));
    self->reduce_transparency = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(rt_row, GTK_WIDGET(self->reduce_transparency));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(rt_row));

    GtkBox *ic_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *ic_lbl = gtk_label_new("Increase contrast:");
    gtk_box_append(ic_row, GTK_WIDGET(ic_lbl));
    self->increase_contrast = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(ic_row, GTK_WIDGET(self->increase_contrast));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(ic_row));

    settings_pane_generic_add_section(self->generic, "Audio");

    GtkBox *af_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *af_lbl = gtk_label_new("Flash screen on alert:");
    gtk_box_append(af_row, GTK_WIDGET(af_lbl));
    self->audio_flash = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(af_row, GTK_WIDGET(self->audio_flash));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(af_row));

    GtkBox *ma_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *ma_lbl = gtk_label_new("Mono audio:");
    gtk_box_append(ma_row, GTK_WIDGET(ma_lbl));
    self->mono_audio = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(ma_row, GTK_WIDGET(self->mono_audio));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(ma_row));

    settings_pane_generic_add_section(self->generic, "Keyboard");

    GtkBox *sk_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *sk_lbl = gtk_label_new("Sticky Keys:");
    gtk_box_append(sk_row, GTK_WIDGET(sk_lbl));
    self->sticky_keys = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(sk_row, GTK_WIDGET(self->sticky_keys));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(sk_row));

    GtkBox *sw_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *sw_lbl = gtk_label_new("Slow Keys:");
    gtk_box_append(sw_row, GTK_WIDGET(sw_lbl));
    self->slow_keys = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(sw_row, GTK_WIDGET(self->slow_keys));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(sw_row));

    GtkBox *mk_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *mk_lbl = gtk_label_new("Mouse Keys:");
    gtk_box_append(mk_row, GTK_WIDGET(mk_lbl));
    self->mouse_keys = GTK_WIDGET(gtk_switch_new());
    gtk_box_append(mk_row, GTK_WIDGET(self->mouse_keys));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(mk_row));

    settings_pane_generic_add_section(self->generic, "Pointer");

    GtkBox *ps_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *ps_lbl = gtk_label_new("Pointer size:");
    gtk_box_append(ps_row, GTK_WIDGET(ps_lbl));
    self->pointer_size = GTK_WIDGET(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 16, 128, 8));
    gtk_widget_set_size_request(GTK_WIDGET(self->pointer_size), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->pointer_size), 24);
    gtk_box_append(ps_row, GTK_WIDGET(self->pointer_size));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(ps_row));

    GtkBox *pc_row = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    GtkWidget *pc_lbl = gtk_label_new("Pointer color:");
    gtk_box_append(pc_row, GTK_WIDGET(pc_lbl));
    const char *color_opts[] = {"Black", "White", "Red", "Blue", "Green", "Yellow", NULL};
    GtkStringList *color_sl = gtk_string_list_new(color_opts);
    self->pointer_color = GTK_WIDGET(gtk_drop_down_new(G_LIST_MODEL(color_sl), NULL));
    gtk_box_append(pc_row, GTK_WIDGET(self->pointer_color));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(pc_row));
}

static void settings_pane_accessibility_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_accessibility_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_accessibility_class_init(SettingsPaneAccessibilityClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
}

SettingsPaneAccessibility *settings_pane_accessibility_new(void) {
    return g_object_new(SETTINGS_PANE_ACCESSIBILITY_TYPE, NULL);
}
