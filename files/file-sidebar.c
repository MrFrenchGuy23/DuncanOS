#include "file-sidebar.h"
#include <duncanos.h>
#include <duc-log.h>
#include <duc-ipc.h>

struct _FileSidebar {
    GtkWidget parent_instance;
    GtkListView *list_view;
    GListStore *store;
    GtkStringList *section_store;
    FileTags *tags;
};

typedef enum {
    SECTION_FAVORITES,
    SECTION_TAGS,
    SECTION_LOCATIONS,
    SECTION_DEVICES,
} SidebarSection;

typedef struct {
    SidebarSection section;
    char *name;
    char *path;
    char *icon_name;
    char *tag_color;
    gboolean is_device;
} SidebarItem;

G_DEFINE_TYPE (FileSidebar, duc_file_sidebar, GTK_TYPE_WIDGET)

static void
sidebar_item_free (SidebarItem *item)
{
    g_free (item->name);
    g_free (item->path);
    g_free (item->icon_name);
    g_free (item->tag_color);
    g_free (item);
}

static SidebarItem *
sidebar_item_new (SidebarSection section, const char *name, const char *path,
                  const char *icon, const char *tag_color)
{
    SidebarItem *item = g_new0 (SidebarItem, 1);
    item->section = section;
    item->name = g_strdup (name);
    item->path = g_strdup (path);
    item->icon_name = g_strdup (icon);
    item->tag_color = g_strdup (tag_color);
    return item;
}

static void
append_favorites (FileSidebar *self)
{
    GListStore *store = DUC_FILE_SIDEBAR (self)->store;

    const char *home = g_get_home_dir ();
    typedef struct { const char *name; const char *subdir; const char *icon; } Favorite;
    Favorite favs[] = {
        {"Desktop", "Desktop", "user-desktop"},
        {"Downloads", "Downloads", "folder-download"},
        {"Documents", "Documents", "folder-documents"},
        {"Pictures", "Pictures", "folder-pictures"},
        {"Music", "Music", "folder-music"},
        {"Videos", "Videos", "folder-videos"},
    };

    for (guint i = 0; i < G_N_ELEMENTS (favs); i++)
    {
        char *full = g_build_filename (home, favs[i].subdir, NULL);
        SidebarItem *item = sidebar_item_new (SECTION_FAVORITES,
            favs[i].name, full, favs[i].icon, NULL);
        g_list_store_append (store, item);
        g_free (full);
    }
}

static void
append_locations (FileSidebar *self)
{
    GListStore *store = DUC_FILE_SIDEBAR (self)->store;

    SidebarItem *home = sidebar_item_new (SECTION_LOCATIONS, "Home",
        g_get_home_dir (), "user-home", NULL);
    g_list_store_append (store, home);

    SidebarItem *pc = sidebar_item_new (SECTION_LOCATIONS, "This PC",
        "/", "computer", NULL);
    g_list_store_append (store, pc);

    SidebarItem *net = sidebar_item_new (SECTION_LOCATIONS, "Network",
        "network://", "network-workgroup", NULL);
    g_list_store_append (store, net);

    SidebarItem *trash = sidebar_item_new (SECTION_LOCATIONS, "Trash",
        "trash://", "user-trash", NULL);
    g_list_store_append (store, trash);
}

static void
rebuild_tags (FileSidebar *self)
{
    GListStore *store = DUC_FILE_SIDEBAR (self)->store;

    if (self->tags)
    {
        GPtrArray *tag_list = duc_file_tags_list_all (self->tags);
        for (guint i = 0; i < tag_list->len; i++)
        {
            FileTagInfo *tag = g_ptr_array_index (tag_list, i);
            SidebarItem *item = sidebar_item_new (SECTION_TAGS,
                tag->name, NULL, NULL, tag->color);
            g_list_store_append (store, item);
        }
        g_ptr_array_unref (tag_list);
    }
}

static void
setup_list_item (GtkListItemFactory *factory, GtkListItem *list_item,
                 gpointer user_data)
{
    GtkWidget *box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *icon = gtk_image_new ();
    GtkWidget *label = gtk_label_new ("");
    gtk_widget_set_halign (label, GTK_ALIGN_START);
    gtk_widget_set_hexpand (label, TRUE);

    gtk_box_append (GTK_BOX (box), icon);
    gtk_box_append (GTK_BOX (box), label);

    g_object_set_data (G_OBJECT (list_item), "sidebar-icon", icon);
    g_object_set_data (G_OBJECT (list_item), "sidebar-label", label);

    gtk_list_item_set_child (list_item, box);
}

