#include "flatpak-backend.h"
#include <duc-log.h>
#include <string.h>
#include <stdlib.h>

static gboolean run_flatpak_sync(const char * const *argv,
                                 char **output, GError **error)
{
    int exit_status = 0;
    g_autofree char *stdout_buf = NULL;
    g_autofree char *stderr_buf = NULL;

    if (!g_spawn_sync(NULL, (char **)argv, NULL,
                      G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL,
                      NULL, NULL, &stdout_buf, NULL, &exit_status, error))
        return FALSE;

    if (!g_spawn_check_wait_status(exit_status, error)) {
        if (stderr_buf && *stderr_buf) {
            g_autofree char *msg = g_strstrip(g_strdup(stderr_buf));
            if (*msg)
                g_set_error(error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
                           "%s", msg);
        }
        return FALSE;
    }

    if (output)
        *output = g_steal_pointer(&stdout_buf);
    return TRUE;
}

static gboolean run_flatpak_with_progress(const char * const *argv,
                                          FlatpakProgressCallback cb,
                                          gpointer user_data,
                                          GCancellable *cancellable,
                                          GError **error)
{
    GSubprocessLauncher *launcher;
    GSubprocess *proc;
    GInputStream *stderr_stream;
    GDataInputStream *data_stream;
    char *line;
    gsize len;
    gboolean ret = FALSE;

    launcher = g_subprocess_launcher_new(
        G_SUBPROCESS_FLAGS_STDERR_PIPE | G_SUBPROCESS_FLAGS_STDOUT_SILENCE);

    proc = g_subprocess_launcher_spawnv(launcher, argv, error);
    g_object_unref(launcher);
    if (!proc)
        return FALSE;

    stderr_stream = g_subprocess_get_stderr_pipe(proc);
    data_stream = g_data_input_stream_new(stderr_stream);
    g_object_unref(stderr_stream);

    while ((line = g_data_input_stream_read_line(data_stream, &len,
                                                  NULL, NULL)) != NULL) {
        if (g_cancellable_is_cancelled(cancellable)) {
            g_subprocess_send_signal(proc, SIGTERM);
            g_free(line);
            break;
        }

        if (cb && len > 0) {
            double pct = 0.0;
            char cur[32] = "", tot[32] = "";
            const char *status = "installing";
            const char *l = line;

            if (g_str_has_prefix(l, "Receiving delta parts:"))
                status = "downloading";
            else if (g_str_has_prefix(l, "Writing objects:"))
                status = "writing";
            else if (g_str_has_prefix(l, "Checking out:"))
                status = "verifying";
            else if (g_str_has_prefix(l, "Installing:"))
                status = "installing";

            const char *paren = strchr(l, '(');
            if (paren) {
                if (sscanf(paren, "(%31s %*s %31[^)]) %lf%%",
                          cur, tot, &pct) >= 2) {
                } else if (sscanf(paren, "(%31[^)]) %lf%%",
                                 cur, &pct) >= 1) {
                }
            } else {
                const char *pct_str = strstr(l, "%");
                if (pct_str) {
                    const char *p = pct_str - 1;
                    while (p >= l && (*p == ' ' || *p == '\t')) p--;
                    while (p >= l && ((*p >= '0' && *p <= '9') || *p == '.'))
                        p--;
                    p++;
                    if (*p)
                        pct = g_ascii_strtod(p, NULL);
                }
            }

            cb(status, pct, cur, tot, user_data);
        }
        g_free(line);
    }

    g_object_unref(data_stream);

    if (g_cancellable_is_cancelled(cancellable)) {
        g_subprocess_wait(proc, NULL, NULL);
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_CANCELLED,
                   "Operation cancelled");
        goto out;
    }

    if (!g_subprocess_wait(proc, NULL, error))
        goto out;

    if (!g_subprocess_get_successful(proc)) {
        if (error && !*error)
            g_set_error(error, G_SPAWN_ERROR, G_SPAWN_ERROR_FAILED,
                       "Flatpak command failed");
        goto out;
    }

    ret = TRUE;

out:
    g_object_unref(proc);
    return ret;
}

static uint64_t parse_size_string(const char *str)
{
    double val;
    char unit[8] = "";

    if (!str || !*str)
        return 0;

    if (sscanf(str, "%lf %7s", &val, unit) < 1)
        return 0;

    if (g_ascii_strcasecmp(unit, "kB") == 0 || *unit == 'k')
        return (uint64_t)(val * 1024);
    if (g_ascii_strcasecmp(unit, "MB") == 0 || *unit == 'M')
        return (uint64_t)(val * 1024 * 1024);
    if (g_ascii_strcasecmp(unit, "GB") == 0 || *unit == 'G')
        return (uint64_t)(val * 1024 * 1024 * 1024);
    if (g_ascii_strcasecmp(unit, "bytes") == 0 || *unit == 'B')
        return (uint64_t)val;

    return (uint64_t)(val * 1024 * 1024);
}

