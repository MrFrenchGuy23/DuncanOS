#ifndef DUC_FILE_SIDEBAR_H
#define DUC_FILE_SIDEBAR_H

#include <gtk/gtk.h>
#include "file-tags.h"

G_BEGIN_DECLS

#define DUC_TYPE_FILE_SIDEBAR (duc_file_sidebar_get_type ())
G_DECLARE_FINAL_TYPE (FileSidebar, duc_file_sidebar, DUC, FILE_SIDEBAR, GtkWidget)

FileSidebar *duc_file_sidebar_new (FileTags *tags);
void duc_file_sidebar_set_tags (FileSidebar *self, FileTags *tags);

void duc_file_sidebar_add_device (FileSidebar *self, const char *name, const char *path, const char *icon);
void duc_file_sidebar_remove_device (FileSidebar *self, const char *path);
void duc_file_sidebar_clear_devices (FileSidebar *self);

G_END_DECLS

#endif
