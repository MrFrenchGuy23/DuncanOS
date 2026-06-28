#ifndef DUC_DOCKLET_DOWNLOADS_H
#define DUC_DOCKLET_DOWNLOADS_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_DOCKLET_DOWNLOADS (docklet_downloads_get_type())
G_DECLARE_FINAL_TYPE(DockletDownloads, docklet_downloads, DUC, DOCKLET_DOWNLOADS, GtkWidget)

DockletDownloads *docklet_downloads_new(void);

G_END_DECLS

#endif
