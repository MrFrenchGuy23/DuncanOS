#include "file-model.h"
#include <duncanos.h>
#include <duc-log.h>

typedef struct _FileModel {
    GObject parent_instance;
    GFile *directory;
    GPtrArray *items;
    GFileMonitor *monitor;
    GCancellable *cancellable;

    FileModelSortColumn sort_column;
    FileModelSortOrder sort_order;
    char *filter_text;

} FileModel;

static void duc_file_model_list_model_init (GListModelInterface *iface);

G_DEFINE_TYPE_WITH_CODE (FileModel, duc_file_model, G_TYPE_OBJECT,
                         G_IMPLEMENT_INTERFACE (G_TYPE_LIST_MODEL, duc_file_model_list_model_init))

enum {
    PROP_0,
    PROP_DIRECTORY,
    N_PROPS
};

static GParamSpec *obj_props[N_PROPS];

static void
file_model_item_free (FileModelItem *item)
{
    if (!item) return;
    g_clear_object (&item->file);
    g_clear_object (&item->info);
    g_free (item->display_name);
    g_free (item->content_type);
    g_clear_pointer (&item->modified, g_date_time_unref);
    g_clear_pointer (&item->created, g_date_time_unref);
    if (item->tags) g_ptr_array_unref (item->tags);
    g_free (item);
}

static FileModelItem *
file_model_item_new_from_info (GFile *file, GFileInfo *info)
{
    FileModelItem *item = g_new0 (FileModelItem, 1);
    item->file = g_object_ref (file);
    item->info = g_object_ref (info);
    item->display_name = g_strdup (g_file_info_get_display_name (info));
    item->content_type = g_strdup (g_file_info_get_content_type (info));
    item->size = g_file_info_get_size (info);
    item->is_dir = g_file_info_get_file_type (info) == G_FILE_TYPE_DIRECTORY;
    item->is_symlink = g_file_info_get_is_symlink (info);

    GDateTime *m = g_file_info_get_modification_date_time (info);
    if (m) item->modified = g_date_time_ref (m);

    GDateTime *c = g_file_info_get_creation_date_time (info);
    if (c) item->created = g_date_time_ref (c);

    return item;
}

static int
file_model_compare (FileModelItem *a, FileModelItem *b, FileModelSortColumn col, FileModelSortOrder order)
{
    int dir_cmp = 0;
    if (a->is_dir != b->is_dir)
        dir_cmp = a->is_dir ? -1 : 1;

    int cmp = 0;
    switch (col)
    {
    case DUC_SORT_NAME:
        cmp = g_utf8_collate (a->display_name ? a->display_name : "",
                              b->display_name ? b->display_name : "");
        break;
    case DUC_SORT_SIZE:
        if (a->size < b->size) cmp = -1;
        else if (a->size > b->size) cmp = 1;
        break;
    case DUC_SORT_KIND:
        cmp = g_utf8_collate (a->content_type ? a->content_type : "",
                              b->content_type ? b->content_type : "");
        break;
    case DUC_SORT_MODIFIED:
        if (a->modified && b->modified)
            cmp = g_date_time_compare (a->modified, b->modified);
        else if (a->modified) cmp = -1;
        else if (b->modified) cmp = 1;
        break;
    case DUC_SORT_TAGS:
    {
        const char *ta = (a->tags && a->tags->len > 0) ? g_ptr_array_index (a->tags, 0) : "";
        const char *tb = (b->tags && b->tags->len > 0) ? g_ptr_array_index (b->tags, 0) : "";
        cmp = g_utf8_collate (ta, tb);
        break;
    }
    default:
        break;
    }

    if (order == DUC_SORT_DESCENDING)
        cmp = -cmp;

    return dir_cmp != 0 ? dir_cmp : cmp;
}

static void
file_model_sort (FileModel *self)
{
    FileModel *real = (FileModel *) self;
    g_ptr_array_sort_with_data (real->items,
                                (GCompareDataFunc) file_model_compare,
                                &real->sort_column);
}

