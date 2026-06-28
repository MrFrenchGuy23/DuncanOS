#include "xdg_shell.h"
#include "workspace.h"
#include "seat.h"
#include "render.h"
#include "output.h"
#include "ipc.h"
#include <duc-log.h>
#include <stdlib.h>
#include <wlr/types/wlr_xdg_shell.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/region.h>

static void view_begin_destroy(struct duc_view *view) {
    if (!view) return;
    wl_list_remove(&view->link);
    wl_list_remove(&view->destroy.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->request_fullscreen.link);
    wl_list_remove(&view->request_move.link);
    wl_list_remove(&view->request_resize.link);
    wl_list_remove(&view->request_maximize.link);
    wl_list_remove(&view->request_minimize.link);
    wl_list_remove(&view->set_title.link);
    wl_list_remove(&view->set_app_id.link);
    wl_list_remove(&view->new_popup.link);
    if (view->scene_tree) {
        wlr_scene_node_destroy(&view->scene_tree->node);
    }
    free(view);
}

static void view_destroy_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, destroy);
    (void)data;
    duc_info("View destroyed: title='%s'", view->title);
    view_begin_destroy(view);
}

static void view_commit_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, commit);
    (void)data;
    struct wlr_xdg_surface *xdg = view->xdg_surface;
    if (xdg->current.geometry.width != view->width ||
        xdg->current.geometry.height != view->height) {
        view->width = xdg->current.geometry.width;
        view->height = xdg->current.geometry.height;
    }
}

static void view_request_fullscreen_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, request_fullscreen);
    bool fullscreen = *(bool *)data;
    duc_view_set_fullscreen(view, fullscreen);
}

static void view_request_move_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, request_move);
    (void)data;
    duc_seat_begin_move(view->server->seat, view);
}

static void view_request_resize_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, request_resize);
    struct wlr_xdg_toplevel_resize_event *event = data;
    duc_seat_begin_resize(view->server->seat, view, event->edges);
}

static void view_request_maximize_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, request_maximize);
    (void)data;
    duc_view_set_maximized(view, view->xdg_surface->toplevel->requested.maximized);
}

static void view_request_minimize_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, request_minimize);
    (void)data;
    duc_view_set_minimized(view, view->xdg_surface->toplevel->requested.minimized);
}

static void view_set_title_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, set_title);
    (void)data;
    strncpy(view->title, view->xdg_surface->toplevel->title, sizeof(view->title) - 1);
    duc_info("View title changed: '%s'", view->title);
    duc_ipc_broadcast_window_list(view->server->ipc);
}

static void view_set_app_id_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, set_app_id);
    (void)data;
    strncpy(view->app_id, view->xdg_surface->toplevel->app_id, sizeof(view->app_id) - 1);
    duc_ipc_broadcast_window_list(view->server->ipc);
}

static void view_new_popup_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, new_popup);
    struct wlr_xdg_popup *popup = data;
    if (view->scene_tree) {
        wlr_scene_xdg_surface_create(view->scene_tree, popup->base);
    }
}

static void new_xdg_surface_handler(struct wl_listener *listener, void *data) {
    struct duc_xdg_shell *xdg_shell = wl_container_of(listener, xdg_shell, new_surface);
    struct duc_server *server = xdg_shell->server;
    struct wlr_xdg_surface *xdg_surface = data;

    if (xdg_surface->role == WLR_XDG_SURFACE_ROLE_POPUP) {
        struct wlr_xdg_surface *parent = wlr_xdg_surface_try_from_wlr_surface(
            xdg_surface->popup->parent);
        if (parent && parent->data) {
            struct duc_view *parent_view = parent->data;
            wlr_scene_xdg_surface_create(parent_view->scene_tree, xdg_surface);
        }
        return;
    }

    struct duc_view *view = calloc(1, sizeof(struct duc_view));
    if (!view) return;
    view->server = server;
    view->xdg_surface = xdg_surface;
    view->surface = xdg_surface->surface;
    view->state = DUC_WINDOW_NORMAL;
    view->mapped = true;
    view->minimized = false;
    view->is_xwayland = false;
    xdg_surface->data = view;

    if (xdg_surface->toplevel) {
        strncpy(view->title, xdg_surface->toplevel->title ? xdg_surface->toplevel->title : "",
                sizeof(view->title) - 1);
        strncpy(view->app_id, xdg_surface->toplevel->app_id ? xdg_surface->toplevel->app_id : "",
                sizeof(view->app_id) - 1);
    }

    view->scene_tree = wlr_scene_xdg_surface_create(&server->scene->tree, xdg_surface);
    if (!view->scene_tree) {
        free(view);
        return;
    }

    view->destroy.notify = view_destroy_handler;
    wl_signal_add(&xdg_surface->events.destroy, &view->destroy);

    view->commit.notify = view_commit_handler;
    wl_signal_add(&xdg_surface->surface->events.commit, &view->commit);

    view->request_fullscreen.notify = view_request_fullscreen_handler;
    wl_signal_add(&xdg_surface->toplevel->events.request_fullscreen, &view->request_fullscreen);

    view->request_move.notify = view_request_move_handler;
    wl_signal_add(&xdg_surface->toplevel->events.request_move, &view->request_move);

    view->request_resize.notify = view_request_resize_handler;
    wl_signal_add(&xdg_surface->toplevel->events.request_resize, &view->request_resize);

    view->request_maximize.notify = view_request_maximize_handler;
    wl_signal_add(&xdg_surface->toplevel->events.request_maximize, &view->request_maximize);

    view->request_minimize.notify = view_request_minimize_handler;
    wl_signal_add(&xdg_surface->toplevel->events.request_minimize, &view->request_minimize);

    view->set_title.notify = view_set_title_handler;
    wl_signal_add(&xdg_surface->toplevel->events.set_title, &view->set_title);

    view->set_app_id.notify = view_set_app_id_handler;
    wl_signal_add(&xdg_surface->toplevel->events.set_app_id, &view->set_app_id);

    view->new_popup.notify = view_new_popup_handler;
    wl_signal_add(&xdg_surface->events.new_popup, &view->new_popup);

    struct duc_workspace *ws = duc_workspace_active(server->workspace_manager);
    duc_workspace_add_view(ws, view);
    duc_seat_set_focus(server->seat, view);

    duc_info("New xdg_surface: title='%s' app_id='%s'", view->title, view->app_id);
}

