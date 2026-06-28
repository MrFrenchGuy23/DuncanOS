#include "file-properties.h"
#include <duncanos.h>
#include <duc-log.h>
#include "file-tags.h"
#include <sys/stat.h>

struct _FileProperties {
    GObject parent_instance;
    GtkWidget *dialog;
    GFile *file;
    GtkWidget *name_value;
    GtkWidget *kind_value;
    GtkWidget *size_value;
    GtkWidget *location_value;
    GtkWidget *created_value;
    GtkWidget *modified_value;
    GtkWidget *accessed_value;
    GtkWidget *owner_value;
    GtkWidget *group_value;
    GtkWidget *permissions_value;
    GtkWidget *tags_flow;
    GtkWidget *preview;
    GtkWidget *comments_entry;
    GtkWidget *app_chooser;
    GtkWidget *owner_read;
    GtkWidget *owner_write;
    GtkWidget *owner_exec;
    GtkWidget *group_read;
    GtkWidget *group_write;
    GtkWidget *group_exec;
    GtkWidget *everyone_read;
    GtkWidget *everyone_write;
    GtkWidget *everyone_exec;
};

G_DEFINE_TYPE (FileProperties, duc_file_properties, G_TYPE_OBJECT)

static char *
format_size (guint64 size)
{
    if (size < 1024)
        return g_strdup_printf ("%" G_GUINT64_FORMAT " bytes", size);
    else if (size < 1024 * 1024)
        return g_strdup_printf ("%.1f KB", size / 1024.0);
    else if (size < 1024 * 1024 * 1024)
        return g_strdup_printf ("%.1f MB", size / (1024.0 * 1024.0));
    else
        return g_strdup_printf ("%.2f GB", size / (1024.0 * 1024.0 * 1024.0));
}

static char *
format_mode (guint32 mode)
{
    GString *str = g_string_new ("");
    g_string_append_c (str, S_ISDIR (mode) ? 'd' : '-');
    g_string_append_c (str, (mode & S_IRUSR) ? 'r' : '-');
    g_string_append_c (str, (mode & S_IWUSR) ? 'w' : '-');
    g_string_append_c (str, (mode & S_IXUSR) ? 'x' : '-');
    g_string_append_c (str, (mode & S_IRGRP) ? 'r' : '-');
    g_string_append_c (str, (mode & S_IWGRP) ? 'w' : '-');
    g_string_append_c (str, (mode & S_IXGRP) ? 'x' : '-');
    g_string_append_c (str, (mode & S_IROTH) ? 'r' : '-');
    g_string_append_c (str, (mode & S_IWOTH) ? 'w' : '-');
    g_string_append_c (str, (mode & S_IXOTH) ? 'x' : '-');
    return g_string_free (str, FALSE);
}

static void
add_info_row (GtkWidget *grid, int row, const char *label, GtkWidget **value_out)
{
    GtkWidget *lbl = gtk_label_new (label);
    gtk_widget_add_css_class (lbl, "dim-label");
    gtk_widget_set_halign (lbl, GTK_ALIGN_END);
    gtk_grid_attach (GTK_GRID (grid), lbl, 0, row, 1, 1);

    GtkWidget *val = gtk_label_new ("");
    gtk_widget_set_halign (val, GTK_ALIGN_START);
    gtk_label_set_selectable (GTK_LABEL (val), TRUE);
    gtk_widget_set_hexpand (val, TRUE);
    gtk_grid_attach (GTK_GRID (grid), val, 1, row, 1, 1);

    if (value_out) *value_out = val;
}

static GtkWidget *
create_permissions_check (const char *label, GtkWidget **check_out)
{
    GtkWidget *check = gtk_check_button_new_with_label (label);
    *check_out = check;
    return check;
}

