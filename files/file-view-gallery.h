#ifndef DUC_FILE_VIEW_GALLERY_H
#define DUC_FILE_VIEW_GALLERY_H

#include <gtk/gtk.h>
#include "file-model.h"

G_BEGIN_DECLS

#define DUC_TYPE_FILE_VIEW_GALLERY (duc_file_view_gallery_get_type ())
G_DECLARE_FINAL_TYPE (FileViewGallery, duc_file_view_gallery, DUC, FILE_VIEW_GALLERY, GtkWidget)

FileViewGallery *duc_file_view_gallery_new (FileModel *model);
void duc_file_view_gallery_set_model (FileViewGallery *self, FileModel *model);
FileModel *duc_file_view_gallery_get_model (FileViewGallery *self);

G_END_DECLS

#endif
