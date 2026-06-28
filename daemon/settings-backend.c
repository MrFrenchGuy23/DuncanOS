#include "settings-backend.h"
#include "duc-log.h"
#include <string.h>

#define DUC_SETTINGS_DBUS_PATH "/os/duncan/Settings"
#define DUC_SETTINGS_DBUS_IFACE "os.duncan.Settings"

struct _DucSettingsBackend {
    GDBusConnection *session_bus;
    GHashTable *entries;
    char *filepath;
    gboolean dirty;
};

static gboolean validate_type(const char *value, DucSettingsType type)
{
    if (!value) return FALSE;

    switch (type) {
    case DUC_SETTINGS_TYPE_INT: {
        char *end;
        long val = strtol(value, &end, 10);
        (void)val;
        return *end == '\0';
    }
    case DUC_SETTINGS_TYPE_FLOAT: {
        char *end;
        double val = strtod(value, &end);
        (void)val;
        return *end == '\0';
    }
    case DUC_SETTINGS_TYPE_BOOL:
        return strcmp(value, "true") == 0 || strcmp(value, "false") == 0;
    case DUC_SETTINGS_TYPE_STRING:
        return TRUE;
    case DUC_SETTINGS_TYPE_COLOR:
        return value[0] == '#';
    case DUC_SETTINGS_TYPE_ARRAY:
        return value[0] == '[' && value[strlen(value) - 1] == ']';
    default:
        return FALSE;
    }
}

static const char *type_name(DucSettingsType type)
{
    switch (type) {
    case DUC_SETTINGS_TYPE_INT: return "int";
    case DUC_SETTINGS_TYPE_FLOAT: return "float";
    case DUC_SETTINGS_TYPE_STRING: return "string";
    case DUC_SETTINGS_TYPE_BOOL: return "bool";
    case DUC_SETTINGS_TYPE_COLOR: return "color";
    case DUC_SETTINGS_TYPE_ARRAY: return "array";
    default: return "unknown";
    }
}

static DucSettingsType type_from_name(const char *name)
{
    if (g_strcmp0(name, "int") == 0) return DUC_SETTINGS_TYPE_INT;
    if (g_strcmp0(name, "float") == 0) return DUC_SETTINGS_TYPE_FLOAT;
    if (g_strcmp0(name, "string") == 0) return DUC_SETTINGS_TYPE_STRING;
    if (g_strcmp0(name, "bool") == 0) return DUC_SETTINGS_TYPE_BOOL;
    if (g_strcmp0(name, "color") == 0) return DUC_SETTINGS_TYPE_COLOR;
    if (g_strcmp0(name, "array") == 0) return DUC_SETTINGS_TYPE_ARRAY;
    return DUC_SETTINGS_TYPE_STRING;
}

static void emit_change_signal(DucSettingsBackend *sb, const char *key, const char *value, DucSettingsType type)
{
    if (!sb->session_bus) return;

    GVariant *val = g_variant_new("(ssi)", key, value, (gint32)type);
    GError *error = NULL;
    g_dbus_connection_emit_signal(sb->session_bus, NULL, DUC_SETTINGS_DBUS_PATH,
                                   DUC_SETTINGS_DBUS_IFACE, "SettingChanged",
                                   val, &error);
    if (error) {
        duc_debug("DBus signal error: %s", error->message);
        g_error_free(error);
    }
}

DucSettingsBackend *duc_settings_backend_new(GDBusConnection *session_bus)
{
    DucSettingsBackend *sb = g_new0(DucSettingsBackend, 1);
    sb->session_bus = session_bus;
    sb->entries = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    sb->dirty = FALSE;
    return sb;
}

