#ifndef DUC_FILE_TAGS_H
#define DUC_FILE_TAGS_H

#include <gio/gio.h>
#include <glib.h>

G_BEGIN_DECLS

#define DUC_TYPE_FILE_TAGS (duc_file_tags_get_type ())
G_DECLARE_FINAL_TYPE (FileTags, duc_file_tags, DUC, FILE_TAGS, GObject)

typedef struct {
    char *name;
    char *color;
    GDateTime *created;
} FileTagInfo;

FileTags *duc_file_tags_new (void);
gboolean duc_file_tags_load (FileTags *self, GError **error);
gboolean duc_file_tags_save (FileTags *self, GError **error);

gboolean duc_file_tags_add (FileTags *self, const char *name, const char *color, GError **error);
gboolean duc_file_tags_remove (FileTags *self, const char *name, GError **error);
gboolean duc_file_tags_rename (FileTags *self, const char *old_name, const char *new_name, GError **error);

GPtrArray *duc_file_tags_list_all (FileTags *self);
FileTagInfo *duc_file_tags_lookup (FileTags *self, const char *name);

gboolean duc_file_tags_apply_to_file (FileTags *self, GFile *file, const char *tag, gboolean set, GError **error);
GPtrArray *duc_file_tags_get_for_file (FileTags *self, GFile *file);
GPtrArray *duc_file_tags_query_files (FileTags *self, const char *tag);

G_END_DECLS

#endif
