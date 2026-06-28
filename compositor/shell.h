#ifndef DUC_SHELL_H
#define DUC_SHELL_H

#include "server.h"

struct duc_output;

struct duc_layer_surface {
    struct wl_list link;
    struct duc_server *server;
    struct duc_output *output;
    struct wlr_layer_surface_v1 *wlr_layer_surface;
    struct wlr_scene_tree *scene_tree;
    struct wl_listener destroy;
    struct wl_listener new_popup;
    struct wl_listener commit;
};

struct duc_shell {
    struct duc_server *server;
    struct wl_list layer_surfaces;
    struct wl_listener new_layer_surface;
};

struct duc_shell *duc_shell_create(struct duc_server *server);
void duc_shell_destroy(struct duc_shell *shell);
void duc_shell_arrange(struct duc_shell *shell, struct duc_output *output);

#endif
