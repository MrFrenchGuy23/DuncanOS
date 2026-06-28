#ifndef DUC_DOCKLET_TRASH_H
#define DUC_DOCKLET_TRASH_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_DOCKLET_TRASH (docklet_trash_get_type())
G_DECLARE_FINAL_TYPE(DockletTrash, docklet_trash, DUC, DOCKLET_TRASH, GtkWidget)

DockletTrash *docklet_trash_new(void);
void          docklet_trash_update_count(DockletTrash *self, int count);

G_END_DECLS

#endif
