#ifndef DUC_OUTPUT_H
#define DUC_OUTPUT_H

#include "server.h"

struct duc_output {
    struct wl_list link;
    struct duc_server *server;
    struct wlr_output *wlr_output;
    struct wlr_scene_output *scene_output;
    struct wl_listener commit;
    struct wl_listener destroy;
    struct wl_listener request_state;
    struct wlr_scene_tree *scene_tree;
    struct wlr_scene_rect *bg_rect;
};

struct duc_output_manager {
    struct duc_server *server;
    struct wl_list outputs;
    struct wl_listener new_output;
};

struct duc_output_manager *duc_output_manager_create(struct duc_server *server);
void duc_output_manager_destroy(struct duc_output_manager *manager);
struct duc_output *duc_output_from_wlr_output(struct duc_output_manager *manager, struct wlr_output *wlr_output);

#endif
