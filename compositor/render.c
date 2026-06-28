#include "render.h"
#include "output.h"
#include "config.h"
#include "workspace.h"
#include <duc-log.h>
#include <math.h>
#include <stdlib.h>
#include <wlr/render/wlr_renderer.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/region.h>

static int animation_frame_handler(void *data) {
    struct duc_animation *anim = data;
    if (!anim->running) return 0;

    anim->elapsed += 16.0f / 1000.0f;
    float t = anim->elapsed / anim->duration;
    if (t >= 1.0f) t = 1.0f;

    duc_render_schedule_frame(anim->view ? anim->view->server : NULL);

    if (t >= 1.0f) {
        anim->running = false;
        if (anim->user_data) {
            void (*cb)(struct duc_animation *) = anim->user_data;
            cb(anim);
        }
        return 0;
    }

    return 1;
}

static int render_frame_handler(void *data) {
    struct duc_render *render = data;
    if (!render->server->running) return 0;

    struct duc_output *output;
    wl_list_for_each(output, &render->server->output_manager->outputs, link) {
        struct wlr_scene_output *scene_output = output->scene_output;
        if (!scene_output) continue;

        struct wlr_output *wlr_output = output->wlr_output;
        if (!wlr_output->enabled) continue;

        wlr_scene_output_commit(scene_output, NULL);

        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        wlr_scene_output_send_frame_done(scene_output, &now);
    }

    return 0;
}

struct duc_render *duc_render_create(struct duc_server *server) {
    struct duc_render *render = calloc(1, sizeof(struct duc_render));
    if (!render) return NULL;
    render->server = server;
    wl_list_init(&render->animations);
    render->wallpaper = NULL;
    render->wallpaper_tree = NULL;

    render->wallpaper_tree = wlr_scene_tree_create(&server->scene->tree);
    if (render->wallpaper_tree) {
        wlr_scene_node_set_position(&render->wallpaper_tree->node, 0, 0);
        wlr_scene_node_lower_to_bottom(&render->wallpaper_tree->node);
    }

    duc_info("Render subsystem initialized");
    return render;
}

void duc_render_destroy(struct duc_render *render) {
    if (!render) return;
    struct duc_animation *anim, *tmp;
    wl_list_for_each_safe(anim, tmp, &render->animations, link) {
        wl_list_remove(&anim->link);
        free(anim);
    }
    if (render->wallpaper_tree) {
        wlr_scene_node_destroy(&render->wallpaper_tree->node);
    }
    if (render->frame_timer) {
        wl_event_source_remove(render->frame_timer);
    }
    free(render);
}

void duc_render_schedule_frame(struct duc_server *server) {
    if (!server || !server->render) return;

    struct duc_render *render = server->render;
    if (render->frame_timer) {
        wl_event_source_remove(render->frame_timer);
    }

    render->frame_timer = wl_event_loop_add_timer(server->loop,
        render_frame_handler, render);
    if (render->frame_timer) {
        wl_event_source_timer_update(render->frame_timer, 1);
    }

    struct duc_output *output;
    wl_list_for_each(output, &server->output_manager->outputs, link) {
        if (output->wlr_output && output->wlr_output->enabled) {
            wlr_output_schedule_frame(output->wlr_output);
        }
    }
}

void duc_render_animate_view(struct duc_server *server, struct duc_view *view, bool open) {
    if (!server || !view) return;
    if (server->config->animation_level == DUC_ANIM_NONE) return;

    struct duc_animation *anim = calloc(1, sizeof(struct duc_animation));
    if (!anim) return;
    anim->view = view;

    if (open) {
        anim->from_scale = 0.8f;
        anim->to_scale = 1.0f;
        anim->from_alpha = 0.0f;
        anim->to_alpha = 1.0f;
        anim->duration = 0.2f;
    } else {
        anim->from_scale = 1.0f;
        anim->to_scale = 0.8f;
        anim->from_alpha = 1.0f;
        anim->to_alpha = 0.0f;
        anim->duration = 0.15f;
    }

    if (server->config->animation_level == DUC_ANIM_ESSENTIAL) {
        anim->duration = 0.1f;
    }

    anim->elapsed = 0.0f;
    anim->running = true;
    wl_list_insert(&server->render->animations, &anim->link);

    duc_render_schedule_frame(server);
}

void duc_render_set_wallpaper(struct duc_server *server, const char *path) {
    if (!server || !path || !path[0]) return;
    struct duc_render *render = server->render;
    if (!render || !render->wallpaper_tree) return;

    if (render->wallpaper) {
        wlr_scene_node_destroy(render->wallpaper);
        render->wallpaper = NULL;
    }

    struct wlr_scene_rect *rect = wlr_scene_rect_create(render->wallpaper_tree, 1920, 1080, (float[4]){0.1f, 0.1f, 0.15f, 1.0f});
    render->wallpaper = rect ? &rect->node : NULL;
    if (render->wallpaper) {
        wlr_scene_node_set_position(render->wallpaper, 0, 0);
        wlr_scene_node_lower_to_bottom(&render->wallpaper_tree->node);
        duc_info("Wallpaper set (fallback): %s", path);
    }
}
