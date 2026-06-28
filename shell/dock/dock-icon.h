#ifndef DOCK_ICON_H
#define DOCK_ICON_H

#include <gtk/gtk.h>

#define DOCK_TYPE_ICON (dock_icon_get_type())
G_DECLARE_FINAL_TYPE(DockIcon, dock_icon, DOCK, ICON, GtkButton)

DockIcon *dock_icon_new(const char *app_id, const char *icon_name, const char *label);
void dock_icon_set_running(DockIcon *self, gboolean running);
void dock_icon_set_badge(DockIcon *self, int count);
void dock_icon_set_app_id(DockIcon *self, const char *app_id);
const char *dock_icon_get_app_id(DockIcon *self);
void dock_icon_set_icon(DockIcon *self, const char *icon_name);
gboolean dock_icon_get_running(DockIcon *self);
gboolean dock_icon_get_pinned(DockIcon *self);
void dock_icon_set_pinned(DockIcon *self, gboolean pinned);

#endif
