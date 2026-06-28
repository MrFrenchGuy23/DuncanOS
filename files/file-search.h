#ifndef DUC_FILE_SEARCH_H
#define DUC_FILE_SEARCH_H

#include <gio/gio.h>
#include <gtk/gtk.h>

G_BEGIN_DECLS

#define DUC_TYPE_FILE_SEARCH (duc_file_search_get_type ())
G_DECLARE_FINAL_TYPE (FileSearch, duc_file_search, DUC, FILE_SEARCH, GObject)

typedef struct {
    GFile *file;
    char *name;
    char *path;
    char *snippet;
    double relevance;
} FileSearchResult;

FileSearch *duc_file_search_new (void);

void duc_file_search_set_scope (FileSearch *self, GFile *root);
void duc_file_search_set_query (FileSearch *self, const char *query);
const char *duc_file_search_get_query (FileSearch *self);

GPtrArray *duc_file_search_get_results (FileSearch *self);
guint duc_file_search_get_n_results (FileSearch *self);

gboolean duc_file_search_is_running (FileSearch *self);
void duc_file_search_cancel (FileSearch *self);

G_END_DECLS

#endif