static void
load_file_info (FileProperties *self)
{
    GFileInfo *info = g_file_query_info (self->file,
        G_FILE_ATTRIBUTE_STANDARD_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_DISPLAY_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_TYPE ","
        G_FILE_ATTRIBUTE_STANDARD_SIZE ","
        G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE ","
        G_FILE_ATTRIBUTE_TIME_MODIFIED ","
        G_FILE_ATTRIBUTE_TIME_CREATED ","
        G_FILE_ATTRIBUTE_TIME_ACCESS ","
        G_FILE_ATTRIBUTE_OWNER_USER ","
        G_FILE_ATTRIBUTE_OWNER_GROUP ","
        G_FILE_ATTRIBUTE_UNIX_MODE,
        G_FILE_QUERY_INFO_NONE, NULL, NULL);

    if (!info) return;

    gtk_label_set_text (GTK_LABEL (self->name_value),
        g_file_info_get_display_name (info));

    const char *content_type = g_file_info_get_content_type (info);
    if (content_type)
    {
        char *desc = g_content_type_get_description (content_type);
        gtk_label_set_text (GTK_LABEL (self->kind_value), desc);
        g_free (desc);
    }

    char *size_str = format_size (g_file_info_get_size (info));
    gtk_label_set_text (GTK_LABEL (self->size_value), size_str);
    g_free (size_str);

    char *path = g_file_get_path (self->file);
    gtk_label_set_text (GTK_LABEL (self->location_value), path ? path : "");
    g_free (path);

    GDateTime *created = g_file_info_get_creation_date_time (info);
    if (created)
    {
        char *s = g_date_time_format (created, "%x %X");
        gtk_label_set_text (GTK_LABEL (self->created_value), s);
        g_free (s);
    }

    GDateTime *modified = g_file_info_get_modification_date_time (info);
    if (modified)
    {
        char *s = g_date_time_format (modified, "%x %X");
        gtk_label_set_text (GTK_LABEL (self->modified_value), s);
        g_free (s);
    }

    GDateTime *accessed = g_file_info_get_access_date_time (info);
    if (accessed)
    {
        char *s = g_date_time_format (accessed, "%x %X");
        gtk_label_set_text (GTK_LABEL (self->accessed_value), s);
        g_free (s);
    }

    const char *owner = g_file_info_get_attribute_string (info,
        G_FILE_ATTRIBUTE_OWNER_USER);
    if (owner) gtk_label_set_text (GTK_LABEL (self->owner_value), owner);

    const char *group = g_file_info_get_attribute_string (info,
        G_FILE_ATTRIBUTE_OWNER_GROUP);
    if (group) gtk_label_set_text (GTK_LABEL (self->group_value), group);

    guint32 mode = g_file_info_get_attribute_uint32 (info,
        G_FILE_ATTRIBUTE_UNIX_MODE);
    if (mode)
    {
        char *mode_str = format_mode (mode);
        gtk_label_set_text (GTK_LABEL (self->permissions_value), mode_str);
        g_free (mode_str);

        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->owner_read),
            (mode & S_IRUSR) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->owner_write),
            (mode & S_IWUSR) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->owner_exec),
            (mode & S_IXUSR) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->group_read),
            (mode & S_IRGRP) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->group_write),
            (mode & S_IWGRP) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->group_exec),
            (mode & S_IXGRP) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->everyone_read),
            (mode & S_IROTH) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->everyone_write),
            (mode & S_IWOTH) != 0);
        gtk_check_button_set_active (GTK_CHECK_BUTTON (self->everyone_exec),
            (mode & S_IXOTH) != 0);
    }

    g_object_unref (info);

    char *uri = g_file_get_uri (self->file);
    if (uri)
    {
        GtkWidget *preview_pic = gtk_picture_new_for_filename (
            g_file_get_path (self->file));
        gtk_picture_set_can_shrink (GTK_PICTURE (preview_pic), TRUE);
        gtk_widget_set_size_request (preview_pic, 256, 256);

        GtkWidget *prev_box = gtk_frame_new (NULL);
        gtk_frame_set_child (GTK_FRAME (prev_box), preview_pic);
        gtk_box_prepend (GTK_BOX (
            gtk_widget_get_parent (self->preview)), prev_box);
        g_free (uri);
    }
}

static void
duc_file_properties_init (FileProperties *self)
{
    (void)self;
}

static void
duc_file_properties_finalize (GObject *obj)
{
    FileProperties *self = DUC_FILE_PROPERTIES (obj);
    g_clear_object (&self->file);
    G_OBJECT_CLASS (duc_file_properties_parent_class)->finalize (obj);
}

static void
duc_file_properties_class_init (FilePropertiesClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_properties_finalize;
}