gboolean duc_settings_backend_load(DucSettingsBackend *sb, const char *filepath)
{
    sb->filepath = g_strdup(filepath);
    GError *error = NULL;

    g_hash_table_remove_all(sb->entries);

    JsonParser *parser = json_parser_new();
    if (!json_parser_load_from_file(parser, filepath, &error)) {
        duc_debug("No settings file yet: %s", filepath);
        g_object_unref(parser);
        g_clear_error(&error);
        return TRUE;
    }

    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root)) {
        g_object_unref(parser);
        return TRUE;
    }

    JsonObject *obj = json_node_get_object(root);
    JsonObjectIter iter;
    const char *key;
    JsonNode *val;

    json_object_iter_init(&iter, obj);
    while (json_object_iter_next(&iter, &key, &val)) {
        if (!JSON_NODE_HOLDS_OBJECT(val)) continue;
        JsonObject *entry = json_node_get_object(val);
        const char *v = json_object_get_string_member_with_default(entry, "value", "");
        if (v == NULL) continue;
        DucSettingsType t = type_from_name(json_object_get_string_member_with_default(entry, "type", "string"));

        DucSettingsEntry *e = g_new0(DucSettingsEntry, 1);
        g_strlcpy(e->key, key, sizeof(e->key));
        g_strlcpy(e->value, v, sizeof(e->value));
        e->type = t;
        g_hash_table_insert(sb->entries, g_strdup(key), e);
    }

    g_object_unref(parser);
    duc_info("Loaded %u settings from %s", g_hash_table_size(sb->entries), filepath);
    return TRUE;
}

gboolean duc_settings_backend_save(DucSettingsBackend *sb)
{
    if (!sb->filepath || !sb->dirty) return TRUE;

    g_autoptr(JsonBuilder) builder = json_builder_new();
    json_builder_begin_object(builder);

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, sb->entries);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        DucSettingsEntry *e = value;
        json_builder_set_member_name(builder, e->key);
        json_builder_begin_object(builder);
        json_builder_set_member_name(builder, "value");
        json_builder_add_string_value(builder, e->value);
        json_builder_set_member_name(builder, "type");
        json_builder_add_string_value(builder, type_name(e->type));
        json_builder_end_object(builder);
    }

    json_builder_end_object(builder);
    JsonNode *root = json_builder_get_root(builder);
    gchar *json = json_to_string(root, TRUE);
    json_node_unref(root);

    GError *error = NULL;
    char *dir = g_path_get_dirname(sb->filepath);
    g_mkdir_with_parents(dir, 0755);
    g_free(dir);

    if (!g_file_set_contents(sb->filepath, json, -1, &error)) {
        duc_error("Failed to save settings: %s", error->message);
        g_error_free(error);
        g_free(json);
        return FALSE;
    }

    g_free(json);
    sb->dirty = FALSE;
    duc_debug("Settings saved to %s", sb->filepath);
    return TRUE;
}

void duc_settings_backend_free(DucSettingsBackend *sb)
{
    if (!sb) return;
    duc_settings_backend_save(sb);
    g_hash_table_unref(sb->entries);
    g_free(sb->filepath);
    g_free(sb);
}

gboolean duc_settings_backend_set(DucSettingsBackend *sb, const char *key, const char *value, DucSettingsType type)
{
    if (!key || !value) return FALSE;

    if (!validate_type(value, type)) {
        duc_warn("Invalid value '%s' for type %s", value, type_name(type));
        return FALSE;
    }

    DucSettingsEntry *e = g_hash_table_lookup(sb->entries, key);
    if (!e) {
        e = g_new0(DucSettingsEntry, 1);
        g_strlcpy(e->key, key, sizeof(e->key));
        g_hash_table_insert(sb->entries, g_strdup(key), e);
    }

    g_strlcpy(e->value, value, sizeof(e->value));
    e->type = type;
    sb->dirty = TRUE;

    emit_change_signal(sb, key, value, type);
    return TRUE;
}

const DucSettingsEntry *duc_settings_backend_get(DucSettingsBackend *sb, const char *key)
{
    return g_hash_table_lookup(sb->entries, key);
}

GPtrArray *duc_settings_backend_list(DucSettingsBackend *sb)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, sb->entries);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        DucSettingsEntry *src = value;
        DucSettingsEntry *copy = g_new0(DucSettingsEntry, 1);
        memcpy(copy, src, sizeof(DucSettingsEntry));
        g_ptr_array_add(arr, copy);
    }

    return arr;
}

gboolean duc_settings_backend_reset(DucSettingsBackend *sb, const char *key)
{
    gboolean found = g_hash_table_remove(sb->entries, key);
    if (found) {
        sb->dirty = TRUE;
        emit_change_signal(sb, key, "", DUC_SETTINGS_TYPE_STRING);
    }
    return found;
}

void duc_settings_backend_reset_all(DucSettingsBackend *sb)
{
    g_hash_table_remove_all(sb->entries);
    sb->dirty = TRUE;
    emit_change_signal(sb, "*", "", DUC_SETTINGS_TYPE_STRING);
}
