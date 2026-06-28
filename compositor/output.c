#include "output.h"
#include "seat.h"
#include "shell.h"
#include "render.h"
#include "workspace.h"
#include <duc-log.h>
#include <stdlib.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/util/region.h>

static void output_commit_handler(struct wl_listener *listener, void *data) {
    struct duc_output *output = wl_container_of(listener, output, commit);
    struct wlr_output_event_commit *event = data;
    if (event->state->committed & WLR_OUTPUT_STATE_MODE) {
        duc_info("Output %s mode: %dx%d", output->wlr_output->name,
                 event->state->mode->width, event->state->mode->height);
        duc_shell_arrange(output->server->shell, output);
    }
}

static void output_request_state_handler(struct wl_listener *listener, void *data) {
    struct duc_output *output = wl_container_of(listener, output, request_state);
    const struct wlr_output_event_request_state *event = data;
    wlr_output_commit_state(output->wlr_output, event->state);
}

static void output_destroy_handler(struct wl_listener *listener, void *data) {
    struct duc_output *output = wl_container_of(listener, output, destroy);
    duc_info("Output %s removed", output->wlr_output->name);
    wl_list_remove(&output->link);
    wl_list_remove(&output->commit.link);
    wl_list_remove(&output->destroy.link);
    wl_list_remove(&output->request_state.link);
    free(output);
}

static void new_output_handler(struct wl_listener *listener, void *data) {
    struct duc_output_manager *manager = wl_container_of(listener, manager, new_output);
    struct duc_server *server = manager->server;
    struct wlr_output *wlr_output = data;

    struct duc_output *output = calloc(1, sizeof(struct duc_output));
    if (!output) return;
    output->server = server;
    output->wlr_output = wlr_output;
    wl_list_insert(&manager->outputs, &output->link);

    output->commit.notify = output_commit_handler;
    wl_signal_add(&wlr_output->events.commit, &output->commit);

    output->request_state.notify = output_request_state_handler;
    wl_signal_add(&wlr_output->events.request_state, &output->request_state);

    output->destroy.notify = output_destroy_handler;
    wl_signal_add(&wlr_output->events.destroy, &output->destroy);

    struct wlr_output_state state;
    wlr_output_state_init(&state);
    struct wlr_output_mode *preferred = wlr_output_preferred_mode(wlr_output);
    if (preferred) {
        wlr_output_state_set_mode(&state, preferred);
    }
    wlr_output_commit_state(wlr_output, &state);
    wlr_output_state_finish(&state);

    output->scene_output = wlr_scene_output_create(server->scene, wlr_output);
    if (!output->scene_output) {
        duc_error("Failed to create scene output for %s", wlr_output->name);
        return;
    }

    wlr_output_set_name(wlr_output, wlr_output->name);

    output->scene_tree = wlr_scene_tree_create(&server->scene->tree);
    if (output->scene_tree) {
        const float bg_color[] = {0x28/255.0f, 0x28/255.0f, 0x28/255.0f, 1.0f};
        output->bg_rect = wlr_scene_rect_create(output->scene_tree,
            wlr_output->width, wlr_output->height, bg_color);
        if (output->bg_rect) {
            wlr_scene_node_set_position(&output->bg_rect->node, 0, 0);
        }
    }

    struct wlr_output_layout_output *lo = wlr_output_layout_add_auto(server->output_layout, wlr_output);
    wlr_scene_output_layout_add_output(server->scene_layout, lo, output->scene_output);

    duc_info("New output: %s %dx%d@%d", wlr_output->name,
             wlr_output->width, wlr_output->height, wlr_output->refresh);
}

struct duc_output_manager *duc_output_manager_create(struct duc_server *server) {
    struct duc_output_manager *manager = calloc(1, sizeof(struct duc_output_manager));
    if (!manager) return NULL;
    manager->server = server;
    wl_list_init(&manager->outputs);

    manager->new_output.notify = new_output_handler;
    wl_signal_add(&server->backend->events.new_output, &manager->new_output);

    return manager;
}

void duc_output_manager_destroy(struct duc_output_manager *manager) {
    if (!manager) return;
    wl_list_remove(&manager->new_output.link);
    struct duc_output *output, *tmp;
    wl_list_for_each_safe(output, tmp, &manager->outputs, link) {
        wl_list_remove(&output->link);
        wl_list_remove(&output->commit.link);
        wl_list_remove(&output->destroy.link);
        wl_list_remove(&output->request_state.link);
        free(output);
    }
    free(manager);
}

struct duc_output *duc_output_from_wlr_output(struct duc_output_manager *manager,
                                              struct wlr_output *wlr_output) {
    struct duc_output *output;
    wl_list_for_each(output, &manager->outputs, link) {
        if (output->wlr_output == wlr_output) return output;
    }
    return NULL;
}