static void
file_model_on_changed (GFileMonitor *monitor, GFile *child, GFile *other,
                       GFileMonitorEvent event, gpointer user_data)
{
    FileModel *self = DUC_FILE_MODEL (user_data);
    duc_info ("File change detected: %d", event);
    duc_file_model_reload (self, NULL, NULL);
}

static void
duc_file_model_get_property (GObject *obj, guint prop_id, GValue *value, GParamSpec *pspec)
{
    FileModel *self = DUC_FILE_MODEL (obj);
    switch (prop_id)
    {
    case PROP_DIRECTORY:
        g_value_set_object (value, duc_file_model_get_directory (self));
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (obj, prop_id, pspec);
    }
}

static void
duc_file_model_set_property (GObject *obj, guint prop_id, const GValue *value, GParamSpec *pspec)
{
    FileModel *self = DUC_FILE_MODEL (obj);
    switch (prop_id)
    {
    case PROP_DIRECTORY:
        duc_file_model_set_directory (self, g_value_get_object (value));
        break;
    default:
        G_OBJECT_WARN_INVALID_PROPERTY_ID (obj, prop_id, pspec);
    }
}

static void
duc_file_model_dispose (GObject *obj)
{
    FileModel *self = DUC_FILE_MODEL (obj);
    g_clear_object (&self->monitor);
    g_clear_object (&self->cancellable);
    G_OBJECT_CLASS (duc_file_model_parent_class)->dispose (obj);
}

static void
duc_file_model_finalize (GObject *obj)
{
    FileModel *self = DUC_FILE_MODEL (obj);
    g_clear_object (&self->directory);
    if (self->items)
    {
        g_ptr_array_set_free_func (self->items, (GDestroyNotify) file_model_item_free);
        g_ptr_array_unref (self->items);
    }
    g_free (self->filter_text);
    G_OBJECT_CLASS (duc_file_model_parent_class)->finalize (obj);
}

static GType
duc_file_list_model_get_item_type (GListModel *list)
{
    (void)list;
    return G_TYPE_FILE;
}

static guint
duc_file_list_model_get_n_items (GListModel *list)
{
    FileModel *self = DUC_FILE_MODEL (list);
    return self->items ? self->items->len : 0;
}

static gpointer
duc_file_list_model_get_item (GListModel *list, guint position)
{
    FileModel *self = DUC_FILE_MODEL (list);
    if (position >= self->items->len)
        return NULL;
    FileModelItem *item = g_ptr_array_index (self->items, position);
    return g_object_ref (item->file);
}

static void
duc_file_model_list_model_init (GListModelInterface *iface)
{
    iface->get_item_type = duc_file_list_model_get_item_type;
    iface->get_n_items = duc_file_list_model_get_n_items;
    iface->get_item = duc_file_list_model_get_item;
}

static void
duc_file_model_init (FileModel *self)
{
    FileModel *real = (FileModel *) self;
    real->items = g_ptr_array_new_with_free_func ((GDestroyNotify) file_model_item_free);
    real->cancellable = g_cancellable_new ();
    real->sort_column = DUC_SORT_NAME;
    real->sort_order = DUC_SORT_ASCENDING;
    real->filter_text = NULL;
    real->monitor = NULL;
}

static void
duc_file_model_class_init (FileModelClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->get_property = duc_file_model_get_property;
    obj_class->set_property = duc_file_model_set_property;
    obj_class->dispose = duc_file_model_dispose;
    obj_class->finalize = duc_file_model_finalize;

    obj_props[PROP_DIRECTORY] = g_param_spec_object ("directory", "Directory",
        "The directory this model represents", G_TYPE_FILE,
        G_PARAM_READWRITE | G_PARAM_CONSTRUCT);
    g_object_class_install_properties (obj_class, N_PROPS, obj_props);
}

FileModel *
duc_file_model_new (GFile *directory)
{
    return g_object_new (DUC_TYPE_FILE_MODEL, "directory", directory, NULL);
}

