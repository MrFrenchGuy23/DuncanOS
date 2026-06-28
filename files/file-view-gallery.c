#include "file-view-gallery.h"
#include <duncanos.h>
#include <duc-log.h>

struct _FileViewGallery {
    GtkWidget parent_instance;
    FileModel *model;
    GtkPaned *paned;
    GtkWidget *preview_area;
    GtkWidget *thumbnail_bar;
    GtkFlowBox *thumb_flow;
    GtkWidget *metadata_box;
    GtkPicture *preview_image;
    GtkLabel *name_label;
    GtkLabel *size_label;
    GtkLabel *created_label;
    GtkLabel *modified_label;
    GtkLabel *dims_label;
    GtkLabel *duration_label;
    GtkWidget *tags_entry;
    guint selected_index;
};

G_DEFINE_TYPE (FileViewGallery, duc_file_view_gallery, GTK_TYPE_WIDGET)

static void
update_preview (FileViewGallery *self)
{
    FileViewGallery *real = (FileViewGallery *) self;
    FileModelItem *item = duc_file_model_get_item (real->model, real->selected_index);
    if (!item) return;

    char *path = g_file_get_path (item->file);

    gtk_picture_set_filename (real->preview_image, path);
    gtk_label_set_text (real->name_label, item->display_name);

    if (item->size > 0)
    {
        char *size_str;
        if (item->size >= 1073741824)
            size_str = g_strdup_printf ("%.2f GB", item->size / 1073741824.0);
        else if (item->size >= 1048576)
            size_str = g_strdup_printf ("%.1f MB", item->size / 1048576.0);
        else if (item->size >= 1024)
            size_str = g_strdup_printf ("%.1f KB", item->size / 1024.0);
        else
            size_str = g_strdup_printf ("%" G_GUINT64_FORMAT " B", item->size);
        gtk_label_set_text (real->size_label, size_str);
        g_free (size_str);
    }
    else
        gtk_label_set_text (real->size_label, "Unknown");

    if (item->created)
    {
        char *s = g_date_time_format (item->created, "%x %X");
        gtk_label_set_text (real->created_label, s);
        g_free (s);
    }

    if (item->modified)
    {
        char *s = g_date_time_format (item->modified, "%x %X");
        gtk_label_set_text (real->modified_label, s);
        g_free (s);
    }

    if (item->content_type && g_content_type_is_a (item->content_type, "image/*"))
    {
        GFileInfo *info = g_file_query_info (item->file,
            G_FILE_ATTRIBUTE_STANDARD_SIZE,
            G_FILE_QUERY_INFO_NONE, NULL, NULL);
        if (info)
        {
            char *dims = g_strdup_printf ("%d x %d pixels", 0, 0);
            gtk_label_set_text (real->dims_label, dims);
            g_free (dims);
            g_object_unref (info);
        }
        gtk_widget_set_visible (GTK_WIDGET (real->dims_label), TRUE);
        gtk_widget_set_visible (GTK_WIDGET (real->duration_label), FALSE);
    }
    else if (item->content_type && g_content_type_is_a (item->content_type, "video/*"))
    {
        gtk_widget_set_visible (GTK_WIDGET (real->dims_label), TRUE);
        gtk_widget_set_visible (GTK_WIDGET (real->duration_label), TRUE);
    }
    else
    {
        gtk_widget_set_visible (GTK_WIDGET (real->dims_label), FALSE);
        gtk_widget_set_visible (GTK_WIDGET (real->duration_label), FALSE);
    }

    g_free (path);
}

static void
on_thumb_selected (GtkFlowBox *box, GtkFlowBoxChild *child, gpointer user_data)
{
    FileViewGallery *self = DUC_FILE_VIEW_GALLERY (user_data);
    FileViewGallery *real = (FileViewGallery *) self;

    GList *selected = gtk_flow_box_get_selected_children (box);
    if (selected)
    {
        GtkFlowBoxChild *sel = GTK_FLOW_BOX_CHILD (selected->data);
        gint idx = gtk_flow_box_child_get_index (sel);
        if (idx >= 0)
        {
            real->selected_index = (guint) idx;
            update_preview (self);
        }
        g_list_free (selected);
    }
}

static void
setup_thumb_item (GtkListItemFactory *factory, GtkListItem *list_item,
                  gpointer user_data)
{
    GtkWidget *pic = gtk_picture_new ();
    gtk_picture_set_can_shrink (GTK_PICTURE (pic), TRUE);
    gtk_widget_set_size_request (pic, 96, 72);
    g_object_set_data (G_OBJECT (list_item), "thumb-pic", pic);
    gtk_list_item_set_child (list_item, pic);
}

static void
bind_thumb_item (GtkListItemFactory *factory, GtkListItem *list_item,
                 gpointer user_data)
{
    GFile *file = gtk_list_item_get_item (list_item);
    if (!file) return;
    GtkWidget *pic = g_object_get_data (G_OBJECT (list_item), "thumb-pic");
    char *path = g_file_get_path (file);
    gtk_picture_set_filename (GTK_PICTURE (pic), path);
    g_free (path);
}

