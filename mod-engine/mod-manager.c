#include "mod-manager.h"
#include "duncanos.h"
#include "duc-log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <errno.h>

struct _DucModManager {
    GHashTable *mods;
    char       *config_dir;
    char       *mods_json_path;
    char       *install_base;
};

static DucModType duc_mod_type_from_string(const char *s)
{
    if (!s) return DUC_MOD_TYPE_WIDGET;
    if (g_ascii_strcasecmp(s, "shell") == 0) return DUC_MOD_TYPE_SHELL;
    return DUC_MOD_TYPE_WIDGET;
}

static const char *duc_mod_type_to_string(DucModType t)
{
    switch (t) {
    case DUC_MOD_TYPE_WIDGET: return "widget";
    case DUC_MOD_TYPE_SHELL:  return "shell";
    }
    return "widget";
}

static const char *duc_mod_state_to_string(DucModState s)
{
    switch (s) {
    case DUC_MOD_INACTIVE:  return "inactive";
    case DUC_MOD_ACTIVE:    return "active";
    case DUC_MOD_ERROR:     return "error";
    case DUC_MOD_SUSPENDED: return "suspended";
    }
    return "inactive";
}

static DucModState duc_mod_state_from_string(const char *s)
{
    if (!s) return DUC_MOD_INACTIVE;
    if (strcmp(s, "active") == 0)    return DUC_MOD_ACTIVE;
    if (strcmp(s, "error") == 0)     return DUC_MOD_ERROR;
    if (strcmp(s, "suspended") == 0) return DUC_MOD_SUSPENDED;
    return DUC_MOD_INACTIVE;
}

DucModInfo *duc_mod_info_new(void)
{
    DucModInfo *info = g_new0(DucModInfo, 1);
    info->config = json_node_new(JSON_NODE_OBJECT);
    json_node_set_object(info->config, json_object_new());
    return info;
}

void duc_mod_info_free(DucModInfo *info)
{
    if (!info) return;
    g_free(info->id);
    g_free(info->name);
    g_free(info->description);
    g_free(info->version);
    g_free(info->author);
    g_free(info->install_path);
    g_free(info->config_path);
    if (info->config) json_node_free(info->config);
    g_free(info);
}

static void duc_mod_info_free_wrapper(gpointer data)
{
    duc_mod_info_free((DucModInfo *)data);
}

DucModManager *duc_mod_manager_new(void)
{
    DucModManager *mgr = g_new0(DucModManager, 1);
    mgr->mods = g_hash_table_new_full(g_str_hash, g_str_equal,
                                       g_free, duc_mod_info_free_wrapper);
    return mgr;
}

void duc_mod_manager_free(DucModManager *mgr)
{
    if (!mgr) return;
    g_hash_table_destroy(mgr->mods);
    g_free(mgr->config_dir);
    g_free(mgr->mods_json_path);
    g_free(mgr->install_base);
    g_free(mgr);
}

static gboolean ensure_dir(const char *path)
{
    struct stat st;
    if (stat(path, &st) == 0) {
        if (S_ISDIR(st.st_mode)) return TRUE;
        errno = ENOTDIR;
        return FALSE;
    }
    if (g_mkdir_with_parents(path, 0755) == 0) return TRUE;
    return FALSE;
}

gboolean duc_mod_manager_load(DucModManager *mgr, const char *config_dir)
{
    mgr->config_dir     = g_strdup(config_dir);
    mgr->mods_json_path = g_build_filename(config_dir, "mods.json", NULL);
    mgr->install_base   = g_build_filename(g_get_user_data_dir(),
                                            "duncanos", "mods", NULL);

    if (!ensure_dir(config_dir)) {
        duc_error("Failed to create config directory: %s", config_dir);
        return FALSE;
    }
    if (!ensure_dir(mgr->install_base)) {
        duc_error("Failed to create install base: %s", mgr->install_base);
        return FALSE;
    }

    if (!g_file_test(mgr->mods_json_path, G_FILE_TEST_EXISTS))
        return TRUE;

    gsize len;
    gchar *content;
    if (!g_file_get_contents(mgr->mods_json_path, &content, &len, NULL)) {
        duc_warn("Could not read mods.json, starting empty");
        return TRUE;
    }

    JsonParser *parser = json_parser_new();
    GError *error = NULL;
    if (!json_parser_load_from_data(parser, content, len, &error)) {
        duc_warn("Failed to parse mods.json: %s", error->message);
        g_error_free(error);
        g_object_unref(parser);
        g_free(content);
        return TRUE;
    }

    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root)) {
        g_object_unref(parser);
        g_free(content);
        return TRUE;
    }

    JsonObject *obj = json_node_get_object(root);
    JsonArray *arr = json_object_get_array_member(obj, "mods");
    if (!arr) {
        g_object_unref(parser);
        g_free(content);
        return TRUE;
    }

    for (guint i = 0; i < json_array_get_length(arr); i++) {
        JsonObject *mo = json_array_get_object_element(arr, i);
        DucModInfo *info = duc_mod_info_new();

        info->id           = g_strdup(json_object_get_string_member(mo, "id"));
        info->name         = g_strdup(json_object_get_string_member(mo, "name"));
        info->description  = g_strdup(json_object_get_string_member(mo, "description"));
        info->version      = g_strdup(json_object_get_string_member(mo, "version"));
        info->author       = g_strdup(json_object_get_string_member(mo, "author"));
        info->type         = duc_mod_type_from_string(json_object_get_string_member(mo, "type"));
        info->enabled      = json_object_get_boolean_member(mo, "enabled");
        info->state        = duc_mod_state_from_string(json_object_get_string_member(mo, "state"));
        info->install_path = g_strdup(json_object_get_string_member(mo, "install_path"));
        info->config_path  = g_strdup(json_object_get_string_member(mo, "config_path"));

        if (info->id && info->name)
            g_hash_table_insert(mgr->mods, g_strdup(info->id), info);
        else
            duc_mod_info_free(info);
    }

    g_object_unref(parser);
    g_free(content);
    duc_info("Loaded %d mods from %s", g_hash_table_size(mgr->mods),
             mgr->mods_json_path);
    return TRUE;
}

