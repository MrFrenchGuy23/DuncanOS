#include "file-quick-look.h"
#include <duncanos.h>
#include <duc-log.h>

struct _FileQuickLook {
    GObject parent_instance;
    GtkWindow *parent;
    GtkWindow *overlay;
    GtkWidget *stack;
    GtkWidget *image_view;
    GtkWidget *text_view;
    GtkWidget *video_view;
    GtkWidget *pdf_view;
    GtkWidget *placeholder;

    GList *files;
    guint current_index;
    gboolean visible;

    GtkGesture *zoom_gesture;
    double zoom_level;
};

G_DEFINE_TYPE (FileQuickLook, duc_file_quick_look, G_TYPE_OBJECT)

static void
update_content (FileQuickLook *self)
{
    if (!self->files)
        return;

    GFile *file = g_list_nth_data (self->files, self->current_index);
    if (!file)
        return;

    char *path = g_file_get_path (file);
    char *uri = g_file_get_uri (file);

    GFileInfo *info = g_file_query_info (file,
        G_FILE_ATTRIBUTE_STANDARD_CONTENT_TYPE ","
        G_FILE_ATTRIBUTE_STANDARD_NAME,
        G_FILE_QUERY_INFO_NONE, NULL, NULL);

    if (!info)
    {
        gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "placeholder");
        g_free (path);
        g_free (uri);
        return;
    }

    const char *content_type = g_file_info_get_content_type (info);
    const char *name = g_file_info_get_display_name (info);

    gtk_window_set_title (GTK_WINDOW (self->overlay), name);

    if (content_type && g_content_type_is_a (content_type, "image/*"))
    {
        GtkWidget *picture = gtk_picture_new_for_filename (path);
        gtk_picture_set_can_shrink (GTK_PICTURE (picture), TRUE);
        gtk_widget_set_vexpand (picture, TRUE);
        gtk_widget_set_hexpand (picture, TRUE);

        gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "image");
    }
    else if (content_type && g_content_type_is_a (content_type, "text/*"))
    {
        char *contents;
        gsize len;
        if (g_file_load_contents (file, NULL, &contents, &len, NULL, NULL))
        {
            gtk_text_buffer_set_text (
                gtk_text_view_get_buffer (GTK_TEXT_VIEW (self->text_view)),
                contents, len);
            g_free (contents);
        }
        gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "text");
    }
    else if (content_type && (g_content_type_is_a (content_type, "video/*") ||
                               g_content_type_is_a (content_type, "audio/*")))
    {
        gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "video");
    }
    else if (content_type && g_content_type_equals (content_type, "application/pdf"))
    {
        gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "pdf");
    }
    else
    {
        gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "placeholder");
    }

    g_object_unref (info);
    g_free (path);
    g_free (uri);
}

static void
key_handler (GtkEventControllerKey *controller, guint keyval,
             guint keycode, GdkModifierType state, gpointer user_data)
{
    FileQuickLook *self = DUC_FILE_QUICK_LOOK (user_data);

    switch (keyval)
    {
    case GDK_KEY_Escape:
        duc_file_quick_look_hide (self);
        break;
    case GDK_KEY_Left:
    case GDK_KEY_Up:
        duc_file_quick_look_prev (self);
        break;
    case GDK_KEY_Right:
    case GDK_KEY_Down:
        duc_file_quick_look_next (self);
        break;
    case GDK_KEY_space:
        duc_file_quick_look_hide (self);
        break;
    default:
        break;
    }
}

static void
duc_file_quick_look_init (FileQuickLook *self)
{
    self->visible = FALSE;
    self->current_index = 0;
    self->files = NULL;
    self->zoom_level = 1.0;
}

static void
duc_file_quick_look_finalize (GObject *obj)
{
    FileQuickLook *self = DUC_FILE_QUICK_LOOK (obj);
    if (self->overlay)
        gtk_window_destroy (GTK_WINDOW (self->overlay));
    g_list_free_full (self->files, g_object_unref);
    G_OBJECT_CLASS (duc_file_quick_look_parent_class)->finalize (obj);
}

static void
duc_file_quick_look_class_init (FileQuickLookClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_quick_look_finalize;
}

