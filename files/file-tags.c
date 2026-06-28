#include "file-tags.h"
#include <duncanos.h>
#include <duc-log.h>
#include <json-glib/json-glib.h>
#include <glib/gstdio.h>

#define XATTR_TAG "user.duc.tag"
#define TAGS_JSON "tags.json"

struct _FileTags {
    GObject parent_instance;
    GHashTable *tags;
    char *config_dir;
    char *tags_path;
};

G_DEFINE_TYPE (FileTags, duc_file_tags, G_TYPE_OBJECT)

static void
file_tag_info_free (FileTagInfo *info)
{
    if (!info) return;
    g_free (info->name);
    g_free (info->color);
    if (info->created) g_date_time_unref (info->created);
    g_free (info);
}

static void
duc_file_tags_finalize (GObject *obj)
{
    FileTags *self = DUC_FILE_TAGS (obj);
    g_hash_table_destroy (self->tags);
    g_free (self->config_dir);
    g_free (self->tags_path);
    G_OBJECT_CLASS (duc_file_tags_parent_class)->finalize (obj);
}

static void
duc_file_tags_init (FileTags *self)
{
    const char *config_home = g_get_user_config_dir ();
    self->config_dir = g_build_filename (config_home, "duncanos", NULL);
    self->tags_path = g_build_filename (self->config_dir, TAGS_JSON, NULL);
    self->tags = g_hash_table_new_full (g_str_hash, g_str_equal, g_free,
                                        (GDestroyNotify) file_tag_info_free);
}

static void
duc_file_tags_class_init (FileTagsClass *klass)
{
    GObjectClass *obj_class = G_OBJECT_CLASS (klass);
    obj_class->finalize = duc_file_tags_finalize;
}

FileTags *
duc_file_tags_new (void)
{
    return g_object_new (DUC_TYPE_FILE_TAGS, NULL);
}

gboolean
duc_file_tags_load (FileTags *self, GError **error)
{
    JsonParser *parser;
    JsonNode *root;
    JsonArray *arr;
    guint i;

    g_hash_table_remove_all (self->tags);

    if (!g_file_test (self->tags_path, G_FILE_TEST_EXISTS))
        return TRUE;

    parser = json_parser_new ();
    if (!json_parser_load_from_file (parser, self->tags_path, error))
    {
        g_object_unref (parser);
        return FALSE;
    }

    root = json_parser_get_root (parser);
    if (!root || JSON_NODE_TYPE (root) != JSON_NODE_ARRAY)
    {
        g_object_unref (parser);
        return TRUE;
    }

    arr = json_node_get_array (root);
    for (i = 0; i < json_array_get_length (arr); i++)
    {
        JsonObject *obj = json_array_get_object_element (arr, i);
        FileTagInfo *info = g_new0 (FileTagInfo, 1);
        info->name = g_strdup (json_object_get_string_member (obj, "name"));
        info->color = g_strdup (json_object_get_string_member_with_default (obj, "color", "#888888"));

        const char *created_str = json_object_get_string_member_with_default (obj, "created", NULL);
        if (created_str)
            info->created = g_date_time_new_from_iso8601 (created_str, NULL);

        g_hash_table_insert (self->tags, g_strdup (info->name), info);
    }

    g_object_unref (parser);
    return TRUE;
}

gboolean
duc_file_tags_save (FileTags *self, GError **error)
{
    JsonBuilder *builder;
    JsonGenerator *gen;
    JsonNode *root;
    GList *keys, *l;

    g_mkdir_with_parents (self->config_dir, 0700);

    builder = json_builder_new ();
    json_builder_begin_array (builder);

    keys = g_hash_table_get_keys (self->tags);
    keys = g_list_sort (keys, (GCompareFunc) g_strcmp0);

    for (l = keys; l; l = l->next)
    {
        FileTagInfo *info = g_hash_table_lookup (self->tags, l->data);
        if (!info) continue;

        json_builder_begin_object (builder);
        json_builder_set_member_name (builder, "name");
        json_builder_add_string_value (builder, info->name);
        json_builder_set_member_name (builder, "color");
        json_builder_add_string_value (builder, info->color ? info->color : "#888888");

        if (info->created)
        {
            char *iso = g_date_time_format_iso8601 (info->created);
            json_builder_set_member_name (builder, "created");
            json_builder_add_string_value (builder, iso);
            g_free (iso);
        }

        json_builder_end_object (builder);
    }

    g_list_free (keys);
    json_builder_end_array (builder);
    root = json_builder_get_root (builder);

    gen = json_generator_new ();
    json_generator_set_pretty (gen, TRUE);
    json_generator_set_root (gen, root);

    gboolean ok = json_generator_to_file (gen, self->tags_path, error);

    g_object_unref (gen);
    json_node_free (root);
    g_object_unref (builder);
    return ok;
}

gboolean
duc_file_tags_add (FileTags *self, const char *name, const char *color, GError **error)
{
    if (g_hash_table_contains (self->tags, name))
    {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_EXISTS,
                     "Tag '%s' already exists", name);
        return FALSE;
    }

    FileTagInfo *info = g_new0 (FileTagInfo, 1);
    info->name = g_strdup (name);
    info->color = g_strdup (color ? color : "#888888");
    info->created = g_date_time_new_now_local ();

    g_hash_table_insert (self->tags, g_strdup (name), info);
    return duc_file_tags_save (self, error);
}

gboolean
duc_file_tags_remove (FileTags *self, const char *name, GError **error)
{
    if (!g_hash_table_remove (self->tags, name))
    {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                     "Tag '%s' not found", name);
        return FALSE;
    }
    return duc_file_tags_save (self, error);
}