gboolean duc_mod_manager_save(DucModManager *mgr)
{
    JsonBuilder *builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "mods");
    json_builder_begin_array(builder);

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, mgr->mods);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        DucModInfo *info = (DucModInfo *)value;

        json_builder_begin_object(builder);
        json_builder_set_member_name(builder, "id");
        json_builder_add_string_value(builder, info->id);
        json_builder_set_member_name(builder, "name");
        json_builder_add_string_value(builder, info->name);
        json_builder_set_member_name(builder, "description");
        json_builder_add_string_value(builder, info->description ? info->description : "");
        json_builder_set_member_name(builder, "version");
        json_builder_add_string_value(builder, info->version ? info->version : "");
        json_builder_set_member_name(builder, "author");
        json_builder_add_string_value(builder, info->author ? info->author : "");
        json_builder_set_member_name(builder, "type");
        json_builder_add_string_value(builder, duc_mod_type_to_string(info->type));
        json_builder_set_member_name(builder, "enabled");
        json_builder_add_boolean_value(builder, info->enabled);
        json_builder_set_member_name(builder, "state");
        json_builder_add_string_value(builder, duc_mod_state_to_string(info->state));
        json_builder_set_member_name(builder, "install_path");
        json_builder_add_string_value(builder, info->install_path ? info->install_path : "");
        json_builder_set_member_name(builder, "config_path");
        json_builder_add_string_value(builder, info->config_path ? info->config_path : "");
        json_builder_end_object(builder);
    }

    json_builder_end_array(builder);
    json_builder_end_object(builder);

    JsonNode *root = json_builder_get_root(builder);
    JsonGenerator *gen = json_generator_new();
    json_generator_set_pretty(gen, TRUE);
    json_generator_set_root(gen, root);

    gsize len;
    gchar *json_str = json_generator_to_data(gen, &len);
    if (!json_str) {
        duc_error("Failed to serialize mods.json");
        g_object_unref(gen);
        json_node_free(root);
        g_object_unref(builder);
        return FALSE;
    }

    gboolean ok = g_file_set_contents(mgr->mods_json_path, json_str, len, NULL);
    g_free(json_str);
    g_object_unref(gen);
    json_node_free(root);
    g_object_unref(builder);

    if (ok)
        duc_debug("Saved %d mods to %s", g_hash_table_size(mgr->mods),
                  mgr->mods_json_path);
    else
        duc_error("Failed to write %s", mgr->mods_json_path);

    return ok;
}

