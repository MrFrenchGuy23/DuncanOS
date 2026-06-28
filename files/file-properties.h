#ifndef DUC_FILE_PROPERTIES_H
#define DUC_FILE_PROPERTIES_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_FILE_PROPERTIES (duc_file_properties_get_type ())
G_DECLARE_FINAL_TYPE (FileProperties, duc_file_properties, DUC, FILE_PROPERTIES, GObject)

FileProperties *duc_file_properties_new (GtkWindow *parent, GFile *file);
void duc_file_properties_show (FileProperties *self);

G_END_DECLS

#endif
