#define _GNU_SOURCE
#include "trash.h"
#include "duc-log.h"
#include <string.h>
#include <time.h>
#include <gio/gio.h>
#include <sys/stat.h>

struct _DucTrash {
    char *trash_dir;
    char *files_dir;
    char *info_dir;
};

static gboolean ensure_dir(const char *path)
{
    return g_mkdir_with_parents(path, 0700) == 0;
}

DucTrash *duc_trash_new(void)
{
    DucTrash *trash = g_new0(DucTrash, 1);
    trash->trash_dir = g_build_filename(g_get_user_data_dir(), "Trash", NULL);
    trash->files_dir = g_build_filename(trash->trash_dir, "files", NULL);
    trash->info_dir = g_build_filename(trash->trash_dir, "info", NULL);
    ensure_dir(trash->files_dir);
    ensure_dir(trash->info_dir);
    return trash;
}

void duc_trash_free(DucTrash *trash)
{
    if (!trash) return;
    g_free(trash->trash_dir);
    g_free(trash->files_dir);
    g_free(trash->info_dir);
    g_free(trash);
}

static gboolean parse_trashinfo(const char *infopath, DucTrashEntry *entry)
{
    g_autofree char *content = NULL;
    GError *error = NULL;

    if (!g_file_get_contents(infopath, &content, NULL, &error)) {
        duc_debug("Failed to read trashinfo: %s", error->message);
        g_error_free(error);
        return FALSE;
    }

    g_strlcpy(entry->trash_path, infopath, sizeof(entry->trash_path));

    gboolean in_info = FALSE;
    char **lines = g_strsplit(content, "\n", 0);
    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (strcmp(line, "[Trash Info]") == 0) {
            in_info = TRUE;
            continue;
        }
        if (*line == '[') {
            in_info = FALSE;
            continue;
        }
        if (!in_info) continue;

        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = '\0';
        char *key = g_strstrip(line);
        char *val = g_strstrip(eq + 1);

        if (strcmp(key, "Path") == 0) {
            g_strlcpy(entry->original_path, val, sizeof(entry->original_path));
        } else if (strcmp(key, "DeletionDate") == 0) {
            struct tm tm = {0};
            if (strptime(val, "%Y-%m-%dT%H:%M:%S", &tm))
                entry->deleted_at = (int64_t)mktime(&tm);
        }
    }
    g_strfreev(lines);

    const char *basename = g_path_get_basename(infopath);
    g_strlcpy(entry->name, basename, sizeof(entry->name));

    char *dot = strrchr(entry->name, '.');
    if (dot && g_strcmp0(dot, ".trashinfo") == 0) {
        *dot = '\0';

        g_autofree char *filepath = g_build_filename(g_path_get_dirname(infopath), "..", "files", entry->name, NULL);
        struct stat st;
        if (stat(filepath, &st) == 0) {
            entry->size = st.st_size;
            entry->is_dir = S_ISDIR(st.st_mode);
        }
    }

    return TRUE;
}

GPtrArray *duc_trash_list(DucTrash *trash, GError **error)
{
    GPtrArray *entries = g_ptr_array_new_with_free_func(g_free);

    GDir *dir = g_dir_open(trash->info_dir, 0, NULL);
    if (!dir) return entries;

    const char *name;
    while ((name = g_dir_read_name(dir)) != NULL) {
        if (!g_str_has_suffix(name, ".trashinfo")) continue;

        g_autofree char *infopath = g_build_filename(trash->info_dir, name, NULL);
        DucTrashEntry *entry = g_new0(DucTrashEntry, 1);

        if (parse_trashinfo(infopath, entry)) {
            g_ptr_array_add(entries, entry);
        } else {
            g_free(entry);
        }
    }

    g_dir_close(dir);
    return entries;
}

gboolean duc_trash_restore(DucTrash *trash, const char *trash_path, GError **error)
{
    DucTrashEntry entry;
    memset(&entry, 0, sizeof(entry));

    if (!parse_trashinfo(trash_path, &entry)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Invalid trashinfo: %s", trash_path);
        return FALSE;
    }

    if (strlen(entry.original_path) == 0) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_INVALID_DATA, "No original path in %s", trash_path);
        return FALSE;
    }

    g_autofree char *files_dir = g_build_filename(trash->trash_dir, "files", NULL);
    g_autofree char *src = g_build_filename(files_dir, entry.name, NULL);

    g_autofree char *orig_dir = g_path_get_dirname(entry.original_path);
    g_mkdir_with_parents(orig_dir, 0755);

    if (rename(src, entry.original_path) != 0) {
        if (!g_file_test(orig_dir, G_FILE_TEST_IS_DIR)) {
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Parent directory does not exist: %s", orig_dir);
            return FALSE;
        }
        if (!g_file_test(src, G_FILE_TEST_EXISTS)) {
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Trashed file not found: %s", src);
            return FALSE;
        }
        return FALSE;
    }

    unlink(trash_path);
    return TRUE;
}

gboolean duc_trash_empty(DucTrash *trash, GError **error)
{
    GDir *dir = g_dir_open(trash->info_dir, 0, NULL);
    if (dir) {
        const char *name;
        while ((name = g_dir_read_name(dir)) != NULL) {
            g_autofree char *path = g_build_filename(trash->info_dir, name, NULL);
            unlink(path);
        }
        g_dir_close(dir);
    }

    dir = g_dir_open(trash->files_dir, 0, NULL);
    if (dir) {
        const char *name;
        while ((name = g_dir_read_name(dir)) != NULL) {
            g_autofree char *path = g_build_filename(trash->files_dir, name, NULL);
            if (g_file_test(path, G_FILE_TEST_IS_DIR)) {
                continue;
            } else {
                unlink(path);
            }
        }
        g_dir_close(dir);
    }

    return TRUE;
}

gboolean duc_trash_delete(DucTrash *trash, const char *trash_path, GError **error)
{
    DucTrashEntry entry;
    memset(&entry, 0, sizeof(entry));

    if (!parse_trashinfo(trash_path, &entry)) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Invalid trashinfo: %s", trash_path);
        return FALSE;
    }

    g_autofree char *filepath = g_build_filename(trash->files_dir, entry.name, NULL);

    if (entry.is_dir) {
        g_autoptr(GError) err = NULL;
        if (!g_file_test(filepath, G_FILE_TEST_IS_DIR)) {
        }
    }

    if (g_file_test(filepath, G_FILE_TEST_IS_DIR)) {
        g_autofree char *cmd = g_strdup_printf("rm -rf \"%s\"", filepath);
        g_spawn_command_line_sync(cmd, NULL, NULL, NULL, NULL);
    } else {
        unlink(filepath);
    }

    unlink(trash_path);
    return TRUE;
}
