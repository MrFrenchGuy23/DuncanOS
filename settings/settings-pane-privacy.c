#include "settings-pane-privacy.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <duc-log.h>
#include <gtk/gtk.h>

struct _SettingsPanePrivacy {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkSpinButton *auto_lock_timer;
    GtkDropDown *lock_type;
    GtkGrid *permission_grid;
    GtkSwitch *location_services;
    GtkSwitch *analytics;
};

G_DEFINE_TYPE(SettingsPanePrivacy, settings_pane_privacy, GTK_TYPE_WIDGET)

static const char *demo_apps[] = {"Camera", "Microphone", "Files", "Maps", "Browser", "Terminal"};

static void on_location_toggle(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    gboolean active = gtk_switch_get_active(GTK_SWITCH(obj));
    duc_info("Location Services: %s", active ? "enabled" : "disabled");
}

static void on_analytics_toggle(GObject *obj, GParamSpec *pspec, gpointer user_data) {
    gboolean active = gtk_switch_get_active(GTK_SWITCH(obj));
    duc_info("Analytics: %s", active ? "opted in" : "opted out");
}

static void settings_pane_privacy_init(SettingsPanePrivacy *self) {
    self->generic = settings_pane_generic_new("Privacy & Security",
        "Manage privacy and security settings", "security-high-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    settings_pane_generic_add_section(self->generic, "Lock Screen");
    GtkWidget *lock_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lock_lbl = gtk_label_new("Auto-lock after (minutes):");
    gtk_box_append(GTK_BOX(lock_row), lock_lbl);
    self->auto_lock_timer = GTK_SPIN_BUTTON(gtk_spin_button_new_with_range(1, 120, 1));
    gtk_spin_button_set_value(self->auto_lock_timer, 5);
    gtk_box_append(GTK_BOX(lock_row), GTK_WIDGET(self->auto_lock_timer));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), lock_row);

    GtkWidget *lock_type_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *lock_type_lbl = gtk_label_new("Lock type:");
    gtk_box_append(GTK_BOX(lock_type_row), lock_type_lbl);
    const char *lock_opts[] = {"Password", "PIN", "Password + Fingerprint", NULL};
    GtkStringList *lock_sl = gtk_string_list_new(lock_opts);
    self->lock_type = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(lock_sl), NULL));
    gtk_box_append(GTK_BOX(lock_type_row), GTK_WIDGET(self->lock_type));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), lock_type_row);

    settings_pane_generic_add_section(self->generic, "Camera & Microphone Permissions");
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 12);
    gtk_widget_set_margin_start(grid, 0);
    gtk_widget_set_margin_top(grid, 4);

    GtkWidget *app_hdr = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(app_hdr), "<b>App</b>");
    gtk_grid_attach(GTK_GRID(grid), app_hdr, 0, 0, 1, 1);
    GtkWidget *cam_hdr = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(cam_hdr), "<b>Camera</b>");
    gtk_grid_attach(GTK_GRID(grid), cam_hdr, 1, 0, 1, 1);
    GtkWidget *mic_hdr = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(mic_hdr), "<b>Microphone</b>");
    gtk_grid_attach(GTK_GRID(grid), mic_hdr, 2, 0, 1, 1);

    for (int i = 0; i < G_N_ELEMENTS(demo_apps); i++) {
        GtkWidget *name = gtk_label_new(demo_apps[i]);
        gtk_label_set_xalign(GTK_LABEL(name), 0.0);
        gtk_grid_attach(GTK_GRID(grid), name, 0, i + 1, 1, 1);
        GtkWidget *cam = gtk_switch_new();
        gtk_grid_attach(GTK_GRID(grid), cam, 1, i + 1, 1, 1);
        GtkWidget *mic = gtk_switch_new();
        gtk_grid_attach(GTK_GRID(grid), mic, 2, i + 1, 1, 1);
    }
    self->permission_grid = GTK_GRID(grid);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), grid);

    settings_pane_generic_add_section(self->generic, "Location Services");
    GtkWidget *loc_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *loc_lbl = gtk_label_new("Location Services:");
    gtk_box_append(GTK_BOX(loc_row), loc_lbl);
    self->location_services = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->location_services, "notify::active", G_CALLBACK(on_location_toggle), self);
    gtk_box_append(GTK_BOX(loc_row), GTK_WIDGET(self->location_services));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), loc_row);

    settings_pane_generic_add_section(self->generic, "Analytics");
    GtkWidget *analytics_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *analytics_lbl = gtk_label_new("Share anonymous usage data:");
    gtk_box_append(GTK_BOX(analytics_row), analytics_lbl);
    self->analytics = GTK_SWITCH(gtk_switch_new());
    g_signal_connect(self->analytics, "notify::active", G_CALLBACK(on_analytics_toggle), self);
    gtk_box_append(GTK_BOX(analytics_row), GTK_WIDGET(self->analytics));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), analytics_row);
}

static void settings_pane_privacy_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_privacy_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_privacy_class_init(SettingsPanePrivacyClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
}

SettingsPanePrivacy *settings_pane_privacy_new(void) {
    return g_object_new(SETTINGS_PANE_PRIVACY_TYPE, NULL);
}