static void
duc_file_view_gallery_init (FileViewGallery *self)
{
    FileViewGallery *real = (FileViewGallery *) self;
    real->model = NULL;
    real->selected_index = 0;

    GtkWidget *vbox = gtk_box_new (GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_parent (vbox, GTK_WIDGET (self));

    real->paned = GTK_PANED (gtk_paned_new (GTK_ORIENTATION_VERTICAL));
    gtk_widget_set_vexpand (GTK_WIDGET (real->paned), TRUE);
    gtk_box_append (GTK_BOX (vbox), GTK_WIDGET (real->paned));

    real->preview_area = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
    real->preview_image = GTK_PICTURE (gtk_picture_new ());
    gtk_picture_set_can_shrink (real->preview_image, TRUE);
    gtk_widget_set_vexpand (GTK_WIDGET (real->preview_image), TRUE);
    gtk_widget_set_hexpand (GTK_WIDGET (real->preview_image), TRUE);
    gtk_box_append (GTK_BOX (real->preview_area), GTK_WIDGET (real->preview_image));

    real->metadata_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_size_request (real->metadata_box, 200, -1);

    real->name_label = GTK_LABEL (gtk_label_new (""));
    gtk_label_set_wrap (real->name_label, TRUE);
    gtk_widget_add_css_class (GTK_WIDGET (real->name_label), "heading");
    gtk_box_append (GTK_BOX (real->metadata_box), GTK_WIDGET (real->name_label));

    real->size_label = GTK_LABEL (gtk_label_new (""));
    gtk_box_append (GTK_BOX (real->metadata_box), GTK_WIDGET (real->size_label));

    real->created_label = GTK_LABEL (gtk_label_new (""));
    gtk_box_append (GTK_BOX (real->metadata_box), GTK_WIDGET (real->created_label));

    real->modified_label = GTK_LABEL (gtk_label_new (""));
    gtk_box_append (GTK_BOX (real->metadata_box), GTK_WIDGET (real->modified_label));

    real->dims_label = GTK_LABEL (gtk_label_new (""));
    gtk_box_append (GTK_BOX (real->metadata_box), GTK_WIDGET (real->dims_label));

    real->duration_label = GTK_LABEL (gtk_label_new (""));
    gtk_box_append (GTK_BOX (real->metadata_box), GTK_WIDGET (real->duration_label));

    GtkWidget *tags_frame = gtk_frame_new ("Tags");
    real->tags_entry = gtk_entry_new ();
    gtk_frame_set_child (GTK_FRAME (tags_frame), real->tags_entry);
    gtk_box_append (GTK_BOX (real->metadata_box), tags_frame);

    GtkWidget *actions_frame = gtk_frame_new ("Quick Actions");
    GtkWidget *actions_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_frame_set_child (GTK_FRAME (actions_frame), actions_box);

    GtkWidget *rotate_btn = gtk_button_new_with_label ("Rotate");
    GtkWidget *markup_btn = gtk_button_new_with_label ("Markup");
    GtkWidget *share_btn = gtk_button_new_with_label ("Share");
    GtkWidget *fav_btn = gtk_button_new_with_label ("Favorite");
    gtk_box_append (GTK_BOX (actions_box), rotate_btn);
    gtk_box_append (GTK_BOX (actions_box), markup_btn);
    gtk_box_append (GTK_BOX (actions_box), share_btn);
    gtk_box_append (GTK_BOX (actions_box), fav_btn);
    gtk_box_append (GTK_BOX (real->metadata_box), actions_frame);

    gtk_paned_set_start_child (real->paned, real->preview_area);
    gtk_paned_set_end_child (real->paned, real->metadata_box);
    gtk_paned_set_shrink_start_child (real->paned, TRUE);
    gtk_paned_set_shrink_end_child (real->paned, FALSE);
    gtk_paned_set_position (real->paned, 70);

    GtkWidget *bottom = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);

    GtkListItemFactory *thumb_factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (thumb_factory, "setup", G_CALLBACK (setup_thumb_item), NULL);
    g_signal_connect (thumb_factory, "bind", G_CALLBACK (bind_thumb_item), NULL);

    GtkListView *thumb_list = GTK_LIST_VIEW (gtk_list_view_new (
        GTK_SELECTION_MODEL (gtk_single_selection_new (NULL)), thumb_factory));
    gtk_widget_set_size_request (GTK_WIDGET (thumb_list), -1, 120);
    GtkWidget *thumb_scroll = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (thumb_scroll),
                                    GTK_WIDGET (thumb_list));
    gtk_box_append (GTK_BOX (bottom), thumb_scroll);
    gtk_box_append (GTK_BOX (vbox), bottom);
}

static void
duc_file_view_gallery_finalize (GObject *obj)
{
    FileViewGallery *real = (FileViewGallery *) obj;
    g_clear_object (&real->model);
    G_OBJECT_CLASS (duc_file_view_gallery_parent_class)->finalize (obj);
}

static void
duc_file_view_gallery_class_init (FileViewGalleryClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_view_gallery_finalize;
}

FileViewGallery *
duc_file_view_gallery_new (FileModel *model)
{
    FileViewGallery *self = g_object_new (DUC_TYPE_FILE_VIEW_GALLERY, NULL);
    duc_file_view_gallery_set_model (self, model);
    return self;
}

void
duc_file_view_gallery_set_model (FileViewGallery *self, FileModel *model)
{
    FileViewGallery *real = (FileViewGallery *) self;
    g_set_object (&real->model, model);
    update_preview (self);
}

FileModel *
duc_file_view_gallery_get_model (FileViewGallery *self)
{
    FileViewGallery *real = (FileViewGallery *) self;
    return real->model;
}
