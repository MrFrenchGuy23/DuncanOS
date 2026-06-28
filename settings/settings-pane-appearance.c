#include "settings-pane-appearance.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <duc-log.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>

struct _SettingsPaneAppearance {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkFlowBox *wallpaper_grid;
    SettingsLivePreview *live_preview;
    GtkToggleButton *light_btn;
    GtkToggleButton *dark_btn;
    GtkDropDown *dock_pos;
    GtkScale *dock_size;
    GtkSwitch *dock_autohide;
    GtkDropDown *animations;
    GtkSwitch *blur;
    GtkSwitch *vibrancy;
    GtkStringList *wallpaper_list;
    char *selected_wallpaper;
};

G_DEFINE_TYPE(SettingsPaneAppearance, settings_pane_appearance, GTK_TYPE_WIDGET)

static void on_wallpaper_selected(GtkFlowBox *box, GtkFlowBoxChild *child, gpointer user_data) {
    SettingsPaneAppearance *self = SETTINGS_PANE_APPEARANCE(user_data);
    guint idx = gtk_flow_box_child_get_index(child);
    char *path = gtk_string_list_get_string(self->wallpaper_list, idx);
    g_free(self->selected_wallpaper);
    self->selected_wallpaper = g_strdup(path);
    settings_live_preview_set_wallpaper(self->live_preview, path);
    settings_live_preview_update(self->live_preview);
    duc_info("Wallpaper selected: %s", path);
}

static void on_wallpaper_dialog_response(GtkNativeDialog *dlg, int resp, gpointer ud) {
    SettingsPaneAppearance *self = SETTINGS_PANE_APPEARANCE(ud);
    if (resp == GTK_RESPONSE_ACCEPT) {
        GFile *f = gtk_file_chooser_get_file(GTK_FILE_CHOOSER(dlg));
        if (f) {
            char *p = g_file_get_path(f);
            g_free(self->selected_wallpaper);
            self->selected_wallpaper = g_strdup(p);
            settings_live_preview_set_wallpaper(self->live_preview, p);
            settings_live_preview_update(self->live_preview);
            duc_info("Custom wallpaper: %s", p);
            g_free(p);
            g_object_unref(f);
        }
    }
    g_object_unref(dlg);
}

static void on_choose_wallpaper(GtkButton *btn, gpointer user_data) {
    SettingsPaneAppearance *self = SETTINGS_PANE_APPEARANCE(user_data);
    GtkFileChooserNative *fc = gtk_file_chooser_native_new("Choose Wallpaper",
        GTK_WINDOW(gtk_widget_get_ancestor(GTK_WIDGET(self), GTK_TYPE_WINDOW)),
        GTK_FILE_CHOOSER_ACTION_OPEN, "_Open", "_Cancel");
    GtkFileFilter *filter = gtk_file_filter_new();
    gtk_file_filter_add_pixbuf_formats(filter);
    gtk_file_chooser_set_filter(GTK_FILE_CHOOSER(fc), filter);
    g_signal_connect(fc, "response", G_CALLBACK(on_wallpaper_dialog_response), self);
    gtk_native_dialog_show(GTK_NATIVE_DIALOG(fc));
}

static void on_theme_toggle(GtkToggleButton *btn, gpointer user_data) {
    SettingsPaneAppearance *self = SETTINGS_PANE_APPEARANCE(user_data);
    gboolean dark = gtk_toggle_button_get_active(self->dark_btn);
    settings_live_preview_set_dark_mode(self->live_preview, dark);
    settings_live_preview_update(self->live_preview);
    duc_info("Theme mode: %s", dark ? "dark" : "light");
}