gboolean flatpak_check_available(GError **error)
{
    const char *argv[] = {"flatpak", "--version", NULL};
    return run_flatpak_sync(argv, NULL, error);
}

GPtrArray *flatpak_search(const char *query, GError **error)
{
    const char *argv[] = {
        "flatpak", "search",
        "--columns=application,name,description,version,branch,origin",
        query, NULL
    };
    GPtrArray *results = NULL;
    g_autofree char *output = NULL;

    if (!run_flatpak_sync(argv, &output, error))
        return NULL;

    results = g_ptr_array_new_with_free_func(
        (GDestroyNotify)flatpak_search_result_free);

    char **lines = g_strsplit(g_strstrip(output), "\n", 0);
    gboolean header = TRUE;

    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (!*line) continue;
        if (header) { header = FALSE; continue; }

        char **fields = g_strsplit(line, "\t", 6);
        int n = g_strv_length(fields);
        if (n >= 4) {
            FlatpakSearchResult *r = g_new0(FlatpakSearchResult, 1);
            r->id = g_strdup(fields[0]);
            r->name = g_strdup(fields[1]);
            r->summary = g_strdup(fields[2]);
            r->version = g_strdup(fields[3] ? fields[3] : "");
            r->branch = g_strdup(n > 4 && fields[4] ? fields[4] : "");
            r->origin = g_strdup(n > 5 && fields[5] ? fields[5] : "");
            g_ptr_array_add(results, r);
        }
        g_strfreev(fields);
    }
    g_strfreev(lines);

    return results;
}

FlatpakAppInfo *flatpak_get_info(const char *app_id, GError **error)
{
    const char *argv[] = {"flatpak", "info", app_id, NULL};
    g_autofree char *output = NULL;
    FlatpakAppInfo *info = g_new0(FlatpakAppInfo, 1);

    info->id = g_strdup(app_id);

    if (!run_flatpak_sync(argv, &output, error)) {
        flatpak_app_info_free(info);
        return NULL;
    }

    char **lines = g_strsplit(output, "\n", 0);
    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (!*line) continue;

        const char *colon = strchr(line, ':');
        if (!colon) continue;

        g_autofree char *key = g_strndup(line, colon - line);
        char *val = g_strstrip(g_strdup(colon + 1));
        key = g_strstrip(key);

        if (g_ascii_strcasecmp(key, "Name") == 0)
            info->name = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "Summary") == 0)
            info->summary = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "Version") == 0)
            info->version = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "Branch") == 0)
            info->branch = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "Origin") == 0)
            info->origin = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "License") == 0)
            info->license = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "Homepage") == 0)
            info->homepage = g_strdup(val);
        else if (g_ascii_strcasecmp(key, "Installed") == 0)
            info->installed_size = parse_size_string(val);
        g_free(val);
    }
    g_strfreev(lines);

    if (!info->name) {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                   "Application '%s' not found", app_id);
        flatpak_app_info_free(info);
        return NULL;
    }

    if (!info->publisher && info->origin)
        info->publisher = g_strdup(info->origin);

    info->permissions = flatpak_get_permissions(app_id, NULL);
    info->dependencies = flatpak_get_dependencies(app_id, NULL);

    return info;
}

GPtrArray *flatpak_list_installed(GError **error)
{
    const char *argv[] = {
        "flatpak", "list",
        "--columns=application,name,description,version,branch,origin",
        NULL
    };
    g_autofree char *output = NULL;
    GPtrArray *results;

    if (!run_flatpak_sync(argv, &output, error))
        return NULL;

    results = g_ptr_array_new_with_free_func(
        (GDestroyNotify)flatpak_search_result_free);

    char **lines = g_strsplit(g_strstrip(output), "\n", 0);
    gboolean header = TRUE;

    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (!*line) continue;
        if (header) { header = FALSE; continue; }

        char **fields = g_strsplit(line, "\t", 6);
        int n = g_strv_length(fields);
        if (n >= 4) {
            FlatpakSearchResult *r = g_new0(FlatpakSearchResult, 1);
            r->id = g_strdup(fields[0]);
            r->name = g_strdup(fields[1]);
            r->summary = g_strdup(fields[2]);
            r->version = g_strdup(fields[3] ? fields[3] : "");
            r->branch = g_strdup(n > 4 && fields[4] ? fields[4] : "");
            r->origin = g_strdup(n > 5 && fields[5] ? fields[5] : "");
            g_ptr_array_add(results, r);
        }
        g_strfreev(fields);
    }
    g_strfreev(lines);

    return results;
}

gboolean flatpak_run_install(const char *app_id, FlatpakProgressCallback cb,
                             gpointer user_data, GCancellable *cancellable,
                             GError **error)
{
    const char *argv[] = {
        "flatpak", "install", "-y", "--noninteractive",
        "--ostree-verbose", app_id, NULL
    };
    return run_flatpak_with_progress(argv, cb, user_data,
                                     cancellable, error);
}

