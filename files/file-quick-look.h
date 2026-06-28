#ifndef DUC_FILE_QUICK_LOOK_H
#define DUC_FILE_QUICK_LOOK_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_FILE_QUICK_LOOK (duc_file_quick_look_get_type ())
G_DECLARE_FINAL_TYPE (FileQuickLook, duc_file_quick_look, DUC, FILE_QUICK_LOOK, GObject)

FileQuickLook *duc_file_quick_look_new (GtkWindow *parent);
void duc_file_quick_look_show (FileQuickLook *self, GList *files, guint index);
void duc_file_quick_look_hide (FileQuickLook *self);
gboolean duc_file_quick_look_is_visible (FileQuickLook *self);

void duc_file_quick_look_next (FileQuickLook *self);
void duc_file_quick_look_prev (FileQuickLook *self);
void duc_file_quick_look_set_index (FileQuickLook *self, guint index);
guint duc_file_quick_look_get_index (FileQuickLook *self);

G_END_DECLS

#endif
