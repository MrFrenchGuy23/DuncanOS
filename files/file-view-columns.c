#include "file-view-columns.h"
#include <duncanos.h>
#include <duc-log.h>

struct _FileViewColumns {
    GtkWidget parent_instance;
    GtkScrolledWindow *scroll;
    GtkBox *column_box;
    GFile *root;
    GPtrArray *columns;
    guint active_column;
};

typedef struct {
    GtkColumnView *view;
    GListStore *store;
    GtkSingleSelection *selection;
    GFile *directory;
} ColumnViewData;

G_DEFINE_TYPE (FileViewColumns, duc_file_view_columns, GTK_TYPE_WIDGET)

static void
column_view_data_free (ColumnViewData *cvd)
{
    g_clear_object (&cvd->store);
    g_clear_object (&cvd->selection);
    g_clear_object (&cvd->directory);
    g_free (cvd);
}

static void
setup_col_item (GtkListItemFactory *factory, GtkListItem *list_item,
                gpointer user_data)
{
    GtkWidget *label = gtk_label_new ("");
    gtk_widget_set_halign (label, GTK_ALIGN_START);
    g_object_set_data (G_OBJECT (list_item), "col-label", label);
    gtk_list_item_set_child (list_item, label);
}

static void
bind_col_item (GtkListItemFactory *factory, GtkListItem *list_item,
               gpointer user_data)
{
    GFile *file = gtk_list_item_get_item (list_item);
    if (!file) return;
    GtkWidget *label = g_object_get_data (G_OBJECT (list_item), "col-label");
    char *name = g_file_get_basename (file);
    gtk_label_set_text (GTK_LABEL (label), name);
    g_free (name);
}

static void
load_directory_into_column (ColumnViewData *cvd)
{
    if (!cvd->directory) return;

    g_list_store_remove_all (cvd->store);

    GFileEnumerator *enumerator = g_file_enumerate_children (cvd->directory,
        G_FILE_ATTRIBUTE_STANDARD_NAME,
        G_FILE_QUERY_INFO_NONE, NULL, NULL);

    if (enumerator)
    {
        GFileInfo *info;
        while ((info = g_file_enumerator_next_file (enumerator, NULL, NULL)) != NULL)
        {
            const char *name = g_file_info_get_name (info);
            GFile *child = g_file_get_child (cvd->directory, name);
            g_list_store_append (cvd->store, child);
            g_object_unref (child);
            g_object_unref (info);
        }
        g_object_unref (enumerator);
    }
}

static ColumnViewData *
create_column_view (GFile *directory)
{
    ColumnViewData *cvd = g_new0 (ColumnViewData, 1);
    cvd->store = g_list_store_new (G_TYPE_FILE);
    cvd->directory = directory ? g_object_ref (directory) : NULL;

    GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup", G_CALLBACK (setup_col_item), NULL);
    g_signal_connect (factory, "bind", G_CALLBACK (bind_col_item), NULL);

    cvd->selection = GTK_SINGLE_SELECTION (gtk_single_selection_new (
        G_LIST_MODEL (cvd->store)));
    GtkColumnView *view = GTK_COLUMN_VIEW (gtk_column_view_new (
        GTK_SELECTION_MODEL (cvd->selection)));

    GtkColumnViewColumn *name_col = gtk_column_view_column_new ("Name", factory);
    gtk_column_view_column_set_expand (name_col, TRUE);
    gtk_column_view_append_column (view, name_col);

    cvd->view = view;
    load_directory_into_column (cvd);

    return cvd;
}

static void
add_column_for_directory (FileViewColumns *real, GFile *dir)
{
    ColumnViewData *cvd = create_column_view (dir);
    g_ptr_array_add (real->columns, cvd);

    GtkWidget *frame = gtk_frame_new (NULL);
    gtk_frame_set_child (GTK_FRAME (frame), GTK_WIDGET (cvd->view));

    gtk_box_append (real->column_box, frame);
}

static void
rebuild_columns (FileViewColumns *real)
{
    for (guint i = 0; i < real->columns->len; i++)
    {
        ColumnViewData *cvd = g_ptr_array_index (real->columns, i);
        column_view_data_free (cvd);
    }
    g_ptr_array_set_size (real->columns, 0);

    GtkWidget *child;
    while ((child = gtk_widget_get_first_child (GTK_WIDGET (real->column_box))) != NULL)
        gtk_box_remove (real->column_box, child);

    if (!real->root) return;

    GFile *current = g_object_ref (real->root);
    GPtrArray *path_parts = g_ptr_array_new ();
    g_ptr_array_add (path_parts, current);

    while (TRUE)
    {
        GFile *parent = g_file_get_parent (current);
        if (!parent) break;
        GPtrArray *new_parts = g_ptr_array_new ();
        g_ptr_array_add (new_parts, parent);
        for (guint i = 0; i < path_parts->len; i++)
            g_ptr_array_add (new_parts, g_ptr_array_index (path_parts, i));
        g_ptr_array_unref (path_parts);
        path_parts = new_parts;
        current = parent;
    }

    for (guint i = 0; i < path_parts->len; i++)
    {
        GFile *part = g_ptr_array_index (path_parts, i);
        add_column_for_directory (real, part);
    }

    g_ptr_array_unref (path_parts);
}

static void
duc_file_view_columns_init (FileViewColumns *self)
{
    FileViewColumns *real = (FileViewColumns *) self;
    real->columns = g_ptr_array_new_with_free_func (
        (GDestroyNotify) column_view_data_free);

    GtkWidget *scroll = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll),
                                     GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    gtk_widget_set_parent (scroll, GTK_WIDGET (self));

    real->column_box = GTK_BOX (gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0));
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scroll),
                                    GTK_WIDGET (real->column_box));
}

static void
duc_file_view_columns_finalize (GObject *obj)
{
    FileViewColumns *real = (FileViewColumns *) obj;
    g_clear_object (&real->root);
    g_ptr_array_unref (real->columns);
    G_OBJECT_CLASS (duc_file_view_columns_parent_class)->finalize (obj);
}

static void
duc_file_view_columns_class_init (FileViewColumnsClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_view_columns_finalize;
}

FileViewColumns *
duc_file_view_columns_new (GFile *root)
{
    FileViewColumns *self = g_object_new (DUC_TYPE_FILE_VIEW_COLUMNS, NULL);
    duc_file_view_columns_set_root (self, root);
    return self;
}

void
duc_file_view_columns_set_root (FileViewColumns *self, GFile *root)
{
    FileViewColumns *real = (FileViewColumns *) self;
    g_set_object (&real->root, root);
    rebuild_columns (real);
}
