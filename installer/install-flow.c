#include "install-flow.h"
#include "flatpak-backend.h"
#include "permission-review.h"
#include "progress-reporter.h"
#include <duncanos.h>
#include <duc-log.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdarg.h>
#ifdef TIOCGWINSZ
#include <sys/ioctl.h>
#include <termios.h>
#endif

#define CLS "\033[2J\033[H"
#define RST "\033[0m"
#define BLD "\033[1m"
#define DIM "\033[2m"
#define RED "\033[31m"
#define GRN "\033[32m"
#define YLW "\033[33m"
#define CYN "\033[36m"
#define GRY "\033[90m"

static GCancellable *global_cancellable = NULL;

static void handle_sigint(int sig)
{
    (void)sig;
    if (global_cancellable)
        g_cancellable_cancel(global_cancellable);
    printf("\n");
}

static void setup_signal_handler(void)
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGINT, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
}

static int get_terminal_width(void)
{
#ifdef TIOCGWINSZ
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        return ws.ws_col;
#endif
    const char *cols = getenv("COLUMNS");
    if (cols) {
        int w = atoi(cols);
        if (w > 0) return w;
    }
    return 80;
}

static int visible_len(const char *s)
{
    int len = 0, in_esc = 0;
    for (const char *p = s; *p; p++) {
        if (*p == '\033') { in_esc = 1; continue; }
        if (in_esc) {
            if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z'))
                in_esc = 0;
            continue;
        }
        len++;
    }
    return len;
}

static void print_box_top(int w, const char *title)
{
    printf("  \xe2\x94\x8c");
    int tw = w - 4;
    int tlen = title ? (int)strlen(title) + 2 : 0;
    int left = (tw - tlen) / 2;
    int right = tw - tlen - left;
    for (int i = 0; i < left; i++) printf("\xe2\x94\x80");
    if (title) printf(" %s ", title);
    for (int i = 0; i < right; i++) printf("\xe2\x94\x80");
    printf("\xe2\x94\x90\n");
}

static void print_box_line(int w, const char *fmt, ...)
{
    va_list ap;
    char buf[4096];

    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    g_auto(GStrv) lines = g_strsplit(buf, "\n", 0);
    for (int i = 0; lines[i]; i++) {
        char *s = g_strstrip(lines[i]);
        int vlen = visible_len(s);
        int pad = w - 4 - vlen;
        if (pad < 0) pad = 0;
        printf("  \xe2\x94\x82 %s%*s\xe2\x94\x82\n", s, pad, "");
    }
}

static void print_box_empty(int w)
{
    printf("  \xe2\x94\x82 %*s\xe2\x94\x82\n", w - 4, "");
}

static void print_box_sep(int w)
{
    printf("  \xe2\x94\x9c");
    for (int i = 0; i < w - 4; i++) printf("\xe2\x94\x80");
    printf("\xe2\x94\xa4\n");
}

static void print_box_bottom(int w)
{
    printf("  \xe2\x94\x94");
    for (int i = 0; i < w - 4; i++) printf("\xe2\x94\x80");
    printf("\xe2\x94\x98\n");
}

static void clear_screen(void)
{
    printf(CLS);
    fflush(stdout);
}

static char *prompt_input(const char *prompt)
{
    char buf[512];
    printf("  %s", prompt);
    fflush(stdout);
    if (!fgets(buf, sizeof(buf), stdin))
        return NULL;
    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n')
        buf[len - 1] = '\0';
    return g_strstrip(g_strdup(buf));
}

static gboolean is_app_id(const char *str)
{
    if (!str || !*str) return FALSE;
    int dot_count = 0;
    for (const char *p = str; *p; p++) {
        if (*p == '.') dot_count++;
        if (!isalnum(*p) && *p != '.' && *p != '-' && *p != '_')
            return FALSE;
    }
    return dot_count >= 1;
}