static void on_accent_color(GtkColorButton *btn, gpointer user_data) {
    SettingsPaneAppearance *self = SETTINGS_PANE_APPEARANCE(user_data);
    GdkRGBA rgba;
    gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(btn), &rgba);
    char buf[32];
    g_snprintf(buf, sizeof(buf), "#%02x%02x%02x",
               (int)(rgba.red * 255), (int)(rgba.green * 255), (int)(rgba.blue * 255));
    settings_live_preview_set_accent_color(self->live_preview, buf);
    settings_live_preview_update(self->live_preview);
}

static void settings_pane_appearance_finalize(GObject *obj) {
    SettingsPaneAppearance *self = SETTINGS_PANE_APPEARANCE(obj);
    g_free(self->selected_wallpaper);
    G_OBJECT_CLASS(settings_pane_appearance_parent_class)->finalize(obj);
}

static void build_wallpaper_section(SettingsPaneAppearance *self) {
    settings_pane_generic_add_section(self->generic, "Wallpaper");

    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scroll, -1, 180);

    self->wallpaper_grid = GTK_FLOW_BOX(gtk_flow_box_new());
    gtk_flow_box_set_min_children_per_line(self->wallpaper_grid, 3);
    gtk_flow_box_set_max_children_per_line(self->wallpaper_grid, 6);
    gtk_flow_box_set_selection_mode(self->wallpaper_grid, GTK_SELECTION_SINGLE);
    gtk_widget_add_css_class(GTK_WIDGET(self->wallpaper_grid), "wallpaper-grid");
    g_signal_connect(self->wallpaper_grid, "child-activated", G_CALLBACK(on_wallpaper_selected), self);

    self->wallpaper_list = gtk_string_list_new(NULL);

    const char *defaults[] = {
        "Abstract", "Beach", "Forest", "Mountains", "City", "Night",
        "Aurora", "Minimal", "Geometric", "Gradient"
    };
    for (int i = 0; i < G_N_ELEMENTS(defaults); i++) {
        gtk_string_list_append(self->wallpaper_list, defaults[i]);
        GtkWidget *thumb = gtk_button_new_with_label(defaults[i]);
        gtk_widget_set_size_request(thumb, 80, 60);
        gtk_flow_box_append(self->wallpaper_grid, thumb);
    }

    GtkWidget *choose_btn = gtk_button_new_with_label("Choose File...");
    g_signal_connect(choose_btn, "clicked", G_CALLBACK(on_choose_wallpaper), self);
    gtk_flow_box_append(self->wallpaper_grid, choose_btn);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(self->wallpaper_grid));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), scroll);
}

static void build_theme_section(SettingsPaneAppearance *self) {
    settings_pane_generic_add_section(self->generic, "Theme");

    GtkWidget *theme_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    self->light_btn = GTK_TOGGLE_BUTTON(gtk_toggle_button_new_with_label("Light"));
    self->dark_btn = GTK_TOGGLE_BUTTON(gtk_toggle_button_new_with_label("Dark"));
    gtk_toggle_button_set_active(self->light_btn, TRUE);
    gtk_toggle_button_set_group(self->dark_btn, self->light_btn);
    g_signal_connect(self->light_btn, "toggled", G_CALLBACK(on_theme_toggle), self);
    gtk_box_append(GTK_BOX(theme_row), GTK_WIDGET(self->light_btn));
    gtk_box_append(GTK_BOX(theme_row), GTK_WIDGET(self->dark_btn));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), theme_row);

    GtkWidget *accent_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *accent_lbl = gtk_label_new("Accent Color:");
    gtk_box_append(GTK_BOX(accent_row), accent_lbl);

    const char *swatches[] = {"#4285f4", "#ea4335", "#fbbc04", "#34a853",
                              "#ff6d01", "#46bdc6", "#7b1fa2", "#e91e63"};
    for (int i = 0; i < G_N_ELEMENTS(swatches); i++) {
        GtkWidget *btn = gtk_color_button_new();
        GdkRGBA c;
        gdk_rgba_parse(&c, swatches[i]);
        gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(btn), &c);
        gtk_widget_set_size_request(btn, 28, 28);
        g_signal_connect(btn, "notify::rgba", G_CALLBACK(on_accent_color), self);
        gtk_box_append(GTK_BOX(accent_row), btn);
    }

    GtkWidget *custom = gtk_color_button_new();
    g_signal_connect(custom, "notify::rgba", G_CALLBACK(on_accent_color), self);
    gtk_box_append(GTK_BOX(accent_row), custom);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), accent_row);
}

