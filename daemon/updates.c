#include "updates.h"
#include "duc-log.h"
#include <string.h>
#include <gio/gio.h>

struct _DucUpdates {
    GPtrArray *pending;
};

DucUpdates *duc_updates_new(void)
{
    DucUpdates *updates = g_new0(DucUpdates, 1);
    updates->pending = g_ptr_array_new_with_free_func(g_free);
    return updates;
}

void duc_updates_free(DucUpdates *updates)
{
    if (!updates) return;
    g_ptr_array_unref(updates->pending);
    g_free(updates);
}

static void add_update(GPtrArray *arr, const char *id, const char *name, const char *version, const char *source, gboolean is_os)
{
    DucUpdateEntry *e = g_new0(DucUpdateEntry, 1);
    g_strlcpy(e->id, id, sizeof(e->id));
    g_strlcpy(e->name, name, sizeof(e->name));
    g_strlcpy(e->version, version, sizeof(e->version));
    g_strlcpy(e->source, source, sizeof(e->source));
    e->is_os_update = is_os;
    g_ptr_array_add(arr, e);
}

static GPtrArray *check_ostree_updates(GError **error)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);

    g_autofree char *output = NULL;
    if (!g_spawn_command_line_sync("ostree admin status 2>/dev/null", &output, NULL, NULL, error)) {
        duc_debug("ostree not available");
        g_clear_error(error);
        return arr;
    }

    const char *lines = output;
    while (lines && *lines) {
        const char *nl = strchr(lines, '\n');
        g_autofree char *line = NULL;
        if (nl) {
            line = g_strndup(lines, nl - lines);
            lines = nl + 1;
        } else {
            line = g_strdup(lines);
            lines = NULL;
        }

        char *stripped = g_strstrip(line);
        if (strlen(stripped) == 0) continue;

        if (stripped[0] == '*' || stripped[0] == ' ') {
            char *space = strchr(stripped + 1, ' ');
            if (space) {
                g_autofree char *osname = g_strndup(stripped + 1, space - stripped - 1);
                g_autofree char *ver = g_strstrip(g_strdup(space + 1));
                add_update(arr, "ostree", osname, ver, "ostree", TRUE);
            }
        }
    }

    return arr;
}

static GPtrArray *check_flatpak_updates(GError **error)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);

    g_autofree char *output = NULL;
    if (!g_spawn_command_line_sync("flatpak remote-ls --updates 2>/dev/null 2>&1", &output, NULL, NULL, error)) {
        duc_debug("flatpak not available");
        g_clear_error(error);
        return arr;
    }

    char **lines = g_strsplit(output, "\n", 0);
    for (int i = 1; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (strlen(line) == 0) continue;

        char *tab = strchr(line, '\t');
        if (!tab) continue;
        *tab = '\0';
        char *name = line;
        char *rest = tab + 1;

        tab = strchr(rest, '\t');
        if (!tab) continue;
        *tab = '\0';
        char *id = rest;
        char *ver = tab + 1;

        add_update(arr, id, name, ver, "flatpak", FALSE);
    }
    g_strfreev(lines);

    return arr;
}

static GPtrArray *check_flatpak_updates_alt(GError **error)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);

    g_autofree char *output = NULL;
    if (g_spawn_command_line_sync("flatpak update --dry-run 2>/dev/null", &output, NULL, NULL, NULL)) {
        char **lines = g_strsplit(output, "\n", 0);
        for (int i = 0; lines[i]; i++) {
            char *line = g_strstrip(lines[i]);
            if (g_str_has_prefix(line, "    ID:")) {
                const char *id = line + 6;
                g_strstrip((char *)id);
                char *ver = strchr(id, ' ');
                if (ver) {
                    *ver++ = '\0';
                    g_strstrip(ver);
                    add_update(arr, id, id, ver, "flatpak", FALSE);
                } else {
                    add_update(arr, id, id, "?", "flatpak", FALSE);
                }
            }
        }
        g_strfreev(lines);
    }

    return arr;
}

GPtrArray *duc_updates_check(DucUpdates *updates, GError **error)
{
    GPtrArray *combined = g_ptr_array_new_with_free_func(g_free);

    GPtrArray *ostree = check_ostree_updates(error);
    for (uint32_t i = 0; i < ostree->len; i++)
        g_ptr_array_add(combined, g_ptr_array_index(ostree, i));
    g_ptr_array_free(ostree, FALSE);

    GPtrArray *flatpak = check_flatpak_updates_alt(error);
    for (uint32_t i = 0; i < flatpak->len; i++)
        g_ptr_array_add(combined, g_ptr_array_index(flatpak, i));
    g_ptr_array_free(flatpak, FALSE);

    if (updates->pending) g_ptr_array_unref(updates->pending);
    updates->pending = g_ptr_array_new_with_free_func(g_free);
    for (uint32_t i = 0; i < combined->len; i++) {
        DucUpdateEntry *copy = g_new0(DucUpdateEntry, 1);
        memcpy(copy, g_ptr_array_index(combined, i), sizeof(DucUpdateEntry));
        g_ptr_array_add(updates->pending, copy);
    }

    return combined;
}

GPtrArray *duc_updates_list(DucUpdates *updates, GError **error)
{
    if (updates->pending && updates->pending->len > 0) {
        GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
        for (uint32_t i = 0; i < updates->pending->len; i++) {
            DucUpdateEntry *copy = g_new0(DucUpdateEntry, 1);
            memcpy(copy, g_ptr_array_index(updates->pending, i), sizeof(DucUpdateEntry));
            g_ptr_array_add(arr, copy);
        }
        return arr;
    }
    return duc_updates_check(updates, error);
}

gboolean duc_updates_apply(DucUpdates *updates, GPtrArray *selected, GError **error)
{
    gboolean flatpak_needed = FALSE;
    gboolean ostree_needed = FALSE;

    for (uint32_t i = 0; i < selected->len; i++) {
        DucUpdateEntry *e = g_ptr_array_index(selected, i);
        if (e->is_os_update)
            ostree_needed = TRUE;
        else
            flatpak_needed = TRUE;
    }

    if (flatpak_needed) {
        duc_info("Applying flatpak updates...");
        int exit = -1;
        if (!g_spawn_command_line_sync("flatpak update -y --noninteractive 2>&1", NULL, NULL, &exit, error)) {
            duc_error("Flatpak update failed");
            return FALSE;
        }
        if (exit != 0) {
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "flatpak update exited with code %d", exit);
            return FALSE;
        }
    }

    if (ostree_needed) {
        duc_info("Applying ostree updates...");
        int exit = -1;
        if (!g_spawn_command_line_sync("ostree admin upgrade 2>&1", NULL, NULL, &exit, error)) {
            duc_error("ostree upgrade failed");
            return FALSE;
        }
        if (exit != 0) {
            g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "ostree admin upgrade exited with code %d", exit);
            return FALSE;
        }
    }

    g_ptr_array_set_size(updates->pending, 0);
    return TRUE;
}

gboolean duc_updates_rollback(DucUpdates *updates, GError **error)
{
    int exit = -1;
    if (!g_spawn_command_line_sync("ostree admin undeploy 0 2>&1", NULL, NULL, &exit, error)) {
        duc_error("ostree rollback failed");
        return FALSE;
    }
    if (exit != 0) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_FAILED, "ostree rollback exited with code %d", exit);
        return FALSE;
    }
    duc_info("Rollback initiated. Reboot required.");
    return TRUE;
}