static gboolean resolve_app_id(const char *input, char **out_id,
                                char **out_name)
{
    clear_screen();
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    print_box_top(w, "Searching for application");

    if (is_app_id(input)) {
        GError *error = NULL;
        FlatpakAppInfo *info = flatpak_get_info(input, &error);
        if (info) {
            print_box_empty(w);
            print_box_line(w, "  %s%s%s", BLD, info->name, RST);
            if (info->summary)
                print_box_line(w, "  %s", info->summary);
            print_box_empty(w);
            print_box_bottom(w);
            *out_id = g_strdup(info->id);
            *out_name = g_strdup(info->name);
            flatpak_app_info_free(info);
            return TRUE;
        }
        g_clear_error(&error);
    }

    print_box_line(w, "  Searching Flathub for \"%s\"...", input);
    print_box_empty(w);

    GError *error = NULL;
    GPtrArray *results = flatpak_search(input, &error);
    if (!results) {
        print_box_line(w, "  %sError: %s%s", RED, error->message, RST);
        print_box_bottom(w);
        g_error_free(error);
        return FALSE;
    }

    if (results->len == 0) {
        print_box_line(w, "  %sNo results found for \"%s\"%s", YLW, input, RST);
        print_box_bottom(w);
        g_ptr_array_unref(results);
        return FALSE;
    }

    if (results->len == 1) {
        FlatpakSearchResult *r = g_ptr_array_index(results, 0);
        print_box_line(w, "  Found: %s%s%s  %s%s%s",
                       BLD, r->name, RST, GRY, r->id, RST);
        print_box_bottom(w);
        *out_id = g_strdup(r->id);
        *out_name = g_strdup(r->name);
        g_ptr_array_unref(results);
        return TRUE;
    }

    print_box_empty(w);
    print_box_line(w, "  %sMultiple applications found:%s", CYN, RST);
    for (guint i = 0; i < results->len; i++) {
        FlatpakSearchResult *r = g_ptr_array_index(results, i);
        print_box_line(w, "  %s%2d.%s  %s%-30s%s  %s",
                       BLD, (int)(i + 1), RST,
                       CYN, r->id, RST, r->name);
    }
    print_box_empty(w);
    print_box_bottom(w);

    while (TRUE) {
        g_autofree char *choice = prompt_input(
            "Enter number or app ID (or 'c' to cancel): ");
        if (!choice || g_ascii_strcasecmp(choice, "c") == 0) {
            g_ptr_array_unref(results);
            return FALSE;
        }

        if (is_app_id(choice)) {
            *out_id = g_strdup(choice);
            for (guint i = 0; i < results->len; i++) {
                FlatpakSearchResult *r = g_ptr_array_index(results, i);
                if (g_strcmp0(r->id, choice) == 0) {
                    *out_name = g_strdup(r->name);
                    g_ptr_array_unref(results);
                    return TRUE;
                }
            }
            FlatpakAppInfo *info = flatpak_get_info(choice, NULL);
            if (info) {
                *out_name = g_strdup(info->name);
                flatpak_app_info_free(info);
                g_ptr_array_unref(results);
                return TRUE;
            }
            printf("  %sApp ID not found. Try again.%s\n", RED, RST);
            continue;
        }

        char *end = NULL;
        long idx = strtol(choice, &end, 10);
        if (end && *end == '\0' && idx >= 1 && idx <= (long)results->len) {
            FlatpakSearchResult *r = g_ptr_array_index(results, idx - 1);
            *out_id = g_strdup(r->id);
            *out_name = g_strdup(r->name);
            g_ptr_array_unref(results);
            return TRUE;
        }
        printf("  %sInvalid choice. Try again.%s\n", RED, RST);
    }
}

static void show_app_info(FlatpakAppInfo *info, int w)
{
    print_box_top(w, info->name);

    if (info->summary) {
        print_box_empty(w);
        const char *s = info->summary;
        while (s && *s) {
            char line[256];
            int taken = 0;
            while (*s && taken < w - 10) {
                if (*s == '\n') { s++; break; }
                line[taken++] = *s++;
            }
            line[taken] = '\0';
            if (taken > 0)
                print_box_line(w, "  %s", line);
        }
    }

    print_box_empty(w);
    if (info->publisher)
        print_box_line(w, "  %sPublisher:%s  %s", GRY, RST, info->publisher);
    if (info->version && info->branch)
        print_box_line(w, "  %sVersion:%s    %s (%s)", GRY, RST,
                       info->version, info->branch);
    else if (info->version)
        print_box_line(w, "  %sVersion:%s    %s", GRY, RST, info->version);
    if (info->installed_size > 0) {
        double size = (double)info->installed_size;
        const char *unit = "B";
        if (size > 1024.0 * 1024 * 1024) { size /= (1024.0*1024*1024); unit = "GB"; }
        else if (size > 1024.0 * 1024) { size /= (1024.0*1024); unit = "MB"; }
        else if (size > 1024.0) { size /= 1024.0; unit = "KB"; }
        print_box_line(w, "  %sSize:%s       ~%.1f %s installed", GRY, RST,
                       size, unit);
    }
    if (info->license && g_ascii_strcasecmp(info->license, "proprietary") != 0)
        print_box_line(w, "  %sLicense:%s    %s", GRY, RST, info->license);
    if (info->homepage)
        print_box_line(w, "  %sWebsite:%s    %s", GRY, RST, info->homepage);
    print_box_empty(w);
}

