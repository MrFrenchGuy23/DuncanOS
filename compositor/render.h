#ifndef DUC_RENDER_H
#define DUC_RENDER_H

#include "server.h"
#include "xdg_shell.h"

struct duc_animation {
    struct wl_list link;
    struct duc_view *view;
    float from_scale, to_scale;
    float from_alpha, to_alpha;
    float duration;
    float elapsed;
    bool running;
    void *user_data;
};

struct duc_render {
    struct duc_server *server;
    struct wl_list animations;
    struct wlr_scene_node *wallpaper;
    struct wlr_scene_tree *wallpaper_tree;
    struct wl_event_source *frame_timer;
};

struct duc_render *duc_render_create(struct duc_server *server);
void duc_render_destroy(struct duc_render *render);
void duc_render_schedule_frame(struct duc_server *server);
void duc_render_animate_view(struct duc_server *server, struct duc_view *view, bool open);
void duc_render_set_wallpaper(struct duc_server *server, const char *path);

#endif
