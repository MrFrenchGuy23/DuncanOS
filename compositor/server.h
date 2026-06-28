#ifndef DUC_SERVER_H
#define DUC_SERVER_H

#include <stdbool.h>
#include <wayland-server-core.h>
#include <wlr/backend.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_compositor.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_output_layout.h>
#include <wlr/types/wlr_seat.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_idle_notify_v1.h>
#include <wlr/types/wlr_idle_inhibit_v1.h>
#include <wlr/types/wlr_screencopy_v1.h>
#include <wlr/types/wlr_pointer_gestures_v1.h>
#include <wlr/types/wlr_presentation_time.h>

struct duc_output_manager;
struct duc_input_manager;
struct duc_seat;
struct duc_workspace_manager;
struct duc_xdg_shell;
struct duc_xwayland;
struct duc_shell;
struct duc_idle;
struct duc_render;
struct duc_ipc;
struct duc_config;
struct duc_view;
struct duc_workspace;
struct duc_output;

struct duc_server {
    struct wl_display *display;
    struct wl_event_loop *loop;
    struct wlr_backend *backend;
    struct wlr_renderer *renderer;
    struct wlr_compositor *compositor;
    struct wlr_scene *scene;
    struct wlr_scene_output_layout *scene_layout;
    struct wlr_output_layout *output_layout;
    struct wlr_seat *wlr_seat;
    struct duc_config *config;
    struct duc_output_manager *output_manager;
    struct duc_input_manager *input_manager;
    struct duc_seat *seat;
    struct duc_workspace_manager *workspace_manager;
    struct duc_xdg_shell *xdg_shell;
    struct duc_xwayland *xwayland;
    struct duc_shell *shell;
    struct duc_idle *idle;
    struct duc_render *render;
    struct duc_ipc *ipc;
    struct wlr_xdg_shell *wlr_xdg_shell;
    struct wlr_layer_shell_v1 *layer_shell;
    struct wlr_idle_notifier_v1 *idle_notifier;
    struct wlr_idle_inhibit_manager_v1 *idle_inhibitor;
    struct wlr_screencopy_manager_v1 *screencopy;
    struct wlr_pointer_gestures_v1 *pointer_gestures;
    struct wlr_presentation *presentation;
    char ipc_socket_path[108];
    char socket_name[256];
    bool running;
    struct wl_listener destroy;
};

struct duc_server *duc_server_create(const char *config_path);
void duc_server_destroy(struct duc_server *server);
int duc_server_run(struct duc_server *server);
void duc_server_terminate(struct duc_server *server);

#endif