static void show_permissions_block(const char * const *permissions, int w)
{
    print_box_sep(w);
    print_box_line(w, "  %sPermissions%s", BLD, RST);
    print_box_empty(w);

    if (permissions && *permissions) {
        int max_label = 0;
        for (int i = 0; permissions[i]; i++) {
            const char *key = permissions[i];
            const char *sep = strchr(key, ':');
            if (sep) key = sep + 1;
            const PermissionEntry *e = permission_lookup(key, permissions[i]);
            int l = (int)strlen(e ? e->label : key);
            if (l > max_label) max_label = l;
        }

        for (int i = 0; permissions[i]; i++) {
            const char *key = permissions[i];
            const char *sep = strchr(key, ':');
            if (sep) key = sep + 1;
            const PermissionEntry *entry = permission_lookup(key, permissions[i]);
            const char *label = entry ? entry->label : key;
            const char *expl = entry ? entry->explanation : key;
            DucPermissionRisk risk = entry ? entry->risk : DUC_PERM_MEDIUM;

            print_box_line(w, "  %s%s %s%-*s  %s%s%s",
                           permission_risk_color(risk),
                           permission_risk_label(risk),
                           BLD, max_label, label, RST, expl, RST);
        }

        print_box_empty(w);
        print_box_line(w, "  %s\u25b2  %s= Low risk   %s\u25b2  %s= Medium   %s\u25b2  %s= High risk%s",
                       GRN, RST, YLW, RST, RED, RST, RST);
    } else {
        print_box_line(w, "  No special permissions required");
    }
    print_box_empty(w);
}

static void show_dependencies_block(GList *deps, int w)
{
    if (!deps)
        return;

    print_box_sep(w);
    print_box_line(w, "  %sDependencies to install:%s", BLD, RST);
    print_box_empty(w);

    for (GList *l = deps; l; l = l->next) {
        print_box_line(w, "    \xe2\x80\xa2 %s", (const char *)l->data);
    }
    print_box_empty(w);
}

static void show_completion_message(const char *app_name, int w)
{
    print_box_bottom(w);
    printf("\n");
    print_box_top(w, "Installation Complete");
    print_box_empty(w);
    print_box_line(w, "  %s\u2713 %s has been installed successfully!%s", GRN,
                   app_name, RST);
    print_box_empty(w);
    print_box_line(w, "  %sNext steps:%s", BLD, RST);
    print_box_line(w, "    \xe2\x80\xa2  Launch %s from the application menu", app_name);
    print_box_line(w, "    \xe2\x80\xa2  Run: %sflatpak run %s%s", GRY,
                   app_name, RST);
    print_box_line(w, "    \xe2\x80\xa2  Update with: %sduc-install update %s%s",
                   GRY, app_name, RST);
    print_box_empty(w);
    print_box_line(w, "  %sWant to install another app?%s", CYN, RST);
    print_box_line(w, "    duc-install search <query>");
    print_box_empty(w);
    print_box_bottom(w);
}

typedef enum {
    ACTION_CANCEL,
    ACTION_REVIEW_PERMS,
    ACTION_INSTALL,
} InstallAction;

static InstallAction confirm_prompt(const char *app_name, int w)
{
    (void)app_name;
    while (TRUE) {
        printf("  [%sc%s] Cancel    [%sp%s] Review Permissions    [%si%s] Install\n",
               BLD, RST, BLD, RST, BLD, RST);
        printf("  > ");
        fflush(stdout);

        char buf[16];
        if (!fgets(buf, sizeof(buf), stdin))
            return ACTION_CANCEL;

        char c = buf[0];
        if (c == 'c' || c == 'C' || c == '\n')
            return ACTION_CANCEL;
        if (c == 'p' || c == 'P')
            return ACTION_REVIEW_PERMS;
        if (c == 'i' || c == 'I')
            return ACTION_INSTALL;

        printf("  %sInvalid choice. Press c, p, or i.%s\n", YLW, RST);
    }
}

