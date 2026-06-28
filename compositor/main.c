#include "server.h"
#include "config.h"
#include "output.h"
#include "input.h"
#include "seat.h"
#include "workspace.h"
#include "shell.h"
#include "xdg_shell.h"
#include "xwayland.h"
#include "render.h"
#include "ipc.h"
#include "idle.h"
#include <duc-log.h>
#include <getopt.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static struct duc_server *global_server = NULL;

static void handle_signal(int sig) {
    duc_info("Signal %d received, terminating", sig);
    if (global_server) {
        duc_server_terminate(global_server);
    }
}

static void setup_signals(void) {
    struct sigaction sa = {
        .sa_handler = handle_signal,
        .sa_flags = SA_RESTART,
    };
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
}

static void print_usage(const char *name) {
    printf("Usage: %s [options]\n", name);
    printf("Options:\n");
    printf("  -c, --config <path>   Config file path\n");
    printf("  -d, --debug           Enable debug logging\n");
    printf("  -h, --help            Show this help\n");
    printf("  -V, --version         Show version\n");
}

int main(int argc, char *argv[]) {
    const char *config_path = NULL;

    static struct option long_opts[] = {
        {"config",  required_argument, NULL, 'c'},
        {"debug",   no_argument,       NULL, 'd'},
        {"help",    no_argument,       NULL, 'h'},
        {"version", no_argument,       NULL, 'V'},
        {0, 0, 0, 0}
    };

    int opt;
    while ((opt = getopt_long(argc, argv, "c:dhV", long_opts, NULL)) != -1) {
        switch (opt) {
        case 'c':
            config_path = optarg;
            break;
        case 'd':
            duc_log_level = 0;
            break;
        case 'h':
            print_usage(argv[0]);
            return 0;
        case 'V':
            printf("%s version %d.%d.%d\n", DUC_COMPOSITOR,
                   DUC_VERSION_MAJOR, DUC_VERSION_MINOR, DUC_VERSION_PATCH);
            return 0;
        default:
            print_usage(argv[0]);
            return 1;
        }
    }

    duc_info("Starting %s v%d.%d.%d", DUC_COMPOSITOR,
             DUC_VERSION_MAJOR, DUC_VERSION_MINOR, DUC_VERSION_PATCH);

    setup_signals();

    struct duc_server *server = duc_server_create(config_path);
    if (!server) {
        duc_error("Failed to create compositor server");
        return 1;
    }

    global_server = server;

    int ret = duc_server_run(server);

    duc_server_destroy(server);
    global_server = NULL;

    duc_info("%s exited", DUC_COMPOSITOR);
    return ret;
}
