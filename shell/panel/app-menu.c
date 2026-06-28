#include "app-menu.h"
#include "duncanos.h"
#include "duc-log.h"
#include <gio/gio.h>

struct _AppMenu {
    GtkBox parent_instance;

    GtkWidget *logo_btn;
    GtkWidget *app_name_label;
    GtkWidget *menu_bar;
    GMenu *static_menu;
    GDBusMenuModel *dbus_menu_model;
    guint dbus_watch_id;
    char *current_app_id;
    char *current_bus_name;
};

G_DEFINE_TYPE(AppMenu, app_menu, GTK_TYPE_BOX)

static void on_logo_clicked(GtkButton *btn, gpointer data) {
    GtkWidget *popover = gtk_popover_new();
    GtkWidget *label = gtk_label_new("DuncanOS 1.0\nAbout This Mac\nSystem Settings...");
    gtk_widget_set_margin_top(label, 8);
    gtk_widget_set_margin_bottom(label, 8);
    gtk_widget_set_margin_start(label, 12);
    gtk_widget_set_margin_end(label, 12);
    gtk_popover_set_child(GTK_POPOVER(popover), label);
    gtk_popover_present(GTK_POPOVER(popover));
}

static GMenu *create_static_menu(void) {
    GMenu *menubar = g_menu_new();

    GMenu *file = g_menu_new();
    g_menu_append(file, "New Window", "win.new-window");
    g_menu_append(file, "Open...", "win.open");
    g_menu_append(file, "Save", "win.save");
    g_menu_append(file, "Save As...", "win.save-as");
    g_menu_append(file, "Print...", "win.print");
    g_menu_append_submenu(menubar, "File", G_MENU_MODEL(file));

    GMenu *edit = g_menu_new();
    g_menu_append(edit, "Undo", "win.undo");
    g_menu_append(edit, "Redo", "win.redo");
    g_menu_append(edit, "Cut", "win.cut");
    g_menu_append(edit, "Copy", "win.copy");
    g_menu_append(edit, "Paste", "win.paste");
    g_menu_append(edit, "Select All", "win.select-all");
    g_menu_append_submenu(menubar, "Edit", G_MENU_MODEL(edit));

    GMenu *view = g_menu_new();
    g_menu_append(view, "Zoom In", "win.zoom-in");
    g_menu_append(view, "Zoom Out", "win.zoom-out");
    g_menu_append(view, "Full Screen", "win.fullscreen");
    g_menu_append_submenu(menubar, "View", G_MENU_MODEL(view));

    GMenu *go = g_menu_new();
    g_menu_append(go, "Back", "win.go-back");
    g_menu_append(go, "Forward", "win.go-forward");
    g_menu_append_submenu(menubar, "Go", G_MENU_MODEL(go));

    GMenu *window_menu = g_menu_new();
    g_menu_append(window_menu, "Minimize", "win.minimize");
    g_menu_append(window_menu, "Close", "win.close");
    g_menu_append_submenu(menubar, "Window", G_MENU_MODEL(window_menu));

    GMenu *help = g_menu_new();
    g_menu_append(help, "Help", "app.help");
    g_menu_append(help, "About", "app.about");
    g_menu_append_submenu(menubar, "Help", G_MENU_MODEL(help));

    return menubar;
}

static void rebuild_menu_bar(AppMenu *self) {
    if (self->menu_bar)
        gtk_box_remove(GTK_BOX(self), self->menu_bar);

    GMenuModel *model = G_MENU_MODEL(self->static_menu);
    if (self->dbus_menu_model)
        model = G_MENU_MODEL(self->dbus_menu_model);

    self->menu_bar = gtk_popover_menu_bar_new_from_model(model);
    gtk_widget_add_css_class(self->menu_bar, "menu-bar");
    gtk_box_append(GTK_BOX(self), self->menu_bar);
}

static void app_menu_init(AppMenu *self) {
    gtk_orientable_set_orientation(GTK_ORIENTABLE(self), GTK_ORIENTATION_HORIZONTAL);
    gtk_widget_add_css_class(GTK_WIDGET(self), "app-menu");

    self->logo_btn = gtk_button_new_from_icon_name("computer-symbolic");
    gtk_widget_set_tooltip_text(self->logo_btn, "DuncanOS");
    gtk_widget_set_valign(self->logo_btn, GTK_ALIGN_CENTER);
    gtk_widget_add_css_class(self->logo_btn, "status-button");
    g_signal_connect(self->logo_btn, "clicked", G_CALLBACK(on_logo_clicked), self);
    gtk_box_append(GTK_BOX(self), self->logo_btn);

    self->app_name_label = gtk_label_new("");
    gtk_widget_add_css_class(self->app_name_label, "app-name");
    gtk_box_append(GTK_BOX(self), self->app_name_label);

    self->static_menu = create_static_menu();
    self->dbus_menu_model = NULL;
    self->menu_bar = NULL;
    rebuild_menu_bar(self);
}

static void app_menu_finalize(GObject *object) {
    AppMenu *self = APP_MENU(object);
    if (self->dbus_watch_id)
        g_bus_unwatch_name(self->dbus_watch_id);
    if (self->dbus_menu_model)
        g_object_unref(self->dbus_menu_model);
    if (self->static_menu)
        g_object_unref(self->static_menu);
    g_free(self->current_app_id);
    g_free(self->current_bus_name);
    G_OBJECT_CLASS(app_menu_parent_class)->finalize(object);
}

static void app_menu_class_init(AppMenuClass *klass) {
    G_OBJECT_CLASS(klass)->finalize = app_menu_finalize;
}

AppMenu *app_menu_new(void) {
    return g_object_new(APP_TYPE_MENU, NULL);
}

void app_menu_set_active_app(AppMenu *self, const char *app_name, const char *app_id) {
    g_return_if_fail(APP_IS_MENU(self));
    if (app_name && *app_name)
        gtk_label_set_text(GTK_LABEL(self->app_name_label), app_name);
    else
        gtk_label_set_text(GTK_LABEL(self->app_name_label), "");

    g_free(self->current_app_id);
    self->current_app_id = g_strdup(app_id);
}

void app_menu_set_dbus_menu(AppMenu *self, const char *bus_name, const char *menu_object_path) {
    g_return_if_fail(APP_IS_MENU(self));
    if (self->dbus_menu_model) {
        g_object_unref(self->dbus_menu_model);
        self->dbus_menu_model = NULL;
    }
    if (!bus_name || !menu_object_path)
        return;
    GError *error = NULL;
    GDBusConnection *conn = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
    if (!conn) {
        duc_warn("Failed to get session bus: %s", error->message);
        g_error_free(error);
        return;
    }
    self->dbus_menu_model = g_dbus_menu_model_get(conn, bus_name, menu_object_path);
    g_object_unref(conn);
    rebuild_menu_bar(self);
}
