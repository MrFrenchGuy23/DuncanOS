#ifndef DUC_TERMINAL_WINDOW_H
#define DUC_TERMINAL_WINDOW_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_TERMINAL_WINDOW (terminal_window_get_type())
G_DECLARE_FINAL_TYPE(TerminalWindow, terminal_window, DUC, TERMINAL_WINDOW, GtkApplicationWindow)

TerminalWindow *terminal_window_new(GtkApplication *app);

G_END_DECLS

#endif
