#include "settings-pane-keyboard.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <gtk/gtk.h>
#include <duc-log.h>

struct _SettingsPaneKeyboard {
    GtkWidget parent;
    SettingsPaneGeneric *generic;
    GtkScale *repeat_delay;
    GtkScale *repeat_rate;
    GtkDropDown *capslock_action;
    GtkColumnView *shortcuts_view;
    GtkListStore *shortcuts_model;
    GtkSearchEntry *shortcuts_search;
    GtkListBox *input_sources;
};

G_DEFINE_TYPE(SettingsPaneKeyboard, settings_pane_keyboard, GTK_TYPE_WIDGET)

enum { COL_SHORTCUT_NAME, COL_SHORTCUT_KEYS, COL_SHORTCUT_CATEGORY, NUM_SHORTCUT_COLS };

static void on_add_input_source_response(GtkDialog *d, int resp, gpointer user_data) {
    if (resp == GTK_RESPONSE_ACCEPT) {
        duc_info("Input source added");
    }
    gtk_window_destroy(GTK_WINDOW(d));
}

static void on_add_input_source(GtkButton *btn, gpointer user_data) {
    SettingsPaneKeyboard *self = SETTINGS_PANE_KEYBOARD(user_data);
    GtkWidget *dlg = gtk_dialog_new_with_buttons("Add Input Source",
        GTK_WINDOW(gtk_widget_get_ancestor(GTK_WIDGET(self), GTK_TYPE_WINDOW)),
        GTK_DIALOG_MODAL, "_Add", GTK_RESPONSE_ACCEPT, "_Cancel", GTK_RESPONSE_REJECT, NULL);
    GtkWidget *content = gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    const char *layouts[] = {"English (US)", "English (UK)", "French", "German", "Spanish",
                             "Arabic", "Chinese (Pinyin)", "Russian", "Japanese", "Korean", NULL};
    GtkStringList *sl = gtk_string_list_new(layouts);
    GtkWidget *dd = gtk_drop_down_new(G_LIST_MODEL(sl), NULL);
    gtk_box_append(GTK_BOX(content), dd);
    gtk_widget_set_margin_start(dd, 12);
    gtk_widget_set_margin_end(dd, 12);
    gtk_widget_set_margin_top(dd, 12);
    gtk_widget_set_margin_bottom(dd, 12);
    gtk_widget_set_visible(dd, TRUE);
    g_signal_connect(dlg, "response", G_CALLBACK(on_add_input_source_response), self);
    gtk_window_present(GTK_WINDOW(dlg));
}

