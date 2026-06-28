#include "shell.h"
#include "output.h"
#include <duc-log.h>
#include <stdlib.h>
#include <wlr/types/wlr_layer_shell_v1.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/region.h>

static void layer_surface_destroy_handler(struct wl_listener *listener, void *data) {
    struct duc_layer_surface *ls = wl_container_of(listener, ls, destroy);
    (void)data;
    duc_info("Layer surface destroyed: %s", ls->wlr_layer_surface->namespace);
    wl_list_remove(&ls->link);
    wl_list_remove(&ls->destroy.link);
    wl_list_remove(&ls->new_popup.link);
    wl_list_remove(&ls->commit.link);
    if (ls->scene_tree) {
        wlr_scene_node_destroy(&ls->scene_tree->node);
    }
    free(ls);
}

static void layer_surface_new_popup_handler(struct wl_listener *listener, void *data) {
    struct duc_layer_surface *ls = wl_container_of(listener, ls, new_popup);
    struct wlr_xdg_popup *popup = data;
    if (ls->scene_tree) {
        wlr_scene_xdg_surface_create(ls->scene_tree, popup->base);
    }
}

static void layer_surface_commit_handler(struct wl_listener *listener, void *data) {
    struct duc_layer_surface *ls = wl_container_of(listener, ls, commit);
    (void)data;
    if (ls->wlr_layer_surface->current.committed != 0) {
        duc_shell_arrange(ls->server->shell, ls->output);
    }
}

static struct duc_output *output_for_layer_surface(struct duc_server *server,
                                                    struct wlr_layer_surface_v1 *ls) {
    struct wlr_output *wlr_output = ls->output;
    if (!wlr_output) {
        struct duc_output *out;
        wl_list_for_each(out, &server->output_manager->outputs, link) {
            return out;
        }
        return NULL;
    }
    return duc_output_from_wlr_output(server->output_manager, wlr_output);
}

static void new_layer_surface_handler(struct wl_listener *listener, void *data) {
    struct duc_shell *shell = wl_container_of(listener, shell, new_layer_surface);
    struct duc_server *server = shell->server;
    struct wlr_layer_surface_v1 *wlr_layer_surface = data;

    if (!wlr_layer_surface->output) {
        struct duc_output *first;
        wl_list_for_each(first, &server->output_manager->outputs, link) {
            wlr_layer_surface->output = first->wlr_output;
            break;
        }
    }

    struct duc_output *output = output_for_layer_surface(server, wlr_layer_surface);
    if (!output) {
        duc_warn("No output for layer surface");
        wlr_layer_surface_v1_destroy(wlr_layer_surface);
        return;
    }

    struct duc_layer_surface *ls = calloc(1, sizeof(struct duc_layer_surface));
    if (!ls) return;
    ls->server = server;
    ls->output = output;
    ls->wlr_layer_surface = wlr_layer_surface;
    wl_list_insert(&shell->layer_surfaces, &ls->link);

    struct wlr_scene_layer_surface_v1 *scene_layer =
        wlr_scene_layer_surface_v1_create(&server->scene->tree, wlr_layer_surface);
    if (!scene_layer) {
        free(ls);
        return;
    }
    ls->scene_tree = scene_layer->tree;

    ls->destroy.notify = layer_surface_destroy_handler;
    wl_signal_add(&wlr_layer_surface->events.destroy, &ls->destroy);

    ls->new_popup.notify = layer_surface_new_popup_handler;
    wl_signal_add(&wlr_layer_surface->events.new_popup, &ls->new_popup);

    ls->commit.notify = layer_surface_commit_handler;
    wl_signal_add(&wlr_layer_surface->surface->events.commit, &ls->commit);

    duc_info("New layer surface: namespace=%s layer=%d output=%s",
             wlr_layer_surface->namespace, wlr_layer_surface->current.layer,
             output->wlr_output->name);
}

static int arrange_layer_surfaces_on_output(struct duc_shell *shell,
                                            struct duc_output *output) {
    struct duc_server *server = shell->server;
    struct wlr_output *wlr_output = output->wlr_output;
    int width = wlr_output->width;
    int height = wlr_output->height;

    struct wlr_box usable = { .x = 0, .y = 0, .width = width, .height = height };

    struct duc_layer_surface *ls;
    wl_list_for_each_reverse(ls, &shell->layer_surfaces, link) {
        struct wlr_layer_surface_v1 *l = ls->wlr_layer_surface;
        if (ls->output != output || !l->initialized) continue;

        struct wlr_layer_surface_v1_state state = l->current;
        int w = state.desired_width > 0 ? state.desired_width : width;
        int h = state.desired_height > 0 ? state.desired_height : height;

        uint32_t anchor = state.anchor;
        int margins = 0;
        int x = 0, y = 0;

        if (anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP) {
            y = usable.y + state.margin.top;
        } else if (anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM) {
            y = usable.y + usable.height - h - state.margin.bottom;
        } else {
            y = usable.y + (usable.height - h) / 2;
        }

        if (anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT) {
            x = usable.x + state.margin.left;
        } else if (anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT) {
            x = usable.x + usable.width - w - state.margin.right;
        } else {
            x = usable.x + (usable.width - w) / 2;
        }

        wlr_scene_node_set_position(&ls->scene_tree->node, x, y);

        wlr_layer_surface_v1_configure(l, w, h);

        if (state.exclusive_zone > 0) {
            bool left = anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT;
            bool right = anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT;
            bool top = anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP;
            bool bottom = anchor & ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM;

            if (top && !bottom) {
                usable.y += state.exclusive_zone + state.margin.top;
                usable.height -= state.exclusive_zone + state.margin.top;
            } else if (bottom && !top) {
                usable.height -= state.exclusive_zone + state.margin.bottom;
            } else if (left && !right) {
                usable.x += state.exclusive_zone + state.margin.left;
                usable.width -= state.exclusive_zone + state.margin.left;
            } else if (right && !left) {
                usable.width -= state.exclusive_zone + state.margin.right;
            }
        }
    }

    return 0;
}

struct duc_shell *duc_shell_create(struct duc_server *server) {
    struct duc_shell *shell = calloc(1, sizeof(struct duc_shell));
    if (!shell) return NULL;
    shell->server = server;
    wl_list_init(&shell->layer_surfaces);

    shell->new_layer_surface.notify = new_layer_surface_handler;
    wl_signal_add(&server->layer_shell->events.new_surface, &shell->new_layer_surface);

    return shell;
}

void duc_shell_destroy(struct duc_shell *shell) {
    if (!shell) return;
    wl_list_remove(&shell->new_layer_surface.link);
    struct duc_layer_surface *ls, *tmp;
    wl_list_for_each_safe(ls, tmp, &shell->layer_surfaces, link) {
        wl_list_remove(&ls->link);
        wl_list_remove(&ls->destroy.link);
        wl_list_remove(&ls->new_popup.link);
        wl_list_remove(&ls->commit.link);
        free(ls);
    }
    free(shell);
}

void duc_shell_arrange(struct duc_shell *shell, struct duc_output *output) {
    if (!shell || !output) return;
    arrange_layer_surfaces_on_output(shell, output);
}