gboolean
duc_file_tags_rename (FileTags *self, const char *old_name, const char *new_name, GError **error)
{
    FileTagInfo *info = g_hash_table_lookup (self->tags, old_name);
    if (!info)
    {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                     "Tag '%s' not found", old_name);
        return FALSE;
    }

    if (g_hash_table_contains (self->tags, new_name))
    {
        g_set_error (error, G_IO_ERROR, G_IO_ERROR_EXISTS,
                     "Tag '%s' already exists", new_name);
        return FALSE;
    }

    FileTagInfo *copy = g_new0 (FileTagInfo, 1);
    copy->name = g_strdup (new_name);
    copy->color = g_strdup (info->color);
    copy->created = info->created ? g_date_time_ref (info->created) : NULL;

    g_hash_table_remove (self->tags, old_name);
    g_hash_table_insert (self->tags, g_strdup (new_name), copy);

    return duc_file_tags_save (self, error);
}

GPtrArray *
duc_file_tags_list_all (FileTags *self)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func ((GDestroyNotify) file_tag_info_free);
    GList *keys = g_hash_table_get_keys (self->tags);
    keys = g_list_sort (keys, (GCompareFunc) g_strcmp0);

    for (GList *l = keys; l; l = l->next)
    {
        FileTagInfo *orig = g_hash_table_lookup (self->tags, l->data);
        if (!orig) continue;
        FileTagInfo *copy = g_new0 (FileTagInfo, 1);
        copy->name = g_strdup (orig->name);
        copy->color = g_strdup (orig->color);
        if (orig->created) copy->created = g_date_time_ref (orig->created);
        g_ptr_array_add (arr, copy);
    }

    g_list_free (keys);
    return arr;
}

FileTagInfo *
duc_file_tags_lookup (FileTags *self, const char *name)
{
    return g_hash_table_lookup (self->tags, name);
}

gboolean
duc_file_tags_apply_to_file (FileTags *self, GFile *file, const char *tag, gboolean set, GError **error)
{
    GFileInfo *info;
    const char *existing;
    char *new_tags;

    info = g_file_query_info (file,
                              G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME,
                              G_FILE_QUERY_INFO_NONE, NULL, error);
    if (!info) return FALSE;

    existing = g_file_info_get_attribute_string (info, XATTR_TAG);
    if (set)
    {
        if (existing && strstr (existing, tag) != NULL)
        {
            g_object_unref (info);
            return TRUE;
        }
        if (existing)
            new_tags = g_strdup_printf ("%s,%s", existing, tag);
        else
            new_tags = g_strdup (tag);
    }
    else
    {
        if (!existing)
        {
            g_object_unref (info);
            return TRUE;
        }
        GStrv parts = g_strsplit (existing, ",", -1);
        GPtrArray *keep = g_ptr_array_new ();
        for (guint i = 0; parts[i]; i++)
            if (g_strcmp0 (parts[i], tag) != 0 && strlen (parts[i]) > 0)
                g_ptr_array_add (keep, parts[i]);

        if (keep->len > 0)
        {
            GString *joined = g_string_new ("");
            for (guint i = 0; i < keep->len; i++)
            {
                if (i > 0) g_string_append_c (joined, ',');
                g_string_append (joined, (char *) g_ptr_array_index (keep, i));
            }
            new_tags = g_string_free (joined, FALSE);
        }
        else
            new_tags = g_strdup ("");

        g_strfreev (parts);
        g_ptr_array_unref (keep);
    }

    g_file_set_attribute_string (file, XATTR_TAG, new_tags,
                                 G_FILE_QUERY_INFO_NONE, NULL, error);
    g_free (new_tags);
    g_object_unref (info);
    return TRUE;
}

GPtrArray *
duc_file_tags_get_for_file (FileTags *self, GFile *file)
{
    GPtrArray *result = g_ptr_array_new_with_free_func (g_free);
    GFileInfo *info = g_file_query_info (file,
                                         G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME,
                                         G_FILE_QUERY_INFO_NONE, NULL, NULL);
    if (!info) return result;

    const char *tags_str = g_file_info_get_attribute_string (info, XATTR_TAG);
    if (tags_str)
    {
        GStrv parts = g_strsplit (tags_str, ",", -1);
        for (guint i = 0; parts[i]; i++)
            if (strlen (parts[i]) > 0)
                g_ptr_array_add (result, g_strdup (parts[i]));
        g_strfreev (parts);
    }

    g_object_unref (info);
    return result;
}

GPtrArray *
duc_file_tags_query_files (FileTags *self, const char *tag)
{
    GPtrArray *result = g_ptr_array_new_with_free_func (g_object_unref);
    char *search_dir = g_get_home_dir ();
    GFile *home = g_file_new_for_path (search_dir);

    GFileEnumerator *enumerator = g_file_enumerate_children (home,
        G_FILE_ATTRIBUTE_STANDARD_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_EDIT_NAME ","
        G_FILE_ATTRIBUTE_STANDARD_TYPE,
        G_FILE_QUERY_INFO_NONE, NULL, NULL);

    if (enumerator)
    {
        GFileInfo *child;
        while ((child = g_file_enumerator_next_file (enumerator, NULL, NULL)) != NULL)
        {
            const char *tags_str = g_file_info_get_attribute_string (child, XATTR_TAG);
            if (tags_str && strstr (tags_str, tag) != NULL)
            {
                const char *name = g_file_info_get_name (child);
                GFile *child_file = g_file_get_child (home, name);
                g_ptr_array_add (result, child_file);
            }
            g_object_unref (child);
        }
        g_object_unref (enumerator);
    }

    g_object_unref (home);
    return result;
}
