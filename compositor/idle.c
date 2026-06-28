#include "idle.h"
#include "output.h"
#include <duc-log.h>
#include <stdlib.h>
#include <wlr/types/wlr_idle_notify_v1.h>
#include <wlr/types/wlr_output.h>
#include <wlr/types/wlr_scene.h>

static int idle_timeout_handler(void *data) {
    struct duc_idle *idle = data;
    if (!idle) return 0;

    idle->blanked = true;

    struct duc_output *output;
    wl_list_for_each(output, &idle->server->output_manager->outputs, link) {
        if (output->wlr_output && output->wlr_output->enabled) {
            struct wlr_output_state state;
            wlr_output_state_init(&state);
            wlr_output_state_set_enabled(&state, false);
            wlr_output_commit_state(output->wlr_output, &state);
            wlr_output_state_finish(&state);
        }
    }

    duc_info("Idle timeout reached, display blanked");
    return 0;
}

struct duc_idle *duc_idle_create(struct duc_server *server, int timeout_sec) {
    struct duc_idle *idle = calloc(1, sizeof(struct duc_idle));
    if (!idle) return NULL;
    idle->server = server;
    idle->timeout = timeout_sec;
    idle->blanked = false;
    idle->idle_timer = NULL;

    if (timeout_sec > 0 && server->loop) {
        idle->idle_timer = wl_event_loop_add_timer(server->loop,
            idle_timeout_handler, idle);
        if (idle->idle_timer) {
            wl_event_source_timer_update(idle->idle_timer,
                timeout_sec * 1000);
        }
    }

    duc_info("Idle management initialized (timeout=%ds)", timeout_sec);
    return idle;
}

void duc_idle_destroy(struct duc_idle *idle) {
    if (!idle) return;
    if (idle->idle_timer) {
        wl_event_source_remove(idle->idle_timer);
    }
    free(idle);
}

void duc_idle_reset(struct duc_idle *idle) {
    if (!idle) return;

    if (idle->blanked) {
        idle->blanked = false;
        struct duc_output *output;
        wl_list_for_each(output, &idle->server->output_manager->outputs, link) {
            if (output->wlr_output) {
                struct wlr_output_state state;
                wlr_output_state_init(&state);
                wlr_output_state_set_enabled(&state, true);
                wlr_output_commit_state(output->wlr_output, &state);
                wlr_output_state_finish(&state);
            }
        }
        duc_info("Display unblanked due to activity");
    }

    if (idle->idle_timer && idle->timeout > 0) {
        wl_event_source_timer_update(idle->idle_timer, idle->timeout * 1000);
    }
}

void duc_idle_set_timeout(struct duc_idle *idle, int timeout_sec) {
    if (!idle) return;
    idle->timeout = timeout_sec;
    if (idle->idle_timer) {
        if (timeout_sec > 0) {
            wl_event_source_timer_update(idle->idle_timer, timeout_sec * 1000);
        } else {
            wl_event_source_remove(idle->idle_timer);
            idle->idle_timer = NULL;
        }
    } else if (timeout_sec > 0 && idle->server->loop) {
        idle->idle_timer = wl_event_loop_add_timer(idle->server->loop,
            idle_timeout_handler, idle);
        if (idle->idle_timer) {
            wl_event_source_timer_update(idle->idle_timer, timeout_sec * 1000);
        }
    }
}