static void settings_pane_keyboard_init(SettingsPaneKeyboard *self) {
    self->generic = settings_pane_generic_new("Keyboard", "Configure keyboard behavior and shortcuts", "input-keyboard-symbolic");
    gtk_widget_set_parent(GTK_WIDGET(self->generic), GTK_WIDGET(self));

    settings_pane_generic_add_section(self->generic, "Key Repeat");
    GtkWidget *del_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *del_lbl = gtk_label_new("Repeat Delay:");
    gtk_box_append(GTK_BOX(del_row), del_lbl);
    self->repeat_delay = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 100, 1000, 50));
    gtk_widget_set_size_request(GTK_WIDGET(self->repeat_delay), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->repeat_delay), 400);
    gtk_box_append(GTK_BOX(del_row), GTK_WIDGET(self->repeat_delay));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), del_row);

    GtkWidget *rate_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *rate_lbl = gtk_label_new("Repeat Rate:");
    gtk_box_append(GTK_BOX(rate_row), rate_lbl);
    self->repeat_rate = GTK_SCALE(gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 1, 50, 1));
    gtk_widget_set_size_request(GTK_WIDGET(self->repeat_rate), 200, -1);
    gtk_range_set_value(GTK_RANGE(self->repeat_rate), 25);
    gtk_box_append(GTK_BOX(rate_row), GTK_WIDGET(self->repeat_rate));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), rate_row);

    settings_pane_generic_add_section(self->generic, "Modifier Keys");
    GtkWidget *caps_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *caps_lbl = gtk_label_new("Caps Lock action:");
    gtk_box_append(GTK_BOX(caps_row), caps_lbl);
    const char *caps_opts[] = {"Caps Lock", "Ctrl", "Option", "Cmd", "Disabled", NULL};
    GtkStringList *caps_sl = gtk_string_list_new(caps_opts);
    self->capslock_action = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(caps_sl), NULL));
    gtk_box_append(GTK_BOX(caps_row), GTK_WIDGET(self->capslock_action));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), caps_row);

    settings_pane_generic_add_section(self->generic, "Keyboard Shortcuts");
    GtkWidget *search_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    self->shortcuts_search = GTK_SEARCH_ENTRY(gtk_search_entry_new());
    gtk_widget_set_hexpand(GTK_WIDGET(self->shortcuts_search), TRUE);
    gtk_entry_set_placeholder_text(GTK_ENTRY(self->shortcuts_search), "Search shortcuts...");
    gtk_box_append(GTK_BOX(search_row), GTK_WIDGET(self->shortcuts_search));
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), search_row);

    GtkListStore *store = gtk_list_store_new(NUM_SHORTCUT_COLS, G_TYPE_STRING, G_TYPE_STRING, G_TYPE_STRING);
    self->shortcuts_model = store;

    const char *shortcuts_data[][3] = {
        {"Copy", "Ctrl+C", "Editing"},
        {"Paste", "Ctrl+V", "Editing"},
        {"Cut", "Ctrl+X", "Editing"},
        {"Save", "Ctrl+S", "File"},
        {"Open", "Ctrl+O", "File"},
        {"Find", "Ctrl+F", "Navigation"},
        {"Search Settings", "/", "Navigation"},
        {"Switch Window", "Ctrl+Tab", "Navigation"},
        {"Close Window", "Ctrl+W", "Window"},
        {"Quit App", "Ctrl+Q", "Window"},
        {"Screenshot", "Ctrl+Shift+3", "System"},
        {"Lock Screen", "Ctrl+Alt+L", "System"},
        {"Terminal", "Ctrl+Alt+T", "System"},
    };
    for (int i = 0; i < G_N_ELEMENTS(shortcuts_data); i++) {
        GtkTreeIter iter;
        gtk_list_store_append(store, &iter);
        gtk_list_store_set(store, &iter,
            COL_SHORTCUT_NAME, shortcuts_data[i][0],
            COL_SHORTCUT_KEYS, shortcuts_data[i][1],
            COL_SHORTCUT_CATEGORY, shortcuts_data[i][2], -1);
    }

    GtkWidget *col_view = gtk_column_view_new(NULL);
    self->shortcuts_view = GTK_COLUMN_VIEW(col_view);

    GtkColumnViewColumn *name_col = gtk_column_view_column_new("Action", gtk_builder_list_item_factory_new_from_resource(NULL, NULL));
    GtkColumnViewColumn *keys_col = gtk_column_view_column_new("Shortcut", gtk_builder_list_item_factory_new_from_resource(NULL, NULL));
    gtk_column_view_append_column(GTK_COLUMN_VIEW(col_view), name_col);
    gtk_column_view_append_column(GTK_COLUMN_VIEW(col_view), keys_col);

    GtkWidget *sw = gtk_scrolled_window_new();
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(sw), col_view);
    gtk_widget_set_size_request(sw, -1, 200);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), sw);

    settings_pane_generic_add_section(self->generic, "Input Sources");
    GtkWidget *src_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    self->input_sources = GTK_LIST_BOX(gtk_list_box_new());
    gtk_widget_set_size_request(GTK_WIDGET(self->input_sources), -1, 80);

    const char *default_sources[] = {"English (US)", "Emoji & Symbols"};
    for (int i = 0; i < G_N_ELEMENTS(default_sources); i++) {
        GtkWidget *lbl = gtk_label_new(default_sources[i]);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0);
        gtk_list_box_append(self->input_sources, lbl);
    }

    gtk_box_append(GTK_BOX(src_row), GTK_WIDGET(self->input_sources));
    GtkWidget *add_src = gtk_button_new_with_label("+");
    g_signal_connect(add_src, "clicked", G_CALLBACK(on_add_input_source), self);
    gtk_box_append(GTK_BOX(src_row), add_src);
    gtk_box_append(settings_pane_generic_get_content_box(self->generic), src_row);
}

static void settings_pane_keyboard_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_pane_keyboard_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_pane_keyboard_class_init(SettingsPaneKeyboardClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
}

SettingsPaneKeyboard *settings_pane_keyboard_new(void) {
    return g_object_new(SETTINGS_PANE_KEYBOARD_TYPE, NULL);
}
