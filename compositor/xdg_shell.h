#ifndef DUC_XDG_SHELL_H
#define DUC_XDG_SHELL_H

#include "server.h"
#include <duncanos.h>

struct duc_workspace;

struct duc_view {
    struct wl_list link;
    struct duc_server *server;
    struct duc_workspace *workspace;
    struct wlr_xdg_surface *xdg_surface;
    struct wlr_scene_tree *scene_tree;
    struct wlr_surface *surface;
    int x, y;
    int width, height;
    enum duc_window_state state;
    bool mapped;
    bool minimized;
    bool is_xwayland;
    int last_workspace_id;
    char title[256];
    char app_id[128];

    struct wl_listener destroy;
    struct wl_listener commit;
    struct wl_listener xwayland_map;
    struct wl_listener xwayland_unmap;
    struct wl_listener request_fullscreen;
    struct wl_listener request_move;
    struct wl_listener request_resize;
    struct wl_listener request_maximize;
    struct wl_listener request_minimize;
    struct wl_listener set_title;
    struct wl_listener set_app_id;
    struct wl_listener new_popup;
};

struct duc_xdg_shell {
    struct duc_server *server;
    struct wl_listener new_surface;
};

struct duc_xdg_shell *duc_xdg_shell_create(struct duc_server *server);
void duc_xdg_shell_destroy(struct duc_xdg_shell *xdg);
void duc_view_activate(struct duc_view *view, bool activate);
void duc_view_close(struct duc_view *view);
void duc_view_set_fullscreen(struct duc_view *view, bool fullscreen);
void duc_view_set_maximized(struct duc_view *view, bool maximized);
void duc_view_set_minimized(struct duc_view *view, bool minimized);
void duc_view_center(struct duc_view *view);
struct duc_view *duc_view_at(struct duc_server *server, double lx, double ly, struct wlr_surface **surface, double *sx, double *sy);

#endif
