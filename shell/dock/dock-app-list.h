#ifndef DUC_DOCK_APP_LIST_H
#define DUC_DOCK_APP_LIST_H

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_DOCK_APP_LIST (dock_app_list_get_type())
G_DECLARE_FINAL_TYPE(DockAppList, dock_app_list, DUC, DOCK_APP_LIST, GObject)

DockAppList *dock_app_list_new(void);
void dock_app_list_connect_box(DockAppList *self, GtkFlowBox *box);
void dock_app_list_refresh(DockAppList *self);
void dock_app_list_pin(DockAppList *self, const char *app_id);
void dock_app_list_unpin(DockAppList *self, const char *app_id);
gboolean dock_app_list_is_pinned(DockAppList *self, const char *app_id);
void dock_app_list_save(DockAppList *self);

G_END_DECLS

#endif
