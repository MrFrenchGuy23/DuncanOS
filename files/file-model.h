#ifndef DUC_FILE_MODEL_H
#define DUC_FILE_MODEL_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_FILE_MODEL (duc_file_model_get_type ())
G_DECLARE_FINAL_TYPE (FileModel, duc_file_model, DUC, FILE_MODEL, GObject)

typedef enum {
    DUC_SORT_NAME,
    DUC_SORT_SIZE,
    DUC_SORT_KIND,
    DUC_SORT_MODIFIED,
    DUC_SORT_TAGS,
} FileModelSortColumn;

typedef enum {
    DUC_SORT_ASCENDING,
    DUC_SORT_DESCENDING,
} FileModelSortOrder;

typedef struct {
    GFile *file;
    GFileInfo *info;
    char *display_name;
    char *content_type;
    guint64 size;
    GDateTime *modified;
    GDateTime *created;
    gboolean is_dir;
    gboolean is_symlink;
    GPtrArray *tags;
} FileModelItem;

FileModel *duc_file_model_new (GFile *directory);
void duc_file_model_set_directory (FileModel *self, GFile *directory);
GFile *duc_file_model_get_directory (FileModel *self);

void duc_file_model_set_sort (FileModel *self, FileModelSortColumn column, FileModelSortOrder order);
void duc_file_model_set_filter (FileModel *self, const char *filter_text);

gboolean duc_file_model_reload (FileModel *self, GCancellable *cancellable, GError **error);

FileModelItem *duc_file_model_get_item (FileModel *self, guint position);
guint duc_file_model_get_n_items (FileModel *self);

GFile *duc_file_model_get_file (FileModel *self, guint position);
GListModel *duc_file_model_get_list_model (FileModel *self);

gboolean duc_file_model_paste (FileModel *self, GFile *source, GError **error);
gboolean duc_file_model_delete (FileModel *self, guint position, GError **error);
gboolean duc_file_model_rename (FileModel *self, guint position, const char *new_name, GError **error);
gboolean duc_file_model_create_folder (FileModel *self, const char *name, GError **error);

G_END_DECLS

#endif
