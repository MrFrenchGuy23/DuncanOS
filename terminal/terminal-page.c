#include "terminal-page.h"

#ifdef HAVE_VTE
#include <vte/vte.h>
#endif

struct _TerminalPage {
    GtkWidget parent;
#ifdef HAVE_VTE
    VteTerminal *vte;
#else
    GtkTextView *fallback;
#endif
};

G_DEFINE_TYPE(TerminalPage, terminal_page, GTK_TYPE_WIDGET)

static void
terminal_page_init(TerminalPage *self) {
#ifdef HAVE_VTE
    const char *shell = g_getenv("SHELL");
    if (!shell) shell = "/bin/bash";

    self->vte = GTK_VTERM(vte_terminal_new());
    vte_terminal_set_size(self->vte, 80, 24);
    vte_terminal_set_cursor_blink_mode(self->vte, VTE_CURSOR_BLINK_SYSTEM);
    vte_terminal_set_cursor_shape(self->vte, VTE_CURSOR_SHAPE_BLOCK);

    const char *cmd[] = { shell, NULL };
    vte_terminal_spawn_async(self->vte,
        VTE_PTY_DEFAULT,
        NULL,
        (char **)cmd,
        NULL,
        G_SPAWN_SEARCH_PATH,
        NULL, NULL,
        NULL, -1,
        NULL,
        NULL, NULL);

    gtk_widget_set_vexpand(GTK_WIDGET(self->vte), TRUE);
    gtk_widget_set_hexpand(GTK_WIDGET(self->vte), TRUE);
#else
    self->fallback = GTK_TEXT_VIEW(gtk_text_view_new());
    gtk_text_view_set_editable(self->fallback, FALSE);
    gtk_text_view_set_monospace(self->fallback, TRUE);

    GtkTextBuffer *buf = gtk_text_view_get_buffer(self->fallback);
    gtk_text_buffer_set_text(buf,
        "Duncan Terminal\n"
        "VTE not found - install vte-2.91-gtk4 for full terminal support.\n"
        "This is a read-only fallback viewer.\n",
        -1);

    gtk_widget_set_vexpand(GTK_WIDGET(self->fallback), TRUE);
    gtk_widget_set_hexpand(GTK_WIDGET(self->fallback), TRUE);
#endif
}

static void
terminal_page_finalize(GObject *obj) {
    G_OBJECT_CLASS(terminal_page_parent_class)->finalize(obj);
}

static void
terminal_page_class_init(TerminalPageClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    obj_class->finalize = terminal_page_finalize;
}

TerminalPage *
terminal_page_new(void) {
    TerminalPage *self = g_object_new(DUC_TYPE_TERMINAL_PAGE, NULL);
#ifdef HAVE_VTE
    gtk_widget_set_parent(GTK_WIDGET(self->vte), GTK_WIDGET(self));
#endif
    return self;
}

void
terminal_page_focus(TerminalPage *self) {
#ifdef HAVE_VTE
    gtk_widget_grab_focus(GTK_WIDGET(self->vte));
#endif
}

void
terminal_page_search(TerminalPage *self, const char *text) {
#ifdef HAVE_VTE
    if (text && *text) {
        vte_terminal_search_set_gregex(self->vte,
            g_regex_new(text, G_REGEX_CASELESS, 0, NULL), 0);
    } else {
        vte_terminal_search_set_gregex(self->vte, NULL, 0);
    }
#endif
}
