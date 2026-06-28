#include "file-view-icons.h"
#include <duncanos.h>
#include <duc-log.h>

struct _FileViewIcons {
    GtkWidget parent_instance;
    FileModel *model;
    GtkGridView *grid_view;
    GtkListItem *factory;
    GtkSingleSelection *selection;
    GtkAdjustment *thumb_adjustment;
    guint thumb_size;
    GtkWidget *context_menu;
};

G_DEFINE_TYPE (FileViewIcons, duc_file_view_icons, GTK_TYPE_WIDGET)

static void
setup_grid_item (GtkListItemFactory *factory, GtkListItem *list_item,
                 gpointer user_data)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget *icon = gtk_image_new ();
    gtk_image_set_icon_size (GTK_IMAGE (icon), GTK_ICON_SIZE_LARGE);
    GtkWidget *label = gtk_label_new ("");
    gtk_label_set_wrap (GTK_LABEL (label), TRUE);
    gtk_label_set_max_width_chars (GTK_LABEL (label), 12);
    gtk_widget_set_halign (label, GTK_ALIGN_CENTER);

    gtk_box_append (GTK_BOX (box), icon);
    gtk_box_append (GTK_BOX (box), label);

    g_object_set_data (G_OBJECT (list_item), "fv-icon", icon);
    g_object_set_data (G_OBJECT (list_item), "fv-label", label);

    gtk_list_item_set_child (list_item, box);
}

static void
bind_grid_item (GtkListItemFactory *factory, GtkListItem *list_item,
                gpointer user_data)
{
    GFile *file = gtk_list_item_get_item (list_item);
    if (!file) return;

    GtkWidget *label = g_object_get_data (G_OBJECT (list_item), "fv-label");
    GtkWidget *icon = g_object_get_data (G_OBJECT (list_item), "fv-icon");

    char *display = g_file_get_basename (file);
    gtk_label_set_text (GTK_LABEL (label), display);
    g_free (display);

    GFileInfo *info = g_file_query_info (file,
        G_FILE_ATTRIBUTE_STANDARD_ICON,
        G_FILE_QUERY_INFO_NONE, NULL, NULL);

    if (info)
    {
        GIcon *gicon = g_file_info_get_icon (info);
        if (gicon)
            gtk_image_set_from_gicon (GTK_IMAGE (icon), gicon);
        g_object_unref (info);
    }
}

static void
context_menu_popup (GtkWidget *widget, GdkRectangle *rect, gpointer user_data)
{
    FileViewIcons *self = DUC_FILE_VIEW_ICONS (user_data);
    GtkWidget *menu = gtk_popover_menu_new_from_model (G_MENU_MODEL (self->context_menu));
    gtk_popover_set_pointing_to (GTK_POPOVER (menu), rect);
    gtk_widget_set_parent (menu, GTK_WIDGET (self));
    gtk_popover_popup (GTK_POPOVER (menu));
}

static void
on_right_click (GtkGestureClick *gesture, gint n_press, gdouble x, gdouble y,
                gpointer user_data)
{
    FileViewIcons *self = DUC_FILE_VIEW_ICONS (user_data);
    GdkRectangle rect = { (int) x, (int) y, 1, 1 };
    context_menu_popup (GTK_WIDGET (self), &rect, self);
}

static void
duc_file_view_icons_init (FileViewIcons *self)
{
    self->thumb_size = 96;
    self->model = NULL;

    GtkWidget *scrolled = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                     GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_parent (scrolled, GTK_WIDGET (self));

    GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup", G_CALLBACK (setup_grid_item), NULL);
    g_signal_connect (factory, "bind", G_CALLBACK (bind_grid_item), NULL);

    GtkNoSelection *no_sel = gtk_no_selection_new (NULL);
    self->grid_view = GTK_GRID_VIEW (gtk_grid_view_new (GTK_SELECTION_MODEL (no_sel), factory));
    gtk_grid_view_set_max_columns (GTK_GRID_VIEW (self->grid_view), 128);
    gtk_grid_view_set_min_columns (GTK_GRID_VIEW (self->grid_view), 72);
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled),
                                    GTK_WIDGET (self->grid_view));

    self->selection = GTK_SINGLE_SELECTION (gtk_single_selection_new (NULL));
    gtk_single_selection_set_autoselect (self->selection, FALSE);

    GtkGestureClick *right = GTK_GESTURE_CLICK (gtk_gesture_click_new ());
    gtk_gesture_single_set_button (GTK_GESTURE_SINGLE (right), 3);
    g_signal_connect (right, "pressed", G_CALLBACK (on_right_click), self);
    gtk_widget_add_controller (GTK_WIDGET (self), GTK_EVENT_CONTROLLER (right));

    GMenu *menu = g_menu_new ();
    g_menu_append (menu, "Open", "win.open");
    g_menu_append (menu, "Open With", "win.open-with");
    g_menu_append (menu, "Quick Look", "win.quick-look");
    g_menu_append (menu, "Tags", "win.tags");
    g_menu_append (menu, "Move to Trash", "win.trash");
    g_menu_append (menu, "Get Info", "win.get-info");
    g_menu_append (menu, "Copy", "win.copy");
    g_menu_append (menu, "Paste", "win.paste");
    self->context_menu = gtk_popover_menu_new_from_model (G_MENU_MODEL (menu));
}

static void
duc_file_view_icons_finalize (GObject *obj)
{
    FileViewIcons *self = DUC_FILE_VIEW_ICONS (obj);
    g_clear_object (&self->model);
    G_OBJECT_CLASS (duc_file_view_icons_parent_class)->finalize (obj);
}

static void
duc_file_view_icons_class_init (FileViewIconsClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_view_icons_finalize;
}

FileViewIcons *
duc_file_view_icons_new (FileModel *model)
{
    FileViewIcons *self = g_object_new (DUC_TYPE_FILE_VIEW_ICONS, NULL);
    duc_file_view_icons_set_model (self, model);
    return self;
}

void
duc_file_view_icons_set_model (FileViewIcons *self, FileModel *model)
{
    g_set_object (&self->model, model);
    GListModel *list_model = model ? G_LIST_MODEL (model) : NULL;
    gtk_single_selection_set_model (self->selection, list_model);
    gtk_grid_view_set_model (self->grid_view,
        GTK_SELECTION_MODEL (self->selection));
}

FileModel *
duc_file_view_icons_get_model (FileViewIcons *self)
{
    return self->model;
}

void
duc_file_view_icons_set_thumbnail_size (FileViewIcons *self, guint size)
{
    self->thumb_size = CLAMP (size, 32, 256);
    gtk_grid_view_set_max_columns (GTK_GRID_VIEW (self->grid_view), 8);
    gtk_grid_view_set_min_columns (GTK_GRID_VIEW (self->grid_view), 2);
}

guint
duc_file_view_icons_get_thumbnail_size (FileViewIcons *self)
{
    return self->thumb_size;
}

GtkSelectionModel *
duc_file_view_icons_get_selection (FileViewIcons *self)
{
    return GTK_SELECTION_MODEL (self->selection);
}

GList *
duc_file_view_icons_get_selected_files (FileViewIcons *self)
{
    GList *files = NULL;
    guint sel = gtk_single_selection_get_selected (self->selection);
    if (sel != GTK_INVALID_LIST_POSITION) {
        GFile *file = g_list_model_get_item (G_LIST_MODEL (self->selection), sel);
        if (file) files = g_list_append (files, file);
    }
    return files;
}