static void on_progress(const char *status, double percentage,
                        const char *downloaded, const char *total,
                        gpointer user_data)
{
    ProgressReporter *pr = (ProgressReporter *)user_data;
    progress_reporter_update(pr, status, percentage, downloaded, total);
}

static gboolean do_install_flow(const char *app_id, const char *app_name)
{
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    GError *error = NULL;
    FlatpakAppInfo *info = flatpak_get_info(app_id, &error);
    if (!info) {
        clear_screen();
        print_box_top(w, "Error");
        print_box_line(w, "  %sCould not fetch app info: %s%s",
                       RED, error->message, RST);
        print_box_bottom(w);
        g_error_free(error);
        return FALSE;
    }

    while (TRUE) {
        clear_screen();
        show_app_info(info, w);
        show_permissions_block((const char * const *)info->permissions, w);
        show_dependencies_block(info->dependencies, w);
        print_box_bottom(w);
        printf("\n");

        InstallAction action = confirm_prompt(app_name, w);
        if (action == ACTION_CANCEL) {
            printf("\n  %sInstallation cancelled.%s\n", YLW, RST);
            flatpak_app_info_free(info);
            return FALSE;
        }
        if (action == ACTION_REVIEW_PERMS) {
            printf("\n  %sPress Enter to return to the summary...%s", GRY, RST);
            fflush(stdout);
            getchar();
            continue;
        }
        if (action == ACTION_INSTALL)
            break;
    }

    clear_screen();
    printf("\n");
    print_box_top(w, "Installing");
    print_box_empty(w);
    printf("  \xe2\x94\x82  %s%s%s\n", BLD, app_name, RST);
    print_box_empty(w);

    ProgressReporter *pr = progress_reporter_new();
    progress_reporter_start(pr, app_name);

    global_cancellable = g_cancellable_new();
    setup_signal_handler();

    gboolean success = flatpak_run_install(app_id, on_progress, pr,
                                           global_cancellable, &error);

    progress_reporter_finish(pr, success);

    g_object_unref(global_cancellable);
    global_cancellable = NULL;

    print_box_empty(w);
    print_box_bottom(w);

    if (!success) {
        printf("\n");
        print_box_top(w, "Installation Failed");
        print_box_empty(w);
        if (error) {
            if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
                print_box_line(w, "  %sInstallation was cancelled.%s", YLW, RST);
            else
                print_box_line(w, "  %sError: %s%s", RED, error->message, RST);
            g_error_free(error);
        } else {
            print_box_line(w, "  %sAn unknown error occurred.%s", RED, RST);
        }
        print_box_bottom(w);
        progress_reporter_free(pr);
        return FALSE;
    }

    progress_reporter_free(pr);

    printf("\n");
    show_completion_message(app_name, w);

    flatpak_app_info_free(info);
    return TRUE;
}

gboolean install_flow_start(const char *app_id)
{
    if (!app_id || !*app_id) {
        fprintf(stderr, "Usage: duc-install <app-id>\n");
        return FALSE;
    }

    char *resolved_id = NULL;
    char *resolved_name = NULL;

    if (!resolve_app_id(app_id, &resolved_id, &resolved_name))
        return FALSE;

    gboolean result = do_install_flow(resolved_id, resolved_name);

    g_free(resolved_id);
    g_free(resolved_name);
    return result;
}

