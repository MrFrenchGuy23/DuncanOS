#include "app-tracker.h"
#include "duc-log.h"
#include <string.h>
#include <gio/gio.h>

struct _DucAppTracker {
    GHashTable *apps;
    time_t last_scan;
};

static gboolean parse_desktop_file(const char *filepath, struct duc_ipc_payload_app_entry *entry)
{
    g_autofree char *content = NULL;
    GError *error = NULL;

    if (!g_file_get_contents(filepath, &content, NULL, &error)) {
        duc_debug("Failed to read %s: %s", filepath, error->message);
        g_error_free(error);
        return FALSE;
    }

    gboolean in_desktop = FALSE;
    gboolean no_display = FALSE;
    g_strlcpy(entry->id, "", sizeof(entry->id));
    g_strlcpy(entry->name, "", sizeof(entry->name));
    g_strlcpy(entry->comment, "", sizeof(entry->comment));
    g_strlcpy(entry->exec, "", sizeof(entry->exec));
    g_strlcpy(entry->icon, "", sizeof(entry->icon));
    g_strlcpy(entry->categories, "", sizeof(entry->categories));

    char *filename = g_path_get_basename(filepath);
    char *dot = strrchr(filename, '.');
    if (dot && g_strcmp0(dot, ".desktop") == 0)
        *dot = '\0';
    g_strlcpy(entry->id, filename, sizeof(entry->id));
    g_free(filename);

    char **lines = g_strsplit(content, "\n", 0);
    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (!*line || *line == '#') continue;

        if (g_strcmp0(line, "[Desktop Entry]") == 0) {
            in_desktop = TRUE;
            continue;
        }
        if (*line == '[') {
            in_desktop = FALSE;
            continue;
        }

        if (!in_desktop) continue;

        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = g_strstrip(line);
        char *val = g_strstrip(eq + 1);

        if (g_strcmp0(key, "NoDisplay") == 0 && g_strcmp0(val, "true") == 0)
            no_display = TRUE;
        else if (g_strcmp0(key, "Name") == 0)
            g_strlcpy(entry->name, val, sizeof(entry->name));
        else if (g_strcmp0(key, "Comment") == 0)
            g_strlcpy(entry->comment, val, sizeof(entry->comment));
        else if (g_strcmp0(key, "Exec") == 0)
            g_strlcpy(entry->exec, val, sizeof(entry->exec));
        else if (g_strcmp0(key, "Icon") == 0)
            g_strlcpy(entry->icon, val, sizeof(entry->icon));
        else if (g_strcmp0(key, "Categories") == 0)
            g_strlcpy(entry->categories, val, sizeof(entry->categories));
    }
    g_strfreev(lines);

    if (no_display || strlen(entry->name) == 0)
        return FALSE;

    return TRUE;
}

DucAppTracker *duc_app_tracker_new(void)
{
    DucAppTracker *tracker = g_new0(DucAppTracker, 1);
    tracker->apps = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    return tracker;
}

gboolean duc_app_tracker_rescan(DucAppTracker *tracker)
{
    g_hash_table_remove_all(tracker->apps);

    const char *data_dirs = g_getenv("XDG_DATA_DIRS");
    if (!data_dirs)
        data_dirs = "/usr/local/share:/usr/share";

    g_autofree char *user_dir = g_build_filename(g_get_user_data_dir(), "applications", NULL);
    const char *dirs[] = {user_dir, NULL};
    char **sys_dirs = g_strsplit(data_dirs, ":", 0);

    int n_dirs = 1;
    for (int i = 0; sys_dirs[i]; i++) n_dirs++;

    const char **scan_dirs = g_new0(const char *, n_dirs + 1);
    scan_dirs[0] = user_dir;
    for (int i = 0; sys_dirs[i]; i++) {
        g_autofree char *app_dir = g_build_filename(sys_dirs[i], "applications", NULL);
        scan_dirs[1 + i] = g_strdup(app_dir);
    }
    scan_dirs[n_dirs] = NULL;

    int count = 0;
    for (int d = 0; scan_dirs[d]; d++) {
        GDir *dir = g_dir_open(scan_dirs[d], 0, NULL);
        if (!dir) continue;

        const char *name;
        while ((name = g_dir_read_name(dir)) != NULL) {
            if (!g_str_has_suffix(name, ".desktop")) continue;

            g_autofree char *path = g_build_filename(scan_dirs[d], name, NULL);
            struct duc_ipc_payload_app_entry *entry = g_new0(struct duc_ipc_payload_app_entry, 1);

            if (parse_desktop_file(path, entry)) {
                g_hash_table_insert(tracker->apps, g_strdup(entry->id), entry);
                count++;
            } else {
                g_free(entry);
            }
        }
        g_dir_close(dir);
    }

    g_strfreev(sys_dirs);
    g_free(scan_dirs);

    tracker->last_scan = time(NULL);
    duc_info("Scanned %d desktop entries", count);
    return TRUE;
}

const struct duc_ipc_payload_app_entry *duc_app_tracker_lookup(DucAppTracker *tracker, const char *app_id)
{
    return g_hash_table_lookup(tracker->apps, app_id);
}

GPtrArray *duc_app_tracker_list(DucAppTracker *tracker)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);

    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, tracker->apps);
    while (g_hash_table_iter_next(&iter, &key, &value)) {
        struct duc_ipc_payload_app_entry *src = value;
        struct duc_ipc_payload_app_entry *copy = g_new0(struct duc_ipc_payload_app_entry, 1);
        memcpy(copy, src, sizeof(struct duc_ipc_payload_app_entry));
        g_ptr_array_add(arr, copy);
    }

    return arr;
}

gboolean duc_app_tracker_launch(DucAppTracker *tracker, const char *app_id, GError **error)
{
    struct duc_ipc_payload_app_entry *entry = g_hash_table_lookup(tracker->apps, app_id);
    if (!entry) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Application '%s' not found", app_id);
        return FALSE;
    }

    if (strlen(entry->exec) == 0) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "Application '%s' has no Exec field", app_id);
        return FALSE;
    }

    g_autofree char *expanded = NULL;
    const char *p = entry->exec;
    while (*p) {
        if (*p == '%' && *(p + 1)) {
            switch (*(p + 1)) {
            case 'f': case 'F': case 'u': case 'U':
                p += 2;
                continue;
            case 'i':
                if (strlen(entry->icon) > 0)
                    expanded = g_strdup_printf("%s --icon %s", expanded ? expanded : "", entry->icon);
                p += 2;
                continue;
            case 'c':
                expanded = g_strdup_printf("%s \"%s\"", expanded ? expanded : "", entry->name);
                p += 2;
                continue;
            case 'k':
                p += 2;
                continue;
            default:
                break;
            }
        }
        expanded = g_strdup_printf("%s%c", expanded ? expanded : "", *p);
        p++;
    }

    if (!expanded) expanded = g_strdup(entry->exec);

    g_auto(GStrv) argv = NULL;
    if (!g_shell_parse_argv(expanded, NULL, &argv, error))
        return FALSE;

    return g_spawn_async(NULL, argv, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, error);
}

void duc_app_tracker_free(DucAppTracker *tracker)
{
    if (!tracker) return;
    g_hash_table_unref(tracker->apps);
    g_free(tracker);
}