static void
bind_list_item (GtkListItemFactory *factory, GtkListItem *list_item,
                gpointer user_data)
{
    SidebarItem *item = gtk_list_item_get_item (list_item);
    if (!item) return;

    GtkWidget *label = g_object_get_data (G_OBJECT (list_item), "sidebar-label");
    GtkWidget *icon = g_object_get_data (G_OBJECT (list_item), "sidebar-icon");

    gtk_label_set_text (GTK_LABEL (label), item->name);

    if (item->icon_name)
        gtk_image_set_from_icon_name (GTK_IMAGE (icon), item->icon_name);
    else if (item->tag_color)
    {
        GdkRGBA color;
        gdk_rgba_parse (&color, item->tag_color);
        GtkWidget *dot = gtk_image_new ();
        (void)dot;
    }
}

static void
duc_file_sidebar_init (FileSidebar *self)
{
    FileSidebar *real = (FileSidebar *) self;
    real->store = g_list_store_new (G_TYPE_OBJECT);
    real->tags = NULL;

    GtkWidget *scrolled = gtk_scrolled_window_new ();
    gtk_scrolled_window_set_policy (GTK_SCROLLED_WINDOW (scrolled),
                                     GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_parent (scrolled, GTK_WIDGET (self));

    GtkListItemFactory *factory = gtk_signal_list_item_factory_new ();
    g_signal_connect (factory, "setup", G_CALLBACK (setup_list_item), NULL);
    g_signal_connect (factory, "bind", G_CALLBACK (bind_list_item), NULL);

    GtkSingleSelection *sel = gtk_single_selection_new (G_LIST_MODEL (real->store));
    real->list_view = GTK_LIST_VIEW (gtk_list_view_new (GTK_SELECTION_MODEL (sel), factory));
    gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (scrolled),
                                    GTK_WIDGET (real->list_view));

    append_favorites (self);
    append_locations (self);
}

static void
duc_file_sidebar_finalize (GObject *obj)
{
    FileSidebar *real = DUC_FILE_SIDEBAR (obj);
    g_object_unref (real->store);
    G_OBJECT_CLASS (duc_file_sidebar_parent_class)->finalize (obj);
}

static void
duc_file_sidebar_class_init (FileSidebarClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_sidebar_finalize;
}

FileSidebar *
duc_file_sidebar_new (FileTags *tags)
{
    FileSidebar *self = g_object_new (DUC_TYPE_FILE_SIDEBAR, NULL);
    duc_file_sidebar_set_tags (self, tags);
    return self;
}

void
duc_file_sidebar_set_tags (FileSidebar *self, FileTags *tags)
{
    FileSidebar *real = (FileSidebar *) self;

    GListStore *new_store = g_list_store_new (G_TYPE_OBJECT);
    real->tags = tags;

    append_favorites (self);

    if (tags)
    {
        GPtrArray *tag_list = duc_file_tags_list_all (tags);
        for (guint i = 0; i < tag_list->len; i++)
        {
            FileTagInfo *tag = g_ptr_array_index (tag_list, i);
            SidebarItem *item = sidebar_item_new (SECTION_TAGS,
                tag->name, NULL, NULL, tag->color);
            g_list_store_append (new_store, item);
        }
        g_ptr_array_unref (tag_list);
    }

    append_locations (self);

    g_object_unref (real->store);
    real->store = new_store;
}

void
duc_file_sidebar_add_device (FileSidebar *self, const char *name,
                              const char *path, const char *icon)
{
    FileSidebar *real = (FileSidebar *) self;
    SidebarItem *item = sidebar_item_new (SECTION_DEVICES, name, path, icon, NULL);
    item->is_device = TRUE;
    g_list_store_append (real->store, item);
}

void
duc_file_sidebar_remove_device (FileSidebar *self, const char *path)
{
    FileSidebar *real = (FileSidebar *) self;
    for (guint i = 0; i < g_list_model_get_n_items (G_LIST_MODEL (real->store)); i++)
    {
        SidebarItem *item = g_list_model_get_item (G_LIST_MODEL (real->store), i);
        if (item->is_device && g_strcmp0 (item->path, path) == 0)
        {
            g_list_store_remove (real->store, i);
            return;
        }
    }
}

void
duc_file_sidebar_clear_devices (FileSidebar *self)
{
    FileSidebar *real = (FileSidebar *) self;
    for (gint i = (gint) g_list_model_get_n_items (G_LIST_MODEL (real->store)) - 1; i >= 0; i--)
    {
        SidebarItem *item = g_list_model_get_item (G_LIST_MODEL (real->store), i);
        if (item->is_device)
            g_list_store_remove (real->store, i);
    }
}
