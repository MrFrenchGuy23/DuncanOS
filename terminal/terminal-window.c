#include "terminal-window.h"
#include "terminal-page.h"

struct _TerminalWindow {
    GtkApplicationWindow parent;
    GtkNotebook *notebook;
    GtkSearchEntry *search;
};

G_DEFINE_TYPE(TerminalWindow, terminal_window, GTK_TYPE_APPLICATION_WINDOW)

static void
on_new_tab(GtkWidget *btn, TerminalWindow *self) {
    TerminalPage *page = terminal_page_new();
    gtk_notebook_append_page(
        self->notebook, GTK_WIDGET(page),
        gtk_label_new("Terminal"));
    gtk_notebook_set_current_page(
        self->notebook, -1);
    terminal_page_focus(page);
}

static void
on_close_tab(GtkWidget *btn, TerminalWindow *self) {
    int page = gtk_notebook_get_current_page(self->notebook);
    if (page >= 0) {
        GtkWidget *child = gtk_notebook_get_nth_page(self->notebook, page);
        gtk_notebook_remove_page(self->notebook, page);
    }
}

static void
on_search_activate(GtkSearchEntry *entry, TerminalWindow *self) {
    const char *text = gtk_editable_get_text(GTK_EDITABLE(entry));
    TerminalPage *page = DUC_TERMINAL_PAGE(
        gtk_notebook_get_nth_page(self->notebook,
            gtk_notebook_get_current_page(self->notebook)));
    if (page) {
        terminal_page_search(page, text);
    }
}

static void
terminal_window_init(TerminalWindow *self) {
    gtk_window_set_title(GTK_WINDOW(self), "Duncan Terminal");
    gtk_window_set_default_size(GTK_WINDOW(self), 800, 600);
    gtk_window_set_hide_on_close(GTK_WINDOW(self), FALSE);

    GtkBox *vbox = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 0));
    gtk_widget_set_name(GTK_WIDGET(vbox), "terminal-root");
    gtk_window_set_child(GTK_WINDOW(self), GTK_WIDGET(vbox));

    GtkBox *toolbar = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4));
    gtk_widget_set_margin_start(GTK_WIDGET(toolbar), 8);
    gtk_widget_set_margin_end(GTK_WIDGET(toolbar), 8);
    gtk_widget_set_margin_top(GTK_WIDGET(toolbar), 4);
    gtk_widget_set_margin_bottom(GTK_WIDGET(toolbar), 4);

    GtkButton *new_btn = GTK_BUTTON(gtk_button_new());
    gtk_button_set_icon_name(GTK_BUTTON(new_btn), "tab-new-symbolic");
    g_signal_connect(new_btn, "clicked", G_CALLBACK(on_new_tab), self);

    GtkButton *close_btn = GTK_BUTTON(gtk_button_new());
    gtk_button_set_icon_name(GTK_BUTTON(close_btn), "tab-close-symbolic");
    g_signal_connect(close_btn, "clicked", G_CALLBACK(on_close_tab), self);

    self->search = GTK_SEARCH_ENTRY(gtk_search_entry_new());
    gtk_entry_set_placeholder_text(GTK_ENTRY(self->search), "Find...");
    g_signal_connect(self->search, "activate", G_CALLBACK(on_search_activate), self);

    gtk_box_append(toolbar, GTK_WIDGET(new_btn));
    gtk_box_append(toolbar, GTK_WIDGET(close_btn));
    gtk_box_append(toolbar, gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_append(toolbar, GTK_WIDGET(self->search));

    self->notebook = GTK_NOTEBOOK(gtk_notebook_new());
    gtk_notebook_set_scrollable(self->notebook, TRUE);
    gtk_notebook_set_show_border(self->notebook, FALSE);

    gtk_box_append(vbox, GTK_WIDGET(toolbar));
    gtk_box_append(vbox, GTK_WIDGET(self->notebook));

    TerminalPage *first = terminal_page_new();
    gtk_notebook_append_page(self->notebook, GTK_WIDGET(first),
        gtk_label_new("Terminal"));
}

static void
terminal_window_finalize(GObject *obj) {
    G_OBJECT_CLASS(terminal_window_parent_class)->finalize(obj);
}

static void
terminal_window_class_init(TerminalWindowClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = terminal_window_finalize;
}

TerminalWindow *
terminal_window_new(GtkApplication *app) {
    return g_object_new(DUC_TYPE_TERMINAL_WINDOW,
        "application", app, NULL);
}
