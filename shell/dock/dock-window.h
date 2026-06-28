#ifndef DUC_DOCK_WINDOW_H
#define DUC_DOCK_WINDOW_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_DOCK_WINDOW (dock_window_get_type())
G_DECLARE_FINAL_TYPE(DockWindow, dock_window, DUC, DOCK_WINDOW, GtkWindow)

DockWindow *dock_window_new(GtkApplication *app);
void        dock_window_set_position(DockWindow *self, int position);
void        dock_window_set_auto_hide(DockWindow *self, gboolean enabled);
void        dock_window_update_apps(DockWindow *self);

G_END_DECLS

#endif