gboolean install_flow_search(const char *query)
{
    if (!query || !*query) {
        fprintf(stderr, "Usage: duc-install search <query>\n");
        return FALSE;
    }

    clear_screen();
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    print_box_top(w, "Search Results");
    print_box_empty(w);

    GError *error = NULL;
    GPtrArray *results = flatpak_search(query, &error);
    if (!results) {
        print_box_line(w, "  %sSearch failed: %s%s", RED, error->message, RST);
        print_box_bottom(w);
        g_error_free(error);
        return FALSE;
    }

    if (results->len == 0) {
        print_box_line(w, "  No results found for \"%s\"", query);
        print_box_empty(w);
        print_box_line(w, "  %sTip: Try a broader search term.%s", GRY, RST);
        print_box_bottom(w);
        g_ptr_array_unref(results);
        return FALSE;
    }

    print_box_line(w, "  %d result%s for \"%s\"",
                   results->len, results->len == 1 ? "" : "s", query);
    print_box_empty(w);

    print_box_line(w, "  %s%-30s  %-20s  %s%s",
                   BLD, "Application ID", "Name", "Version", RST);
    print_box_line(w, "  %s%-30s  %-20s  %s%s",
                   GRY, "\xe2\x94\x80\xe2\x94\x80", "",
                   "\xe2\x94\x80\xe2\x94\x80", RST);

    for (guint i = 0; i < results->len; i++) {
        FlatpakSearchResult *r = g_ptr_array_index(results, i);
        print_box_line(w, "  %-30s  %-20s  %s",
                       r->id, r->name,
                       r->version ? r->version : "");
    }

    print_box_empty(w);
    print_box_line(w, "  %sInstall with: duc-install <app-id>%s", CYN, RST);
    print_box_bottom(w);

    g_ptr_array_unref(results);
    return TRUE;
}

gboolean install_flow_info(const char *app_id)
{
    if (!app_id || !*app_id) {
        fprintf(stderr, "Usage: duc-install info <app-id>\n");
        return FALSE;
    }

    clear_screen();
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    GError *error = NULL;
    FlatpakAppInfo *info = flatpak_get_info(app_id, &error);
    if (!info) {
        print_box_top(w, "Error");
        print_box_line(w, "  %s%s%s", RED, error->message, RST);
        print_box_bottom(w);
        g_error_free(error);
        return FALSE;
    }

    show_app_info(info, w);
    show_permissions_block((const char *const *)info->permissions, w);
    print_box_bottom(w);

    flatpak_app_info_free(info);
    return TRUE;
}

gboolean install_flow_list(void)
{
    clear_screen();
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    print_box_top(w, "Installed Applications");
    print_box_empty(w);

    GError *error = NULL;
    GPtrArray *apps = flatpak_list_installed(&error);
    if (!apps) {
        print_box_line(w, "  %sCould not list apps: %s%s", RED,
                       error->message, RST);
        print_box_bottom(w);
        g_error_free(error);
        return FALSE;
    }

    if (apps->len == 0) {
        print_box_line(w, "  No Flatpak applications installed");
        print_box_empty(w);
        print_box_line(w, "  %sTip: duc-install search <query> to find apps%s",
                       GRY, RST);
        print_box_bottom(w);
        g_ptr_array_unref(apps);
        return TRUE;
    }

    print_box_line(w, "  %d application%s installed",
                   apps->len, apps->len == 1 ? "" : "s");
    print_box_empty(w);

    print_box_line(w, "  %s%-30s  %-20s  %-10s  %s%s",
                   BLD, "Application ID", "Name", "Version", "Origin", RST);
    print_box_line(w, "  %s%-30s  %-20s  %-10s  %s%s",
                   GRY, "\xe2\x94\x80\xe2\x94\x80", "", "", "" RST);

    for (guint i = 0; i < apps->len; i++) {
        FlatpakSearchResult *r = g_ptr_array_index(apps, i);
        print_box_line(w, "  %-30s  %-20s  %-10s  %s",
                       r->id, r->name,
                       r->version ? r->version : "-",
                       r->origin ? r->origin : "");
    }

    print_box_empty(w);
    print_box_line(w, "  %sManage with: duc-install remove <app-id>%s",
                   CYN, RST);
    print_box_bottom(w);

    g_ptr_array_unref(apps);
    return TRUE;
}

