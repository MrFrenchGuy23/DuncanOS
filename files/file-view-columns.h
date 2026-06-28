#ifndef DUC_FILE_VIEW_COLUMNS_H
#define DUC_FILE_VIEW_COLUMNS_H

#include <gtk/gtk.h>
#include "file-model.h"

G_BEGIN_DECLS

#define DUC_TYPE_FILE_VIEW_COLUMNS (duc_file_view_columns_get_type ())
G_DECLARE_FINAL_TYPE (FileViewColumns, duc_file_view_columns, DUC, FILE_VIEW_COLUMNS, GtkWidget)

FileViewColumns *duc_file_view_columns_new (GFile *root);
void duc_file_view_columns_set_root (FileViewColumns *self, GFile *root);

G_END_DECLS

#endif
