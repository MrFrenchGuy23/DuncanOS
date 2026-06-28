#include "settings-window.h"
#include "settings-categories.h"
#include "settings-search.h"
#include "settings-pane-generic.h"
#include "settings-pane-appearance.h"
#include "settings-pane-display.h"
#include "settings-pane-keyboard.h"
#include "settings-pane-network.h"
#include "settings-pane-privacy.h"
#include "settings-pane-sound.h"
#include "settings-pane-accessibility.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <duc-log.h>
#include <gtk/gtk.h>

struct _SettingsWindow {
    GtkApplicationWindow parent;
    GtkPaned *paned;
    GtkSearchEntry *search_entry;
    SettingsCategories *categories;
    GtkStack *stack;
    GtkBox *content_box;
    GtkToggleButton *menu_btn;
    gboolean geometry_saved;
};

G_DEFINE_TYPE(SettingsWindow, settings_window, GTK_TYPE_APPLICATION_WINDOW)

static void on_category_activated(SettingsCategories *cat, gpointer user_data) {
    SettingsWindow *win = SETTINGS_WINDOW(user_data);
    const SettingsCategory *sel = settings_categories_get_selected(cat);
    if (sel)
        settings_window_switch_pane(win, sel->id);
}

static void on_key_controller(GtkEventControllerKey *ctrl, guint keyval, guint keycode, GdkModifierType state, gpointer user_data) {
    SettingsWindow *win = SETTINGS_WINDOW(user_data);
    if (keyval == GDK_KEY_slash || (keyval == GDK_KEY_f && (state & GDK_MODIFIER_MASK))) {
        settings_window_focus_search(win);
    }
}

void settings_window_switch_pane(SettingsWindow *win, const char *pane_name) {
    GtkWidget *child = gtk_stack_get_child_by_name(win->stack, pane_name);
    if (!child) {
        SettingsPaneGeneric *generic = settings_pane_generic_new(pane_name, "", "preferences-system-symbolic");
        gtk_stack_add_named(win->stack, GTK_WIDGET(generic), pane_name);
        child = GTK_WIDGET(generic);
    }
    gtk_stack_set_visible_child(win->stack, child);
}

void settings_window_focus_search(SettingsWindow *win) {
    gtk_widget_grab_focus(GTK_WIDGET(win->search_entry));
}

static void setup_panes(SettingsWindow *win) {
    SettingsPaneAppearance *appearance = settings_pane_appearance_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(appearance), "appearance");

    SettingsPaneDisplay *display = settings_pane_display_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(display), "display");

    SettingsPaneKeyboard *keyboard = settings_pane_keyboard_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(keyboard), "keyboard");

    SettingsPaneNetwork *network = settings_pane_network_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(network), "network");

    SettingsPanePrivacy *privacy = settings_pane_privacy_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(privacy), "privacy");

    SettingsPaneSound *sound = settings_pane_sound_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(sound), "sound");

    SettingsPaneAccessibility *accessibility = settings_pane_accessibility_new();
    gtk_stack_add_named(win->stack, GTK_WIDGET(accessibility), "accessibility");

    SettingsPaneGeneric *about = settings_pane_generic_new("System", "DuncanOS version information", "computer-symbolic");
    gtk_stack_add_named(win->stack, GTK_WIDGET(about), "system");

    SettingsPaneGeneric *dnd = settings_pane_generic_new("Desktop & Dock", "Desktop and dock settings", "desktop-symbolic");
    gtk_stack_add_named(win->stack, GTK_WIDGET(dnd), "desktop-dock");

    SettingsPaneGeneric *wins = settings_pane_generic_new("Windows", "Window management settings", "window-symbolic");
    gtk_stack_add_named(win->stack, GTK_WIDGET(wins), "windows");

    SettingsPaneGeneric *trackpad = settings_pane_generic_new("Trackpad", "Trackpad and mouse settings", "input-mouse-symbolic");
    gtk_stack_add_named(win->stack, GTK_WIDGET(trackpad), "trackpad");

    SettingsPaneGeneric *battery = settings_pane_generic_new("Battery", "Power and battery settings", "battery-symbolic");
    gtk_stack_add_named(win->stack, GTK_WIDGET(battery), "battery");

    SettingsPaneGeneric *devices = settings_pane_generic_new("Devices", "Bluetooth, printers, and other devices", "printer-symbolic");
    gtk_stack_add_named(win->stack, GTK_WIDGET(devices), "devices");
}