gboolean install_flow_remove(const char *app_id)
{
    if (!app_id || !*app_id) {
        fprintf(stderr, "Usage: duc-install remove <app-id>\n");
        return FALSE;
    }

    clear_screen();
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    GError *error = NULL;
    FlatpakAppInfo *info = flatpak_get_info(app_id, &error);
    if (!info) {
        print_box_top(w, "Error");
        print_box_line(w, "  %s%s%s", RED, error->message, RST);
        print_box_bottom(w);
        g_error_free(error);
        return FALSE;
    }

    print_box_top(w, "Remove Application");
    print_box_empty(w);
    print_box_line(w, "  Are you sure you want to remove %s%s%s?",
                   BLD, info->name, RST);
    print_box_line(w, "  %s%s%s", GRY, info->id, RST);
    if (info->installed_size > 0) {
        double size = (double)info->installed_size;
        const char *unit = "B";
        if (size > 1024.0 * 1024 * 1024) { size /= (1024.0*1024*1024); unit = "GB"; }
        else if (size > 1024.0 * 1024) { size /= (1024.0*1024); unit = "MB"; }
        else if (size > 1024.0) { size /= 1024.0; unit = "KB"; }
        print_box_line(w, "  This will free ~%.1f %s of disk space.", size, unit);
    }
    print_box_empty(w);
    print_box_bottom(w);

    printf("\n  [%sc%s] Cancel    [%sr%s] Remove\n", BLD, RST, BLD, RST);
    printf("  > ");
    fflush(stdout);

    char buf[16];
    if (!fgets(buf, sizeof(buf), stdin)) {
        flatpak_app_info_free(info);
        return FALSE;
    }

    if (buf[0] != 'r' && buf[0] != 'R') {
        printf("  %sRemoval cancelled.%s\n", YLW, RST);
        flatpak_app_info_free(info);
        return FALSE;
    }

    printf("\n  Removing %s...\n", info->name);

    if (!flatpak_run_remove(app_id, &error)) {
        printf("  %sFailed to remove: %s%s\n", RED, error->message, RST);
        g_error_free(error);
        flatpak_app_info_free(info);
        return FALSE;
    }

    printf("  %s\u2713 %s has been removed.%s\n", GRN, info->name, RST);
    flatpak_app_info_free(info);
    return TRUE;
}

static gboolean do_update_with_progress(const char *app_id,
                                         const char *app_name)
{
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    printf("\n");
    print_box_top(w, "Updating");
    print_box_empty(w);
    printf("  \xe2\x94\x82  %s%s%s\n", BLD,
           app_name ? app_name : (app_id ? app_id : "All applications"), RST);
    print_box_empty(w);

    ProgressReporter *pr = progress_reporter_new();
    progress_reporter_start(pr, app_name ? app_name : app_id);

    global_cancellable = g_cancellable_new();
    setup_signal_handler();

    GError *error = NULL;
    gboolean success;

    if (app_id)
        success = flatpak_run_update(app_id, on_progress, pr,
                                     global_cancellable, &error);
    else
        success = flatpak_run_update_all(on_progress, pr,
                                         global_cancellable, &error);

    progress_reporter_finish(pr, success);

    g_object_unref(global_cancellable);
    global_cancellable = NULL;

    print_box_empty(w);
    print_box_bottom(w);

    if (!success) {
        if (error) {
            if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED))
                printf("  %sUpdate cancelled.%s\n", YLW, RST);
            else
                printf("  %sUpdate failed: %s%s\n", RED, error->message, RST);
            g_error_free(error);
        } else {
            printf("  %sUpdate failed.%s\n", RED, RST);
        }
        progress_reporter_free(pr);
        return FALSE;
    }

    printf("  %s\u2713 %s up to date!%s\n", GRN,
           app_name ? app_name : (app_id ? app_id : "All apps"), RST);
    progress_reporter_free(pr);
    return TRUE;
}

gboolean install_flow_update(const char *app_id)
{
    if (!app_id || !*app_id) {
        fprintf(stderr, "Usage: duc-install update <app-id>\n");
        return FALSE;
    }

    clear_screen();
    int w = get_terminal_width();
    if (w > 72) w = 72;
    if (w < 50) w = 50;

    GError *error = NULL;
    FlatpakAppInfo *info = flatpak_get_info(app_id, &error);
    g_clear_error(&error);

    if (info) {
        print_box_top(w, "Update Application");
        print_box_empty(w);
        print_box_line(w, "  Updating %s%s%s", BLD, info->name, RST);
        print_box_empty(w);
        print_box_bottom(w);
        gboolean result = do_update_with_progress(app_id, info->name);
        flatpak_app_info_free(info);
        return result;
    }

    return do_update_with_progress(app_id, NULL);
}

gboolean install_flow_update_all(void)
{
    clear_screen();
    return do_update_with_progress(NULL, NULL);
}