gboolean duc_mod_manager_install(DucModManager *mgr, const char *path)
{
    if (!g_file_test(path, G_FILE_TEST_EXISTS)) {
        duc_error("Mod file not found: %s", path);
        return FALSE;
    }

    char manifest_path[4096];
    g_snprintf(manifest_path, sizeof(manifest_path),
               "/tmp/duc-mod-manifest-XXXXXX");
    int fd = mkstemp(manifest_path);
    if (fd < 0) {
        duc_error("Failed to create temp file for manifest");
        return FALSE;
    }
    close(fd);

    char cmd[8192];
    g_snprintf(cmd, sizeof(cmd),
               "unzip -p \"%s\" manifest.json > \"%s\" 2>/dev/null",
               path, manifest_path);

    int ret = system(cmd);
    if (ret != 0) {
        g_snprintf(cmd, sizeof(cmd),
                   "unzip -p \"%s\" manifest.yaml > \"%s\" 2>/dev/null",
                   path, manifest_path);
        ret = system(cmd);
    }

    if (ret != 0 || !g_file_test(manifest_path, G_FILE_TEST_EXISTS)) {
        duc_error("Invalid .ducwidget: no manifest.json or manifest.yaml found in %s", path);
        unlink(manifest_path);
        return FALSE;
    }

    gsize len;
    gchar *manifest_raw;
    if (!g_file_get_contents(manifest_path, &manifest_raw, &len, NULL)) {
        unlink(manifest_path);
        return FALSE;
    }
    unlink(manifest_path);

    JsonParser *parser = json_parser_new();
    GError *error = NULL;
    if (!json_parser_load_from_data(parser, manifest_raw, len, &error)) {
        duc_error("Failed to parse manifest: %s", error->message);
        g_error_free(error);
        g_free(manifest_raw);
        g_object_unref(parser);
        return FALSE;
    }
    g_free(manifest_raw);

    JsonNode *root = json_parser_get_root(parser);
    if (!root || !JSON_NODE_HOLDS_OBJECT(root)) {
        g_object_unref(parser);
        return FALSE;
    }

    JsonObject *mo = json_node_get_object(root);
    const char *id   = json_object_get_string_member(mo, "id");
    const char *name = json_object_get_string_member(mo, "name");

    if (!id || !name) {
        duc_error("Manifest missing required 'id' or 'name'");
        g_object_unref(parser);
        return FALSE;
    }

    if (g_hash_table_contains(mgr->mods, id)) {
        duc_error("Mod already installed: %s", id);
        g_object_unref(parser);
        return FALSE;
    }

    DucModInfo *info = duc_mod_info_new();
    info->id          = g_strdup(id);
    info->name        = g_strdup(name);
    info->description = g_strdup(json_object_get_string_member(mo, "description"));
    info->version     = g_strdup(json_object_get_string_member(mo, "version"));
    info->author      = g_strdup(json_object_get_string_member(mo, "author"));
    info->type        = duc_mod_type_from_string(json_object_get_string_member(mo, "type"));
    info->enabled     = FALSE;
    info->state       = DUC_MOD_INACTIVE;

    info->install_path = g_build_filename(mgr->install_base, id, NULL);
    info->config_path  = g_strdup_printf("%s/%s.json", mgr->config_dir, id);

    if (!ensure_dir(info->install_path)) {
        duc_error("Failed to create install directory: %s", info->install_path);
        duc_mod_info_free(info);
        g_object_unref(parser);
        return FALSE;
    }

    g_snprintf(cmd, sizeof(cmd),
               "unzip -o \"%s\" -d \"%s\" 2>/dev/null", path, info->install_path);
    ret = system(cmd);
    if (ret != 0) {
        duc_error("Failed to extract mod to %s", info->install_path);
        duc_mod_info_free(info);
        g_object_unref(parser);
        return FALSE;
    }

    g_hash_table_insert(mgr->mods, g_strdup(info->id), info);
    duc_mod_manager_save(mgr);

    duc_info("Installed mod: %s (%s)", info->name, info->id);
    g_object_unref(parser);
    return TRUE;
}

gboolean duc_mod_manager_remove(DucModManager *mgr, const char *id)
{
    DucModInfo *info = duc_mod_manager_get(mgr, id);
    if (!info) {
        duc_error("Mod not found: %s", id);
        return FALSE;
    }

    if (info->install_path) {
        char cmd[4096];
        g_snprintf(cmd, sizeof(cmd), "rm -rf \"%s\"", info->install_path);
        system(cmd);
    }

    if (info->config_path && g_file_test(info->config_path, G_FILE_TEST_EXISTS))
        unlink(info->config_path);

    g_hash_table_remove(mgr->mods, id);
    duc_mod_manager_save(mgr);
    duc_info("Removed mod: %s", id);
    return TRUE;
}

gboolean duc_mod_manager_enable(DucModManager *mgr, const char *id)
{
    DucModInfo *info = duc_mod_manager_get(mgr, id);
    if (!info) return FALSE;
    info->enabled = TRUE;
    info->state   = DUC_MOD_ACTIVE;
    duc_mod_manager_save(mgr);
    duc_info("Enabled mod: %s", id);
    return TRUE;
}

gboolean duc_mod_manager_disable(DucModManager *mgr, const char *id)
{
    DucModInfo *info = duc_mod_manager_get(mgr, id);
    if (!info) return FALSE;
    info->enabled = FALSE;
    info->state   = DUC_MOD_INACTIVE;
    duc_mod_manager_save(mgr);
    duc_info("Disabled mod: %s", id);
    return TRUE;
}

DucModInfo *duc_mod_manager_get(DucModManager *mgr, const char *id)
{
    return (DucModInfo *)g_hash_table_lookup(mgr->mods, id);
}

GSList *duc_mod_manager_list(DucModManager *mgr)
{
    GSList *list = NULL;
    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, mgr->mods);
    while (g_hash_table_iter_next(&iter, &key, &value))
        list = g_slist_prepend(list, value);
    return g_slist_reverse(list);
}
