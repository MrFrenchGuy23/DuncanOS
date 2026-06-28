#ifndef DUC_TERMINAL_PAGE_H
#define DUC_TERMINAL_PAGE_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_TERMINAL_PAGE (terminal_page_get_type())
G_DECLARE_FINAL_TYPE(TerminalPage, terminal_page, DUC, TERMINAL_PAGE, GtkWidget)

TerminalPage  *terminal_page_new(void);
void           terminal_page_focus(TerminalPage *self);
void           terminal_page_search(TerminalPage *self, const char *text);

G_END_DECLS

#endif