static void on_close(GtkWindow *w, gpointer user_data) {
    SettingsWindow *win = SETTINGS_WINDOW(w);
    int ww, wh;
    gtk_window_get_default_size(w, &ww, &wh);
    gboolean maxed = gtk_window_is_maximized(w);
    duc_info("Settings window closed: %dx%d maximized=%d", ww, wh, maxed);
}

static void settings_window_init(SettingsWindow *self) {
    gtk_window_set_title(GTK_WINDOW(self), "DuncanOS Settings");
    gtk_window_set_default_size(GTK_WINDOW(self), 900, 640);

    self->paned = GTK_PANED(gtk_paned_new(GTK_ORIENTATION_HORIZONTAL));
    gtk_widget_set_vexpand(GTK_WIDGET(self->paned), TRUE);
    gtk_widget_set_hexpand(GTK_WIDGET(self->paned), TRUE);

    GtkBox *sidebar_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    self->categories = settings_categories_new();
    gtk_widget_set_size_request(GTK_WIDGET(self->categories), 220, -1);

    const SettingsCategory cats[] = {
        {"system", "System", "preferences-system-symbolic"},
        {"appearance", "Appearance", "preferences-desktop-theme-symbolic"},
        {"display", "Display", "video-display-symbolic"},
        {"desktop-dock", "Desktop & Dock", "desktop-symbolic"},
        {"windows", "Windows", "window-symbolic"},
        {"keyboard", "Keyboard", "input-keyboard-symbolic"},
        {"trackpad", "Trackpad", "input-mouse-symbolic"},
        {"sound", "Sound", "audio-speakers-symbolic"},
        {"network", "Network", "network-wireless-symbolic"},
        {"privacy", "Privacy", "security-high-symbolic"},
        {"accessibility", "Accessibility", "preferences-desktop-accessibility-symbolic"},
        {"battery", "Battery", "battery-symbolic"},
        {"devices", "Devices", "printer-symbolic"},
    };
    for (int i = 0; i < G_N_ELEMENTS(cats); i++)
        settings_categories_add_category(self->categories, cats[i].id, cats[i].label, cats[i].icon_name);

    SettingsSearch *search = settings_search_new(self->categories);
    self->search_entry = settings_search_get_entry(search);

    gtk_box_append(sidebar_box, GTK_WIDGET(search));
    gtk_box_append(sidebar_box, GTK_WIDGET(self->categories));
    gtk_paned_set_start_child(self->paned, GTK_WIDGET(sidebar_box));

    self->content_box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    self->stack = GTK_STACK(gtk_stack_new());
    gtk_stack_set_transition_type(self->stack, GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(self->stack, 150);
    gtk_widget_set_hexpand(GTK_WIDGET(self->stack), TRUE);
    gtk_widget_set_vexpand(GTK_WIDGET(self->stack), TRUE);
    gtk_box_append(self->content_box, GTK_WIDGET(self->stack));
    gtk_paned_set_end_child(self->paned, GTK_WIDGET(self->content_box));

    gtk_window_set_child(GTK_WINDOW(self), GTK_WIDGET(self->paned));

    setup_panes(self);

    g_signal_connect(self, "close-request", G_CALLBACK(on_close), NULL);

    GtkEventControllerKey *ctrl = GTK_EVENT_CONTROLLER_KEY(gtk_event_controller_key_new());
    g_signal_connect(ctrl, "key-pressed", G_CALLBACK(on_key_controller), self);
    gtk_widget_add_controller(GTK_WIDGET(self), GTK_EVENT_CONTROLLER(ctrl));
}

static void settings_window_class_init(SettingsWindowClass *klass) {
}

SettingsWindow *settings_window_new(GtkApplication *app) {
    return g_object_new(SETTINGS_WINDOW_TYPE, "application", app, NULL);
}
