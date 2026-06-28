#include "settings-pane-display.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <gtk/gtk.h>
#include <duc-log.h>

struct _SettingsPaneDisplay {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkDropDown *resolution;
    GtkDropDown *refresh_rate;
    GtkScale *fractional_scale;
    GtkSwitch *night_light;
    GtkScale *warmth;
    GtkDropDown *night_schedule;
    GtkDrawingArea *arrangement;
    GtkWidget *color_profile_btn;
};

G_DEFINE_TYPE(SettingsPaneDisplay, settings_pane_display, GTK_TYPE_WIDGET)

static void on_night_light_toggle(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    SettingsPaneDisplay *self = SETTINGS_PANE_DISPLAY(user_data);
    gboolean active = gtk_switch_get_active(self->night_light);
    gtk_widget_set_sensitive(GTK_WIDGET(self->warmth), active);
    gtk_widget_set_sensitive(GTK_WIDGET(self->night_schedule), active);
    duc_info("Night Light: %s", active ? "on" : "off");
}

static void on_arrangement_draw(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer user_data) {
    cairo_set_source_rgb(cr, 0.2, 0.2, 0.22);
    cairo_paint(cr);
    cairo_set_source_rgb(cr, 0.3, 0.6, 0.9);
    cairo_rectangle(cr, 20, 20, w / 2 - 30, h - 40);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 0.4, 0.4, 0.45);
    cairo_rectangle(cr, w / 2 + 10, 40, w / 2 - 30, h - 80);
    cairo_fill(cr);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 14);
    cairo_move_to(cr, 30, 50);
    cairo_show_text(cr, "Display 1");
    cairo_move_to(cr, w / 2 + 20, 70);
    cairo_show_text(cr, "Display 2");
}

static void on_color_profile_response(GtkNativeDialog *dlg, int resp, gpointer user_data) {
    if (resp == GTK_RESPONSE_ACCEPT) {
        GFile *f = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dlg));
        if (f) {
            char *p = g_file_get_path(f);
            duc_info("Color profile imported: %s", p);
            g_free(p);
            g_object_unref(f);
        }
    }
    g_object_unref(dlg);
}

static void on_color_profile_import(GtkButton *btn, gpointer user_data) {
    SettingsPaneDisplay *self = SETTINGS_PANE_DISPLAY(user_data);
    GtkFileChooserNative *fc = gtk_file_chooser_native_new("Import Color Profile",
        GTK_WINDOW(gtk_widget_get_ancestor(GTK_WIDGET(self), GTK_TYPE_WINDOW)),
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Import", "_Cancel");
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_add_pattern(filter, "*.icc");
    gtk_file_filter_add_pattern(filter, "*.icm");
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(fc), filter);
    g_signal_connect(fc, "response", G_CALLBACK(on_color_profile_response), self);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(fc));
}

