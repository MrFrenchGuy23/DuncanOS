#include "xwayland.h"
#include "workspace.h"
#include "seat.h"
#include "render.h"
#include "ipc.h"
#include <duc-log.h>
#include <stdlib.h>
#include <wlr/xwayland.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/region.h>

static struct duc_view *xwayland_view_create(struct duc_server *server,
                                              struct wlr_xwayland_surface *xsurface) {
    struct duc_view *view = calloc(1, sizeof(struct duc_view));
    if (!view) return NULL;
    view->server = server;
    view->is_xwayland = true;
    view->state = DUC_WINDOW_NORMAL;
    view->mapped = false;
    view->xdg_surface = NULL;

    strncpy(view->title, xsurface->title ? xsurface->title : "", sizeof(view->title) - 1);
    strncpy(view->app_id, xsurface->class ? xsurface->class : "", sizeof(view->app_id) - 1);

    view->scene_tree = wlr_scene_tree_create(&server->scene->tree);
    if (!view->scene_tree) {
        free(view);
        return NULL;
    }

    view->surface = xsurface->surface;
    if (xsurface->surface) {
        wlr_scene_surface_create(view->scene_tree, xsurface->surface);
    }

    // Use same listener pattern as xdg_shell but with xwayland-specific handlers
    // We'll link them inline via wl_signal_add

    return view;
}

static void xwayland_surface_associate_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, xwayland_map);
    struct wlr_xwayland_surface *xsurface = data;
    view->mapped = true;
    view->surface = xsurface->surface;

    if (view->scene_tree && xsurface->surface) {
        wlr_scene_surface_create(view->scene_tree, xsurface->surface);
        wlr_scene_node_set_enabled(&view->scene_tree->node, true);
    }

    struct duc_workspace *ws = duc_workspace_active(view->server->workspace_manager);
    duc_workspace_add_view(ws, view);

    duc_seat_set_focus(view->server->seat, view);
    duc_render_animate_view(view->server, view, true);

    duc_info("XWayland view associated: title='%s' app_id='%s'", view->title, view->app_id);
    duc_ipc_broadcast_window_list(view->server->ipc);
}

static void xwayland_surface_dissociate_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, xwayland_unmap);
    (void)data;
    view->mapped = false;
    if (view->scene_tree) {
        wlr_scene_node_set_enabled(&view->scene_tree->node, false);
    }

    if (view->workspace) {
        duc_workspace_remove_view(view->workspace, view);
    }
    duc_info("XWayland view dissociated: title='%s'", view->title);
    duc_ipc_broadcast_window_list(view->server->ipc);
}

static void xwayland_surface_destroy_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, destroy);
    (void)data;
    duc_info("XWayland view destroyed: title='%s'", view->title);
    wl_list_remove(&view->link);
    wl_list_remove(&view->xwayland_map.link);
    wl_list_remove(&view->xwayland_unmap.link);
    wl_list_remove(&view->destroy.link);
    wl_list_remove(&view->commit.link);
    wl_list_remove(&view->request_fullscreen.link);
    wl_list_remove(&view->set_title.link);
    if (view->scene_tree) {
        wlr_scene_node_destroy(&view->scene_tree->node);
    }
    free(view);
}

static void xwayland_surface_configure_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, commit);
    struct wlr_xwayland_surface_configure_event *event = data;
    struct wlr_xwayland_surface *xs = view->surface ? NULL : NULL;
    (void)xs;
    view->x = event->x;
    view->y = event->y;
    view->width = event->width;
    view->height = event->height;
    wlr_scene_node_set_position(&view->scene_tree->node, view->x, view->y);
}

static void xwayland_surface_request_fullscreen_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, request_fullscreen);
    struct wlr_xwayland_surface *xsurface = data;
    duc_view_set_fullscreen(view, xsurface->fullscreen);
}

static void xwayland_surface_set_title_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, set_title);
    struct wlr_xwayland_surface *xsurface = data;
    strncpy(view->title, xsurface->title ? xsurface->title : "", sizeof(view->title) - 1);
    duc_ipc_broadcast_window_list(view->server->ipc);
}

static void xwayland_surface_set_class_handler(struct wl_listener *listener, void *data) {
    struct duc_view *view = wl_container_of(listener, view, set_app_id);
    struct wlr_xwayland_surface *xsurface = data;
    strncpy(view->app_id, xsurface->class ? xsurface->class : "", sizeof(view->app_id) - 1);
    duc_ipc_broadcast_window_list(view->server->ipc);
}

static void xwayland_new_surface_handler(struct wl_listener *listener, void *data) {
    struct duc_xwayland *xwayland = wl_container_of(listener, xwayland, new_surface);
    struct duc_server *server = xwayland->server;
    struct wlr_xwayland_surface *xsurface = data;

    struct duc_view *view = xwayland_view_create(server, xsurface);
    if (!view) return;

    view->xwayland_map.notify = xwayland_surface_associate_handler;
    wl_signal_add(&xsurface->events.associate, &view->xwayland_map);

    view->xwayland_unmap.notify = xwayland_surface_dissociate_handler;
    wl_signal_add(&xsurface->events.dissociate, &view->xwayland_unmap);

    view->destroy.notify = xwayland_surface_destroy_handler;
    wl_signal_add(&xsurface->events.destroy, &view->destroy);

    view->commit.notify = xwayland_surface_configure_handler;
    wl_signal_add(&xsurface->events.request_configure, &view->commit);

    view->request_fullscreen.notify = xwayland_surface_request_fullscreen_handler;
    wl_signal_add(&xsurface->events.request_fullscreen, &view->request_fullscreen);

    view->set_title.notify = xwayland_surface_set_title_handler;
    wl_signal_add(&xsurface->events.set_title, &view->set_title);

    view->set_app_id.notify = xwayland_surface_set_class_handler;
    wl_signal_add(&xsurface->events.set_class, &view->set_app_id);

    duc_info("New XWayland surface: title='%s' class='%s'", view->title, view->app_id);
}

static void xwayland_ready_handler(struct wl_listener *listener, void *data) {
    struct duc_xwayland *xwayland = wl_container_of(listener, xwayland, ready);
    struct wlr_xwayland *wlr_xwayland = data;
    duc_info("XWayland ready (DISPLAY=%s)", wlr_xwayland->display_name);
    setenv("DISPLAY", wlr_xwayland->display_name, true);
}

struct duc_xwayland *duc_xwayland_create(struct duc_server *server) {
    struct duc_xwayland *xwayland = calloc(1, sizeof(struct duc_xwayland));
    if (!xwayland) return NULL;
    xwayland->server = server;

    xwayland->wlr_xwayland = wlr_xwayland_create(server->display, server->compositor, false);
    if (!xwayland->wlr_xwayland) {
        duc_warn("Failed to create XWayland (may not be available on this system)");
        free(xwayland);
        return NULL;
    }

    xwayland->ready.notify = xwayland_ready_handler;
    wl_signal_add(&xwayland->wlr_xwayland->events.ready, &xwayland->ready);

    xwayland->new_surface.notify = xwayland_new_surface_handler;
    wl_signal_add(&xwayland->wlr_xwayland->events.new_surface, &xwayland->new_surface);

    duc_info("XWayland support enabled");
    return xwayland;
}

void duc_xwayland_destroy(struct duc_xwayland *xwayland) {
    if (!xwayland) return;
    if (xwayland->wlr_xwayland) {
        wl_list_remove(&xwayland->ready.link);
        wl_list_remove(&xwayland->new_surface.link);
        wlr_xwayland_destroy(xwayland->wlr_xwayland);
    }
    free(xwayland);
}