gboolean flatpak_run_remove(const char *app_id, GError **error)
{
    const char *argv[] = {
        "flatpak", "uninstall", "-y", app_id, NULL
    };
    return run_flatpak_sync(argv, NULL, error);
}

gboolean flatpak_run_update(const char *app_id, FlatpakProgressCallback cb,
                            gpointer user_data, GCancellable *cancellable,
                            GError **error)
{
    const char *argv[] = {
        "flatpak", "update", "-y", "--noninteractive",
        "--ostree-verbose", app_id, NULL
    };
    return run_flatpak_with_progress(argv, cb, user_data,
                                     cancellable, error);
}

gboolean flatpak_run_update_all(FlatpakProgressCallback cb,
                                gpointer user_data,
                                GCancellable *cancellable,
                                GError **error)
{
    const char *argv[] = {
        "flatpak", "update", "-y", "--noninteractive",
        "--ostree-verbose", NULL
    };
    return run_flatpak_with_progress(argv, cb, user_data,
                                     cancellable, error);
}

char **flatpak_get_permissions(const char *app_id, GError **error)
{
    const char *argv[] = {
        "flatpak", "info", "--show-permissions", app_id, NULL
    };
    g_autofree char *output = NULL;
    GPtrArray *perms;
    char **lines;

    if (!run_flatpak_sync(argv, &output, NULL)) {
        g_clear_error(error);
        return g_new0(char *, 1);
    }

    perms = g_ptr_array_new_with_free_func(g_free);
    lines = g_strsplit(output, "\n", 0);
    char section[64] = "";

    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (!*line) continue;

        if (line[0] == '[') {
            char *end = strchr(line, ']');
            if (end) {
                g_autofree char *s = g_strndup(line + 1, end - line - 1);
                g_strlcpy(section, s, sizeof(section));
            }
            continue;
        }

        char *eq = strchr(line, '=');
        if (!eq) continue;

        *eq = '\0';
        char *key = g_strstrip(line);
        char *vals = g_strstrip(eq + 1);
        *eq = '=';

        char **items = g_strsplit(vals, ";", 0);
        for (int j = 0; items[j]; j++) {
            char *v = g_strstrip(items[j]);
            if (!*v) continue;
            g_autofree char *perm = NULL;
            if (strlen(section) > 0 &&
                g_ascii_strcasecmp(section, "Context") != 0)
                perm = g_strdup_printf("%s:%s", section, v);
            else
                perm = g_strdup(v);
            g_ptr_array_add(perms, g_steal_pointer(&perm));
        }
        g_strfreev(items);
    }
    g_strfreev(lines);

    g_ptr_array_add(perms, NULL);
    return (char **)g_ptr_array_free(perms, FALSE);
}

GList *flatpak_get_dependencies(const char *app_id, GError **error)
{
    const char *argv[] = {"flatpak", "info", app_id, NULL};
    g_autofree char *output = NULL;
    GList *deps = NULL;

    if (!run_flatpak_sync(argv, &output, NULL)) {
        g_clear_error(error);
        return NULL;
    }

    char **lines = g_strsplit(output, "\n", 0);
    for (int i = 0; lines[i]; i++) {
        char *line = g_strstrip(lines[i]);
        if (!*line) continue;

        if (g_str_has_prefix(line, "Runtime:")) {
            const char *val = line + 8;
            while (*val == ' ') val++;
            if (*val)
                deps = g_list_append(deps, g_strdup(g_strstrip(val)));
        }

        if (g_str_has_prefix(line, "Extensions:")) {
            const char *val = line + 11;
            while (*val == ' ') val++;
            if (*val) {
                char **exts = g_strsplit(val, ";", 0);
                for (int j = 0; exts[j]; j++) {
                    char *e = g_strstrip(exts[j]);
                    if (*e)
                        deps = g_list_append(deps, g_strdup(e));
                }
                g_strfreev(exts);
            }
        }
    }
    g_strfreev(lines);

    return deps;
}

const char *flatpak_permission_section(const char *perm)
{
    return NULL;
}

void flatpak_search_result_free(FlatpakSearchResult *r)
{
    if (!r) return;
    g_free(r->id);
    g_free(r->name);
    g_free(r->summary);
    g_free(r->version);
    g_free(r->branch);
    g_free(r->origin);
    g_free(r);
}

void flatpak_app_info_free(FlatpakAppInfo *info)
{
    if (!info) return;
    g_free(info->id);
    g_free(info->name);
    g_free(info->summary);
    g_free(info->version);
    g_free(info->branch);
    g_free(info->origin);
    g_free(info->license);
    g_free(info->homepage);
    g_free(info->publisher);
    g_strfreev(info->permissions);
    g_list_free_full(info->dependencies, g_free);
    g_free(info);
}
