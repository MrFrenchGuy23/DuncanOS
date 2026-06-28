#include "file-search.h"
#include <duncanos.h>
#include <duc-log.h>

struct _FileSearch {
    GObject parent_instance;
    char *query;
    GFile *root;
    GPtrArray *results;
    guint timeout_id;
    GCancellable *cancellable;
    gboolean running;
};

G_DEFINE_TYPE (FileSearch, duc_file_search, G_TYPE_OBJECT)

static void
file_search_result_free (FileSearchResult *res)
{
    if (!res) return;
    g_clear_object (&res->file);
    g_free (res->name);
    g_free (res->path);
    g_free (res->snippet);
    g_free (res);
}

static gboolean
file_search_timeout (gpointer user_data)
{
    FileSearch *self = DUC_FILE_SEARCH (user_data);
    if (!self->query || strlen (self->query) < 2)
    {
        self->running = FALSE;
        return G_SOURCE_REMOVE;
    }

    g_ptr_array_set_size (self->results, 0);
    self->running = TRUE;

    GFile *search_root = self->root ? self->root :
        g_file_new_for_path (g_get_home_dir ());

    char *pattern = g_strdup_printf ("*%s*", self->query);
    GFileEnumerator *enumerator = g_file_enumerate_children (search_root,
        G_FILE_ATTRIBUTE_STANDARD_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME,
        G_FILE_QUERY_INFO_NONE,
        self->cancellable, NULL);

    if (enumerator)
    {
        GFileInfo *info;
        while ((info = g_file_enumerator_next_file (enumerator,
                    self->cancellable, NULL)) != NULL)
        {
            const char *display = g_file_info_get_display_name (info);
            if (display && g_strrstr (g_utf8_strdown (display, -1),
                                      g_utf8_strdown (self->query, -1)))
            {
                FileSearchResult *res = g_new0 (FileSearchResult, 1);
                res->name = g_strdup (display);
                res->file = g_file_get_child (search_root,
                              g_file_info_get_name (info));
                res->path = g_file_get_path (res->file);
                g_ptr_array_add (self->results, res);
            }
            g_object_unref (info);

            if (self->results->len >= 100)
                break;
        }
        g_object_unref (enumerator);
    }

    if (self->root) g_object_unref (search_root);
    g_free (pattern);

    self->running = FALSE;
    self->timeout_id = 0;
    return G_SOURCE_REMOVE;
}

static void
duc_file_search_init (FileSearch *self)
{
    self->results = g_ptr_array_new_with_free_func (
        (GDestroyNotify) file_search_result_free);
    self->cancellable = g_cancellable_new ();
    self->query = NULL;
    self->root = NULL;
    self->running = FALSE;
    self->timeout_id = 0;
}

static void
duc_file_search_finalize (GObject *obj)
{
    FileSearch *self = DUC_FILE_SEARCH (obj);
    if (self->timeout_id)
        g_source_remove (self->timeout_id);
    g_clear_object (&self->cancellable);
    g_clear_object (&self->root);
    g_free (self->query);
    g_ptr_array_unref (self->results);
    G_OBJECT_CLASS (duc_file_search_parent_class)->finalize (obj);
}

static void
duc_file_search_class_init (FileSearchClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_search_finalize;
}

FileSearch *
duc_file_search_new (void)
{
    return g_object_new (DUC_TYPE_FILE_SEARCH, NULL);
}

void
duc_file_search_set_scope (FileSearch *self, GFile *root)
{
    g_clear_object (&self->root);
    self->root = root ? g_object_ref (root) : NULL;
}

void
duc_file_search_set_query (FileSearch *self, const char *query)
{
    g_free (self->query);
    self->query = g_strdup (query);

    if (self->timeout_id)
    {
        g_source_remove (self->timeout_id);
        self->timeout_id = 0;
    }

    if (query && strlen (query) > 0)
        self->timeout_id = g_timeout_add (100, file_search_timeout, self);
    else
    {
        g_ptr_array_set_size (self->results, 0);
        self->running = FALSE;
    }
}

const char *
duc_file_search_get_query (FileSearch *self)
{
    return self->query;
}

GPtrArray *
duc_file_search_get_results (FileSearch *self)
{
    return self->results;
}

guint
duc_file_search_get_n_results (FileSearch *self)
{
    return self->results->len;
}

gboolean
duc_file_search_is_running (FileSearch *self)
{
    return self->running || self->timeout_id != 0;
}

void
duc_file_search_cancel (FileSearch *self)
{
    g_cancellable_cancel (self->cancellable);
    g_clear_object (&self->cancellable);
    self->cancellable = g_cancellable_new ();
    if (self->timeout_id)
    {
        g_source_remove (self->timeout_id);
        self->timeout_id = 0;
    }
    self->running = FALSE;
}