static void settings_pane_appearance_init(SettingsPaneAppearance *self) {
    self->generic = settings_pane_generic_new("Appearance", "Customize the look and feel of your desktop", "preferences-desktop-theme-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    self->live_preview = settings_live_preview_new();
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), GTK_WIDGET(self->live_preview));

    build_wallpaper_section(self);
    build_theme_section(self);

    settings_pane_generic_add_section(self->generic, "Dock");
    GtkWidget *dock_row1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *pos_lbl = gtk_label_new("Position:");
    gtk_box_append(GTK_BOX(dock_row1), pos_lbl);
    const char *pos_opts[] = {"Bottom", "Left", "Right", NULL};
    GtkStringList *pos_sl = gtk_string_list_new(pos_opts);
    self->dock_pos = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(pos_sl), NULL));
    gtk_box_append(GTK_BOX(dock_row1), GTK_WIDGET(self->dock_pos));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), dock_row1);

    GtkWidget *dock_row2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *sz_lbl = gtk_label_new("Size:");
    gtk_box_append(GTK_BOX(dock_row2), sz_lbl);
    self->dock_size = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.5, 2.0, 0.1));
    gtk_widget_set_size_request(GTK_WIDGET(self->dock_size), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->dock_size), 1.0);
    gtk_box_append(GTK_BOX(dock_row2), GTK_WIDGET(self->dock_size));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), dock_row2);

    GtkWidget *dock_row3 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *ah_lbl = gtk_label_new("Auto-hide:");
    gtk_box_append(GTK_BOX(dock_row3), ah_lbl);
    self->dock_autohide = GTK_SWITCH(gtk_switch_new());
    gtk_box_append(GTK_BOX(dock_row3), GTK_WIDGET(self->dock_autohide));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), dock_row3);

    settings_pane_generic_add_section(self->generic, "Transparency & Effects");
    GtkWidget *anim_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *anim_lbl = gtk_label_new("Animations:");
    gtk_box_append(GTK_BOX(anim_row), anim_lbl);
    const char *anim_opts[] = {"None", "Essential", "Enhanced", NULL};
    GtkStringList *anim_sl = gtk_string_list_new(anim_opts);
    self->animations = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(anim_sl), NULL));
    gtk_drop_down_set_selected(self->animations, 1);
    gtk_box_append(GTK_BOX(anim_row), GTK_WIDGET(self->animations));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), anim_row);

    GtkWidget *blur_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *blur_lbl = gtk_label_new("Transparency blur:");
    gtk_box_append(GTK_BOX(blur_row), blur_lbl);
    self->blur = GTK_SWITCH(gtk_switch_new());
    gtk_switch_set_active(self->blur, TRUE);
    gtk_box_append(GTK_BOX(blur_row), GTK_WIDGET(self->blur));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), blur_row);

    GtkWidget *vib_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *vib_lbl = gtk_label_new("Vibrancy:");
    gtk_box_append(GTK_BOX(vib_row), vib_lbl);
    self->vibrancy = GTK_SWITCH(gtk_switch_new());
    gtk_box_append(GTK_BOX(vib_row), GTK_WIDGET(self->vibrancy));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), vib_row);
}

static void settings_pane_appearance_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_appearance_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_appearance_class_init(SettingsPaneAppearanceClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
    obj_class->finalize = settings_pane_appearance_finalize;
}

SettingsPaneAppearance *settings_pane_appearance_new(void) {
    return g_object_new(SETTINGS_PANE_APPEARANCE_TYPE, NULL);
}
