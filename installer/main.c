#include "install-flow.h"
#include "flatpak-backend.h"
#include <duncanos.h>
#include <duc-log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <glib.h>

static void print_usage(void)
{
    printf("%s v%d.%d.%d - DuncanOS Application Installer\n\n",
           DUC_INSTALL, DUC_VERSION_MAJOR, DUC_VERSION_MINOR, DUC_VERSION_PATCH);
    printf("Usage:\n");
    printf("  duc-install <app-id>              Guided application installation\n");
    printf("  duc-install search <query>        Search for applications\n");
    printf("  duc-install info <app-id>         Show application information\n");
    printf("  duc-install list                  List installed applications\n");
    printf("  duc-install remove <app-id>       Remove an application\n");
    printf("  duc-install update <app-id>       Update a specific application\n");
    printf("  duc-install update --all          Update all applications\n");
    printf("\n");
    printf("Options:\n");
    printf("  -V, --version    Show version information\n");
    printf("  -h, --help       Show this help message\n");
}

int main(int argc, char *argv[])
{
    gboolean show_version = FALSE;
    g_auto(GStrv) remaining = NULL;

    GOptionEntry entries[] = {
        {"version", 'V', G_OPTION_FLAG_NONE, G_OPTION_ARG_NONE, &show_version,
         "Show version", NULL},
        {G_OPTION_REMAINING, 0, G_OPTION_FLAG_NONE, G_OPTION_ARG_STRING_ARRAY,
         &remaining, NULL, NULL},
        {NULL}
    };

    GOptionContext *ctx = g_option_context_new(
        "- DuncanOS Application Installer");
    g_option_context_add_main_entries(ctx, entries, NULL);
    g_option_context_set_help_enabled(ctx, TRUE);

    g_option_context_set_summary(ctx,
        "Guided Flatpak application installer for DuncanOS.\n"
        "Uses Flathub as the default application source.");

    GError *error = NULL;
    if (!g_option_context_parse(ctx, &argc, &argv, &error)) {
        fprintf(stderr, "%s: %s\n", argv[0], error->message);
        g_error_free(error);
        g_option_context_free(ctx);
        return 1;
    }

    if (show_version) {
        printf("%s version %d.%d.%d\n",
               DUC_INSTALL,
               DUC_VERSION_MAJOR, DUC_VERSION_MINOR, DUC_VERSION_PATCH);
        g_option_context_free(ctx);
        return 0;
    }

    g_option_context_free(ctx);

    if (!remaining || g_strv_length(remaining) == 0) {
        print_usage();
        return 0;
    }

    if (!flatpak_check_available(NULL)) {
        fprintf(stderr, "Error: flatpak is not installed or not in PATH.\n");
        fprintf(stderr, "  Install flatpak to use this tool.\n");
        return 1;
    }

    const char *cmd = remaining[0];

    if (g_strcmp0(cmd, "search") == 0) {
        if (g_strv_length(remaining) < 2) {
            fprintf(stderr, "Usage: duc-install search <query>\n");
            return 1;
        }
        return install_flow_search(remaining[1]) ? 0 : 1;
    }

    if (g_strcmp0(cmd, "info") == 0) {
        if (g_strv_length(remaining) < 2) {
            fprintf(stderr, "Usage: duc-install info <app-id>\n");
            return 1;
        }
        return install_flow_info(remaining[1]) ? 0 : 1;
    }

    if (g_strcmp0(cmd, "list") == 0)
        return install_flow_list() ? 0 : 1;

    if (g_strcmp0(cmd, "remove") == 0) {
        if (g_strv_length(remaining) < 2) {
            fprintf(stderr, "Usage: duc-install remove <app-id>\n");
            return 1;
        }
        return install_flow_remove(remaining[1]) ? 0 : 1;
    }

    if (g_strcmp0(cmd, "update") == 0) {
        if (g_strv_length(remaining) >= 2) {
            if (g_strcmp0(remaining[1], "--all") == 0)
                return install_flow_update_all() ? 0 : 1;
            return install_flow_update(remaining[1]) ? 0 : 1;
        }
        fprintf(stderr, "Usage: duc-install update <app-id> | --all\n");
        return 1;
    }

    return install_flow_start(cmd) ? 0 : 1;
}
