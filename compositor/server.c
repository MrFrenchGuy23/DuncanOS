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
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <wlr/util/log.h>

static void wlr_log_handler(enum wlr_log_importance importance, const char *fmt, va_list args) {
    static char buf[2048];
    vsnprintf(buf, sizeof(buf), fmt, args);
    int level = DUC_LOG_DEBUG;
    if (importance == WLR_ERROR) level = DUC_LOG_ERROR;
    else if (importance == WLR_INFO) level = DUC_LOG_INFO;
    else if (importance >= WLR_DEBUG) level = DUC_LOG_DEBUG;
    else level = DUC_LOG_WARN;
    duc_log(level, "[wlr] %s", buf);
}

static void handle_server_destroy(struct wl_listener *listener, void *data) {
    struct duc_server *server = wl_container_of(listener, server, destroy);
    server->running = false;
    wl_display_terminate(server->display);
}

struct duc_server *duc_server_create(const char *config_path) {
    struct duc_server *server = calloc(1, sizeof(struct duc_server));
    if (!server) return NULL;

    wlr_log_init(WLR_DEBUG, wlr_log_handler);

    server->config = duc_config_create(config_path);
    if (!server->config) {
        duc_error("Failed to load config");
        free(server);
        return NULL;
    }

    server->display = wl_display_create();
    if (!server->display) {
        duc_error("Failed to create display");
        goto error;
    }

    server->loop = wl_display_get_event_loop(server->display);

    server->backend = wlr_backend_autocreate(server->loop, NULL);
    if (!server->backend) {
        duc_error("Failed to create backend");
        goto error;
    }

    server->renderer = wlr_renderer_autocreate(server->backend);
    if (!server->renderer) {
        duc_error("Failed to create renderer");
        goto error;
    }

    if (!wlr_renderer_init_wl_display(server->renderer, server->display)) {
        duc_error("Failed to init renderer wl display");
        goto error;
    }

    server->compositor = wlr_compositor_create(server->display, 5, server->renderer);

    server->scene = wlr_scene_create();
    if (!server->scene) {
        duc_error("Failed to create scene");
        goto error;
    }

    server->output_layout = wlr_output_layout_create(server->display);
    if (!server->output_layout) {
        duc_error("Failed to create output layout");
        goto error;
    }

    server->scene_layout = wlr_scene_attach_output_layout(server->scene, server->output_layout);
    if (!server->scene_layout) {
        duc_error("Failed to attach scene output layout");
        goto error;
    }

    server->wlr_seat = wlr_seat_create(server->display, "seat0");
    if (!server->wlr_seat) {
        duc_error("Failed to create seat");
        goto error;
    }

    server->wlr_xdg_shell = wlr_xdg_shell_create(server->display, 5);
    if (!server->wlr_xdg_shell) {
        duc_error("Failed to create xdg shell");
        goto error;
    }

    server->layer_shell = wlr_layer_shell_v1_create(server->display, 5);
    if (!server->layer_shell) {
        duc_warn("Failed to create layer shell");
    }

    server->idle_notifier = wlr_idle_notifier_v1_create(server->display);
    server->idle_inhibitor = wlr_idle_inhibit_v1_create(server->display);

    server->screencopy = wlr_screencopy_manager_v1_create(server->display);
    server->pointer_gestures = wlr_pointer_gestures_v1_create(server->display);
    server->presentation = wlr_presentation_create(server->display, server->backend, 1);

    // Build IPC socket path
    uid_t uid = getuid();
    snprintf(server->ipc_socket_path, sizeof(server->ipc_socket_path),
             "/run/user/%u/duc/compositor.sock", uid);

    // Create sub-managers
    server->output_manager = duc_output_manager_create(server);
    server->input_manager = duc_input_manager_create(server);
    server->seat = duc_seat_create(server);
    server->workspace_manager = duc_workspace_manager_create(server,
        server->config->num_workspaces);
    server->xdg_shell = duc_xdg_shell_create(server);

    if (server->config->enable_xwayland) {
        server->xwayland = duc_xwayland_create(server);
    }

    server->shell = duc_shell_create(server);
    server->idle = duc_idle_create(server, server->config->idle_timeout);
    server->render = duc_render_create(server);
    server->ipc = duc_ipc_create(server, server->ipc_socket_path);

    server->destroy.notify = handle_server_destroy;
    wl_display_add_destroy_listener(server->display, &server->destroy);

    // Wayland socket
    const char *socket = wl_display_add_socket_auto(server->display);
    if (!socket) {
        duc_error("Failed to add Wayland socket");
        goto error;
    }
    strncpy(server->socket_name, socket, sizeof(server->socket_name) - 1);
    duc_info("Wayland socket: %s", socket);

    duc_info("%s initialized successfully", DUC_COMPOSITOR);
    return server;

error:
    duc_server_destroy(server);
    return NULL;
}

void duc_server_destroy(struct duc_server *server) {
    if (!server) return;

    if (server->ipc) duc_ipc_destroy(server->ipc);
    if (server->render) duc_render_destroy(server->render);
    if (server->idle) duc_idle_destroy(server->idle);
    if (server->shell) duc_shell_destroy(server->shell);
    if (server->xwayland) duc_xwayland_destroy(server->xwayland);
    if (server->xdg_shell) duc_xdg_shell_destroy(server->xdg_shell);
    if (server->workspace_manager) duc_workspace_manager_destroy(server->workspace_manager);
    if (server->seat) duc_seat_destroy(server->seat);
    if (server->input_manager) duc_input_manager_destroy(server->input_manager);
    if (server->output_manager) duc_output_manager_destroy(server->output_manager);

    if (server->scene) wlr_scene_node_destroy(&server->scene->tree.node);
    if (server->output_layout) wlr_output_layout_destroy(server->output_layout);
    if (server->display) wl_display_destroy(server->display);

    if (server->config) duc_config_destroy(server->config);
    free(server);
}

int duc_server_run(struct duc_server *server) {
    if (!server) return 1;

    if (!wlr_backend_start(server->backend)) {
        duc_error("Failed to start backend");
        return 1;
    }

    setenv("WAYLAND_DISPLAY", server->socket_name, true);
    duc_info("Running compositor on %s", server->socket_name);

    server->running = true;
    wl_display_run(server->display);

    return 0;
}

void duc_server_terminate(struct duc_server *server) {
    if (!server) return;
    server->running = false;
    wl_display_terminate(server->display);
}