void
duc_file_model_set_directory (FileModel *self, GFile *directory)
{
    FileModel *real = (FileModel *) self;
    if (real->directory && g_file_equal (real->directory, directory))
        return;

    g_clear_object (&real->monitor);
    g_clear_object (&real->directory);
    real->directory = directory ? g_object_ref (directory) : NULL;

    g_ptr_array_set_size (real->items, 0);
    duc_file_model_reload (self, NULL, NULL);

    g_object_notify_by_pspec (G_OBJECT (self), obj_props[PROP_DIRECTORY]);

    if (real->directory)
    {
        real->monitor = g_file_monitor_directory (real->directory,
                                                   G_FILE_MONITOR_NONE,
                                                   NULL, NULL);
        if (real->monitor)
        {
            g_signal_connect (real->monitor, "changed",
                              G_CALLBACK (file_model_on_changed), self);
        }
    }
}

GFile *
duc_file_model_get_directory (FileModel *self)
{
    FileModel *real = (FileModel *) self;
    return real->directory;
}

void
duc_file_model_set_sort (FileModel *self, FileModelSortColumn column, FileModelSortOrder order)
{
    FileModel *real = (FileModel *) self;
    real->sort_column = column;
    real->sort_order = order;
    file_model_sort (self);
}

void
duc_file_model_set_filter (FileModel *self, const char *filter_text)
{
    FileModel *real = (FileModel *) self;
    g_free (real->filter_text);
    real->filter_text = g_strdup (filter_text);
}

gboolean
duc_file_model_reload (FileModel *self, GCancellable *cancellable, GError **error)
{
    FileModel *real = (FileModel *) self;
    GPtrArray *new_items = g_ptr_array_new_with_free_func ((GDestroyNotify) file_model_item_free);
    GFileEnumerator *enumerator;

    if (!real->directory)
        return TRUE;

    g_cancellable_reset (real->cancellable);

    enumerator = g_file_enumerate_children (real->directory,
        G_FILE_ATTRIBUTE_STANDARD_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_TYPE ","
        G_FILE_ATTRIBUTE_STANDARD_SIZE ","
        G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE ","
        G_FILE_ATTRIBUTE_TIME_MODIFIED ","
        G_FILE_ATTRIBUTE_TIME_CREATED ","
        G_FILE_ATTRIBUTE_UNIX_MODE,
        G_FILE_QUERY_INFO_NONE,
        cancellable ? cancellable : real->cancellable,
        error);

    if (!enumerator)
    {
        g_ptr_array_unref (new_items);
        return FALSE;
    }

    GFileInfo *info;
    while ((info = g_file_enumerator_next_file (enumerator,
                cancellable ? cancellable : real->cancellable, NULL)) != NULL)
    {
        const char *name = g_file_info_get_name (info);
        if (real->filter_text && strlen (real->filter_text) > 0)
        {
            const char *display = g_file_info_get_display_name (info);
            if (!g_strrstr (display, real->filter_text))
            {
                g_object_unref (info);
                continue;
            }
        }

        GFile *child = g_file_get_child (real->directory, name);
        FileModelItem *item = file_model_item_new_from_info (child, info);
        g_object_unref (child);
        g_ptr_array_add (new_items, item);
        g_object_unref (info);
    }

    g_object_unref (enumerator);

    g_ptr_array_unref (real->items);
    real->items = new_items;
    file_model_sort (self);

    g_list_model_items_changed (G_LIST_MODEL (self), 0, 0, real->items->len);
    return TRUE;
}

FileModelItem *
duc_file_model_get_item (FileModel *self, guint position)
{
    FileModel *real = (FileModel *) self;
    if (position >= real->items->len) return NULL;
    return g_ptr_array_index (real->items, position);
}

guint
duc_file_model_get_n_items (FileModel *self)
{
    FileModel *real = (FileModel *) self;
    return real->items->len;
}

GFile *
duc_file_model_get_file (FileModel *self, guint position)
{
    FileModelItem *item = duc_file_model_get_item (self, position);
    return item ? item->file : NULL;
}

GListModel *
duc_file_model_get_list_model (FileModel *self)
{
    return G_LIST_MODEL (self);
}