FileProperties *
duc_file_properties_new (GtkWindow *parent, GFile *file)
{
    FileProperties *self = g_object_new (DUC_TYPE_FILE_PROPERTIES, NULL);
    self->file = g_object_ref (file);

    self->dialog = gtk_dialog_new_with_buttons (
        "Get Info", parent,
        GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT,
        "Close", GTK_RESPONSE_CLOSE,
        NULL);

    gtk_window_set_default_size (GTK_WINDOW (self->dialog), 480, 600);

    GtkWidget *content = gtk_dialog_get_content_area (GTK_DIALOG (self->dialog));
    GtkWidget *main_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start (main_box, 12);
    gtk_widget_set_margin_end (main_box, 12);
    gtk_widget_set_margin_top (main_box, 12);
    gtk_widget_set_margin_bottom (main_box, 12);
    gtk_box_append (GTK_BOX (content), main_box);

    GtkWidget *preview_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 12);
    self->preview = preview_box;
    gtk_box_append (GTK_BOX (main_box), preview_box);

    GtkWidget *scroll = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_has_frame (GTK_SCROLLED_WINDOW (scroll), TRUE);
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scroll),
                                     GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_box_append (GTK_BOX (main_box), scroll);

    GtkWidget *notebook = gtk_notebook_new ();
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scroll), notebook);

    GtkWidget *general_grid = gtk_grid_new ();
    gtk_grid_set_row_spacing (GTK_GRID (general_grid), 6);
    gtk_grid_set_column_spacing (GTK_GRID (general_grid), 12);
    gtk_widget_set_margin_start (general_grid, 12);
    gtk_widget_set_margin_end (general_grid, 12);
    gtk_widget_set_margin_top (general_grid, 12);
    gtk_widget_set_margin_bottom (general_grid, 12);

    add_info_row (general_grid, 0, "Name:", &self->name_value);
    add_info_row (general_grid, 1, "Kind:", &self->kind_value);
    add_info_row (general_grid, 2, "Size:", &self->size_value);
    add_info_row (general_grid, 3, "Where:", &self->location_value);
    add_info_row (general_grid, 4, "Created:", &self->created_value);
    add_info_row (general_grid, 5, "Modified:", &self->modified_value);
    add_info_row (general_grid, 6, "Accessed:", &self->accessed_value);

    gtk_notebook_append_page (GTK_NOTEBOOK (notebook), general_grid,
                              gtk_label_new ("General"));

    GtkWidget *perm_grid = gtk_grid_new ();
    gtk_grid_set_row_spacing (GTK_GRID (perm_grid), 6);
    gtk_grid_set_column_spacing (GTK_GRID (perm_grid), 12);
    gtk_widget_set_margin_start (perm_grid, 12);
    gtk_widget_set_margin_end (perm_grid, 12);
    gtk_widget_set_margin_top (perm_grid, 12);
    gtk_widget_set_margin_bottom (perm_grid, 12);

    add_info_row (perm_grid, 0, "Owner:", &self->owner_value);
    add_info_row (perm_grid, 1, "Group:", &self->group_value);
    add_info_row (perm_grid, 2, "Permissions:", &self->permissions_value);

    GtkWidget *perm_frame = gtk_frame_new ("Access Permissions");
    GtkWidget *perm_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    gtk_frame_set_child (GTK_FRAME (perm_frame), perm_box);
    gtk_grid_attach (GTK_GRID (perm_grid), perm_frame, 0, 3, 2, 1);

    GtkWidget *owner_label = gtk_label_new ("Owner:");
    gtk_box_append (GTK_BOX (perm_box), owner_label);
    GtkWidget *owner_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_append (GTK_BOX (perm_box), owner_hbox);
    gtk_box_append (GTK_BOX (owner_hbox), create_permissions_check ("Read", &self->owner_read));
    gtk_box_append (GTK_BOX (owner_hbox), create_permissions_check ("Write", &self->owner_write));
    gtk_box_append (GTK_BOX (owner_hbox), create_permissions_check ("Execute", &self->owner_exec));

    GtkWidget *group_label = gtk_label_new ("Group:");
    gtk_box_append (GTK_BOX (perm_box), group_label);
    GtkWidget *group_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_append (GTK_BOX (perm_box), group_hbox);
    gtk_box_append (GTK_BOX (group_hbox), create_permissions_check ("Read", &self->group_read));
    gtk_box_append (GTK_BOX (group_hbox), create_permissions_check ("Write", &self->group_write));
    gtk_box_append (GTK_BOX (group_hbox), create_permissions_check ("Execute", &self->group_exec));

    GtkWidget *everyone_label = gtk_label_new ("Everyone:");
    gtk_box_append (GTK_BOX (perm_box), everyone_label);
    GtkWidget *everyone_hbox = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_append (GTK_BOX (perm_box), everyone_hbox);
    gtk_box_append (GTK_BOX (everyone_hbox), create_permissions_check ("Read", &self->everyone_read));
    gtk_box_append (GTK_BOX (everyone_hbox), create_permissions_check ("Write", &self->everyone_write));
    gtk_box_append (GTK_BOX (everyone_hbox), create_permissions_check ("Execute", &self->everyone_exec));

    gtk_notebook_append_page (GTK_NOTEBOOK (notebook), perm_grid,
                              gtk_label_new ("Permissions"));

    GtkWidget *comments_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start (comments_box, 12);
    gtk_widget_set_margin_end (comments_box, 12);
    gtk_widget_set_margin_top (comments_box, 12);
    gtk_widget_set_margin_bottom (comments_box, 12);
    self->comments_entry = gtk_text_view_new ();
    gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (self->comments_entry), GTK_WRAP_WORD);
    gtk_widget_set_vexpand (self->comments_entry, TRUE);
    gtk_box_append (GTK_BOX (comments_box), self->comments_entry);
    gtk_notebook_append_page (GTK_NOTEBOOK (notebook), comments_box,
                              gtk_label_new ("Comments"));

    g_signal_connect_swapped (self->dialog, "response",
                              G_CALLBACK (gtk_window_destroy), self->dialog);

    load_file_info (self);

    return self;
}

void
duc_file_properties_show (FileProperties *self)
{
    gtk_window_present (GTK_WINDOW (self->dialog));
}