struct duc_xdg_shell *duc_xdg_shell_create(struct duc_server *server) {
    struct duc_xdg_shell *xdg = calloc(1, sizeof(struct duc_xdg_shell));
    if (!xdg) return NULL;
    xdg->server = server;

    xdg->new_surface.notify = new_xdg_surface_handler;
    wl_signal_add(&server->wlr_xdg_shell->events.new_surface, &xdg->new_surface);

    return xdg;
}

void duc_xdg_shell_destroy(struct duc_xdg_shell *xdg) {
    if (!xdg) return;
    wl_list_remove(&xdg->new_surface.link);
    free(xdg);
}

void duc_view_activate(struct duc_view *view, bool activate) {
    if (!view || !view->xdg_surface) return;
    if (activate) {
        wlr_xdg_toplevel_set_activated(view->xdg_surface->toplevel, true);
        wlr_scene_node_raise_to_top(&view->scene_tree->node);
    } else {
        wlr_xdg_toplevel_set_activated(view->xdg_surface->toplevel, false);
    }
}

void duc_view_close(struct duc_view *view) {
    if (!view || !view->xdg_surface) return;
    wlr_xdg_toplevel_send_close(view->xdg_surface->toplevel);
}

void duc_view_set_fullscreen(struct duc_view *view, bool fullscreen) {
    if (!view || !view->xdg_surface) return;
    if (fullscreen) {
        view->state = DUC_WINDOW_FULLSCREEN;
        struct duc_output *output;
        wl_list_for_each(output, &view->server->output_manager->outputs, link) {
            if (output->wlr_output) {
                wlr_xdg_toplevel_set_fullscreen(view->xdg_surface->toplevel, true);
                wlr_scene_node_set_position(&view->scene_tree->node, 0, 0);
                break;
            }
        }
    } else {
        view->state = DUC_WINDOW_NORMAL;
        wlr_xdg_toplevel_set_fullscreen(view->xdg_surface->toplevel, false);
    }
}

void duc_view_set_maximized(struct duc_view *view, bool maximized) {
    if (!view || !view->xdg_surface) return;
    view->state = maximized ? DUC_WINDOW_MAXIMIZED : DUC_WINDOW_NORMAL;
    wlr_xdg_toplevel_set_maximized(view->xdg_surface->toplevel, maximized);
}

void duc_view_set_minimized(struct duc_view *view, bool minimized) {
    if (!view) return;
    view->minimized = minimized;
    if (minimized) {
        wlr_scene_node_set_enabled(&view->scene_tree->node, false);
    } else {
        wlr_scene_node_set_enabled(&view->scene_tree->node, true);
    }
}

void duc_view_center(struct duc_view *view) {
    if (!view || !view->xdg_surface) return;
    struct duc_output *output = NULL;
    wl_list_for_each(output, &view->server->output_manager->outputs, link) {
        if (output->wlr_output) break;
    }
    if (!output) return;
    int ow = output->wlr_output->width;
    int oh = output->wlr_output->height;
    int w = view->xdg_surface->current.geometry.width;
    int h = view->xdg_surface->current.geometry.height;
    if (w <= 0) w = 1024;
    if (h <= 0) h = 768;
    view->x = (ow - w) / 2;
    view->y = (oh - h) / 2;
    wlr_scene_node_set_position(&view->scene_tree->node, view->x, view->y);
}

struct duc_view *duc_view_at(struct duc_server *server, double lx, double ly,
                             struct wlr_surface **surface, double *sx, double *sy) {
    struct wlr_scene_node *node = wlr_scene_node_at(
        &server->scene->tree.node, lx, ly, sx, sy);
    if (!node || !node->data) return NULL;
    struct wlr_xdg_surface *xdg = node->data;
    if (!xdg || xdg->role != WLR_XDG_SURFACE_ROLE_TOPLEVEL) return NULL;
    struct duc_view *view = xdg->data;
    if (view && view->xdg_surface == xdg) {
        *surface = wlr_xdg_surface_surface_at(xdg, *sx, *sy, sx, sy);
        return *surface ? view : NULL;
    }
    return NULL;
}