static void settings_pane_display_init(SettingsPaneDisplay *self) {
    self->generic = settings_pane_generic_new("Display", "Configure resolution, scaling, and display settings", "video-display-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    settings_pane_generic_add_section(self->generic, "Resolution & Refresh Rate");

    GtkWidget *res_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *res_lbl = gtk_label_new("Resolution:");
    gtk_box_append(GTK_BOX(res_row), res_lbl);
    const char *res_opts[] = {"1920x1080", "2560x1440", "3840x2160", "1366x768", "1280x720", NULL};
    GtkStringList *res_sl = gtk_string_list_new(res_opts);
    self->resolution = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(res_sl), NULL));
    gtk_box_append(GTK_BOX(res_row), GTK_WIDGET(self->resolution));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), res_row);

    GtkWidget *rr_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *rr_lbl = gtk_label_new("Refresh Rate:");
    gtk_box_append(GTK_BOX(rr_row), rr_lbl);
    const char *rr_opts[] = {"60 Hz", "120 Hz", "144 Hz", "165 Hz", "240 Hz", NULL};
    GtkStringList *rr_sl = gtk_string_list_new(rr_opts);
    self->refresh_rate = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(rr_sl), NULL));
    gtk_box_append(GTK_BOX(rr_row), GTK_WIDGET(self->refresh_rate));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), rr_row);

    settings_pane_generic_add_section(self->generic, "Scaling");
    GtkWidget *scale_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *scale_lbl = gtk_label_new("Fractional Scaling:");
    gtk_box_append(GTK_BOX(scale_row), scale_lbl);
    self->fractional_scale = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 1.0, 2.0, 0.25));
    gtk_widget_set_size_request(GTK_WIDGET(self->fractional_scale), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->fractional_scale), 1.0);
    gtk_scale_add_mark(self->fractional_scale, 1.0, GTK_POS_BOTTOM, "1x");
    gtk_scale_add_mark(self->fractional_scale, 1.25, GTK_POS_BOTTOM, NULL);
    gtk_scale_add_mark(self->fractional_scale, 1.5, GTK_POS_BOTTOM, NULL);
    gtk_scale_add_mark(self->fractional_scale, 1.75, GTK_POS_BOTTOM, NULL);
    gtk_scale_add_mark(self->fractional_scale, 2.0, GTK_POS_BOTTOM, "2x");
    gtk_box_append(GTK_BOX(scale_row), GTK_WIDGET(self->fractional_scale));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), scale_row);

    settings_pane_generic_add_section(self->generic, "Night Light");
    GtkWidget *nl_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *nl_lbl = gtk_label_new("Night Light:");
    gtk_box_append(GTK_BOX(nl_row), nl_lbl);
    self->night_light = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->night_light, "notify::active", G_CALLBACK(on_night_light_toggle), self);
    gtk_box_append(GTK_BOX(nl_row), GTK_WIDGET(self->night_light));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), nl_row);

    GtkWidget *warm_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *warm_lbl = gtk_label_new("Warmth:");
    gtk_box_append(GTK_BOX(warm_row), warm_lbl);
    self->warmth = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 2000, 6500, 100));
    gtk_widget_set_size_request(GTK_WIDGET(self->warmth), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->warmth), 3500);
    gtk_box_append(GTK_BOX(warm_row), GTK_WIDGET(self->warmth));
    gtk_widget_set_sensitive(GTK_WIDGET(self->warmth), FALSE);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), warm_row);

    GtkWidget *sched_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *sched_lbl = gtk_label_new("Schedule:");
    gtk_box_append(GTK_BOX(sched_row), sched_lbl);
    const char *sched_opts[] = {"Off", "Sunset to Sunrise", "Custom Schedule", NULL};
    GtkStringList *sched_sl = gtk_string_list_new(sched_opts);
    self->night_schedule = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(sched_sl), NULL));
    gtk_box_append(GTK_BOX(sched_row), GTK_WIDGET(self->night_schedule));
    gtk_widget_set_sensitive(GTK_WIDGET(self->night_schedule), FALSE);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), sched_row);

    settings_pane_generic_add_section(self->generic, "Arrangement");
    self->arrangement = GTK_DRAWING_AREA(gtk_drawing_area_new());
    gtk_widget_set_size_request(GTK_WIDGET(self->arrangement), -1, 120);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(self->arrangement), on_arrangement_draw, self, NULL);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(self->arrangement));

    settings_pane_generic_add_section(self->generic, "Color Profile");
    self->color_profile_btn = gtk_button_new_with_label("Import ICC Profile...");
    g_signal_connect(self->color_profile_btn, "clicked", G_CALLBACK(on_color_profile_import), self);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), self->color_profile_btn);
}

static void settings_pane_display_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_display_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_display_class_init(SettingsPaneDisplayClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
}

SettingsPaneDisplay *settings_pane_display_new(void) {
    return g_object_new(SETTINGS_PANE_DISPLAY_TYPE, NULL);
}