FileQuickLook *
duc_file_quick_look_new (GtkWindow *parent)
{
    FileQuickLook *self = g_object_new (DUC_TYPE_FILE_QUICK_LOOK, NULL);
    self->parent = parent;

    self->overlay = GTK_WINDOW (gtk_window_new ());
    gtk_window_set_transient_for (self->overlay, parent);
    gtk_window_set_modal (self->overlay, TRUE);
    gtk_window_set_decorated (self->overlay, FALSE);
    gtk_window_set_default_size (self->overlay, 900, 700);
    gtk_widget_set_size_request (GTK_WIDGET (self->overlay), 600, 400);

    GtkWidget *overlay_widget = gtk_overlay_new ();
    gtk_window_set_child (self->overlay, overlay_widget);

    GtkCssProvider *css = gtk_css_provider_new ();
    gtk_css_provider_load_from_string (css,
        "window { background-color: rgba(0,0,0,0.85); }");
    gtk_style_context_add_provider (
        gtk_widget_get_style_context (GTK_WIDGET (self->overlay)),
        GTK_STYLE_PROVIDER (css),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref (css);

    self->stack = gtk_stack_new ();
    gtk_stack_set_transition_type (GTK_STACK (self->stack),
                                   GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_vhomogeneous (GTK_STACK (self->stack), TRUE);
    gtk_overlay_set_child (GTK_OVERLAY (overlay_widget), self->stack);

    self->placeholder = gtk_label_new ("No preview available");
    gtk_widget_add_css_class (self->placeholder, "dim-label");
    gtk_stack_add_named (GTK_STACK (self->stack), self->placeholder, "placeholder");

    self->image_view = gtk_picture_new ();
    gtk_picture_set_can_shrink (GTK_PICTURE (self->image_view), TRUE);
    gtk_widget_set_vexpand (self->image_view, TRUE);
    gtk_widget_set_hexpand (self->image_view, TRUE);
    gtk_stack_add_named (GTK_STACK (self->stack), self->image_view, "image");

    self->text_view = gtk_text_view_new ();
    gtk_text_view_set_editable (GTK_TEXT_VIEW (self->text_view), FALSE);
    gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (self->text_view), GTK_WRAP_WORD);
    GtkWidget *scrolled = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled), self->text_view);
    gtk_stack_add_named (GTK_STACK (self->stack), scrolled, "text");

    gtk_stack_set_visible_child_name (GTK_STACK (self->stack), "placeholder");

    GtkEventController *key = gtk_event_controller_key_new ();
    g_signal_connect (key, "key-pressed", G_CALLBACK (key_handler), self);
    gtk_widget_add_controller (GTK_WIDGET (self->overlay), key);

    self->zoom_gesture = gtk_gesture_zoom_new ();
    gtk_widget_add_controller (GTK_WIDGET (self->overlay),
                               GTK_EVENT_CONTROLLER (self->zoom_gesture));

    return self;
}

void
duc_file_quick_look_show (FileQuickLook *self, GList *files, guint index)
{
    if (self->files)
        g_list_free_full (self->files, g_object_unref);

    self->files = NULL;
    for (GList *l = files; l; l = l->next)
        self->files = g_list_append (self->files, g_object_ref (l->data));

    self->current_index = index;
    update_content (self);

    gtk_window_present (self->overlay);
    gtk_window_fullscreen (self->overlay);
    self->visible = TRUE;
}

void
duc_file_quick_look_hide (FileQuickLook *self)
{
    if (!self->visible) return;
    gtk_window_unfullscreen (self->overlay);
    gtk_widget_set_visible (GTK_WIDGET (self->overlay), FALSE);
    self->visible = FALSE;
}

gboolean
duc_file_quick_look_is_visible (FileQuickLook *self)
{
    return self->visible;
}

void
duc_file_quick_look_next (FileQuickLook *self)
{
    if (!self->files) return;
    guint n = g_list_length (self->files);
    if (n == 0) return;
    self->current_index = (self->current_index + 1) % n;
    update_content (self);
}

void
duc_file_quick_look_prev (FileQuickLook *self)
{
    if (!self->files) return;
    guint n = g_list_length (self->files);
    if (n == 0) return;
    self->current_index = (self->current_index + n - 1) % n;
    update_content (self);
}

void
duc_file_quick_look_set_index (FileQuickLook *self, guint index)
{
    self->current_index = index;
    update_content (self);
}

guint
duc_file_quick_look_get_index (FileQuickLook *self)
{
    return self->current_index;
}
