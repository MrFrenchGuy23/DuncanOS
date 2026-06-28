#include "seat.h"
#include "input.h"
#include "workspace.h"
#include "xdg_shell.h"
#include "render.h"
#include "idle.h"
#include "config.h"
#include "ipc.h"
#include <duc-log.h>
#include <duncanos.h>
#include <linux/input-event-codes.h>
#include <stdlib.h>
#include <wlr/types/wlr_cursor.h>
#include <wlr/types/wlr_data_device.h>
#include <wlr/types/wlr_keyboard.h>
#include <wlr/types/wlr_pointer.h>
#include <wlr/types/wlr_primary_selection.h>
#include <wlr/types/wlr_scene.h>
#include <wlr/types/wlr_touch.h>
#include <wlr/types/wlr_xcursor_manager.h>
#include <wlr/util/region.h>

static const char *get_xcursor_name(enum duc_animation_level level) {
    (void)level;
    return "left_ptr";
}

static void seat_request_cursor_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, request_cursor);
    struct wlr_seat_pointer_request_set_cursor_event *event = data;
    struct wlr_seat_client *focused = seat->wlr_seat->pointer_state.focused_client;
    if (focused == event->seat_client) {
        wlr_cursor_set_surface(seat->cursor, event->surface, event->hotspot_x, event->hotspot_y);
    }
}

static void seat_request_set_selection_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, request_set_selection);
    struct wlr_seat_request_set_selection_event *event = data;
    wlr_seat_set_selection(seat->wlr_seat, event->source, event->serial);
}

static void seat_request_set_primary_selection_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, request_set_primary_selection);
    struct wlr_seat_request_set_primary_selection_event *event = data;
    wlr_seat_set_primary_selection(seat->wlr_seat, event->source, event->serial);
}

static struct duc_view *view_at(struct duc_seat *seat, double lx, double ly,
                                struct wlr_surface **surface, double *sx, double *sy) {
    struct duc_workspace *ws = duc_workspace_active(seat->server->workspace_manager);
    struct duc_view *view;
    wl_list_for_each(view, &ws->views, link) {
        if (!view->mapped || !view->scene_tree) continue;
        struct wlr_surface *s = NULL;
        double _sx, _sy;
        struct wlr_scene_node *node = wlr_scene_node_at(
            &view->scene_tree->node, lx, ly, &_sx, &_sy);
        if (!node) continue;
        if (view->xdg_surface) {
            s = wlr_xdg_surface_surface_at(view->xdg_surface, _sx, _sy, sx, sy);
        }
        if (s) {
            *surface = s;
            *sx = _sx;
            *sy = _sy;
            return view;
        }
    }
    return NULL;
}

static void cursor_motion_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, cursor_motion);
    struct wlr_pointer_motion_event *event = data;
    wlr_cursor_move(seat->cursor, &event->pointer->base, event->delta_x, event->delta_y);
    duc_idle_reset(seat->server->idle);
}

static void cursor_motion_absolute_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, cursor_motion_absolute);
    struct wlr_pointer_motion_absolute_event *event = data;
    wlr_cursor_warp_absolute(seat->cursor, &event->pointer->base, event->x, event->y);
    duc_idle_reset(seat->server->idle);
}

static void cursor_button_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, cursor_button);
    struct wlr_pointer_button_event *event = data;
    wlr_seat_pointer_notify_button(seat->wlr_seat, event->time_msec,
                                   event->button, event->state);

    double sx, sy;
    struct wlr_surface *surface = NULL;
    struct duc_view *view = view_at(seat, seat->cursor->x, seat->cursor->y,
                                    &surface, &sx, &sy);

    if (event->state == WL_POINTER_BUTTON_STATE_RELEASED) {
        if (seat->drag_view) {
            seat->drag_view = NULL;
        }
        return;
    }

    if (view) {
        duc_seat_set_focus(seat, view);
        if (surface) {
            wlr_seat_pointer_notify_enter(seat->wlr_seat, surface, sx, sy);
        }
    }

    duc_idle_reset(seat->server->idle);
}

static void cursor_axis_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, cursor_axis);
    struct wlr_pointer_axis_event *event = data;
    wlr_seat_pointer_notify_axis(seat->wlr_seat, event->time_msec,
                                 event->orientation, event->delta,
                                 event->delta_discrete, event->source,
                                 WL_POINTER_AXIS_RELATIVE_DIRECTION_IDENTICAL);
    duc_idle_reset(seat->server->idle);
}

static void cursor_frame_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, cursor_frame);
    wlr_seat_pointer_notify_frame(seat->wlr_seat);
}

static void keyboard_key_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, keyboard_key);
    struct wlr_keyboard_key_event *event = data;
    struct wlr_seat *wlr_seat = seat->wlr_seat;
    struct wlr_keyboard *keyboard = wlr_seat_get_keyboard(wlr_seat);
    if (!keyboard) return;

    uint32_t modifiers = wlr_keyboard_get_modifiers(keyboard);
    xkb_keysym_t sym = xkb_state_key_get_one_sym(keyboard->xkb_state, event->keycode);

    bool handled = false;

    if (event->state == WL_KEYBOARD_KEY_STATE_PRESSED) {
        bool alt = modifiers & WLR_MODIFIER_ALT;
        bool ctrl = modifiers & WLR_MODIFIER_CTRL;
        bool super = modifiers & WLR_MODIFIER_LOGO;
        bool shift = modifiers & WLR_MODIFIER_SHIFT;

        // Alt+F4 close
        if (alt && sym == XKB_KEY_F4 && seat->server->config->alt_f4_close) {
            struct duc_workspace *ws = duc_workspace_active(seat->server->workspace_manager);
            if (ws && ws->active) {
                duc_view_close(ws->active);
            }
            handled = true;
        }

        // Alt+Tab cycle windows
        if (alt && sym == XKB_KEY_Tab && seat->server->config->alt_tab_switch) {
            duc_seat_cycle_windows(seat);
            handled = true;
        }

        // Ctrl+Alt+F fullscreen
        if (ctrl && alt && sym == XKB_KEY_F && seat->server->config->ctrl_alt_f_fullscreen) {
            struct duc_workspace *ws = duc_workspace_active(seat->server->workspace_manager);
            if (ws && ws->active) {
                bool fs = ws->active->state == DUC_WINDOW_FULLSCREEN;
                duc_view_set_fullscreen(ws->active, !fs);
            }
            handled = true;
        }

        // Super+D toggle dock
        if (super && sym == XKB_KEY_d && seat->server->config->super_d_dock) {
            duc_ipc_send_event(seat->server->ipc, DUC_IPC_DND_SET, NULL, 0);
            handled = true;
        }

        // Super+N switch workspace
        if (super && !ctrl && !alt && seat->server->config->super_num_workspace) {
            if (sym >= XKB_KEY_1 && sym <= XKB_KEY_9) {
                int ws_num = sym - XKB_KEY_1;
                duc_workspace_switch(seat->server->workspace_manager, ws_num);
                handled = true;
            }
        }
    }

    if (!handled) {
        wlr_seat_set_keyboard(wlr_seat, keyboard);
        wlr_seat_keyboard_notify_key(wlr_seat, event->time_msec,
                                     event->keycode, event->state);
    }

    duc_idle_reset(seat->server->idle);
}

static void keyboard_modifiers_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, keyboard_modifiers);
    struct wlr_keyboard *kb = wlr_seat_get_keyboard(seat->wlr_seat);
    if (kb) {
        wlr_seat_set_keyboard(seat->wlr_seat, kb);
        struct wlr_keyboard_modifiers mods = kb->modifiers;
        wlr_seat_keyboard_notify_modifiers(seat->wlr_seat, &mods);
    }
}



static void seat_destroy_handler(struct wl_listener *listener, void *data) {
    struct duc_seat *seat = wl_container_of(listener, seat, seat_destroy);
    (void)data;
}

struct duc_seat *duc_seat_create(struct duc_server *server) {
    struct duc_seat *seat = calloc(1, sizeof(struct duc_seat));
    if (!seat) return NULL;
    seat->server = server;
    seat->wlr_seat = server->wlr_seat;
    seat->drag_view = NULL;

    seat->cursor = wlr_cursor_create();
    if (!seat->cursor) {
        free(seat);
        return NULL;
    }
    wlr_cursor_attach_output_layout(seat->cursor, server->output_layout);

    seat->xcursor_manager = wlr_xcursor_manager_create(NULL, 24);
    if (seat->xcursor_manager) {
        wlr_xcursor_manager_load(seat->xcursor_manager, 1);
    }

    seat->cursor_tree = wlr_scene_tree_create(&server->scene->tree);
    if (seat->cursor_tree) {
        wlr_cursor_set_xcursor(seat->cursor, seat->xcursor_manager, "left_ptr");
        wlr_cursor_warp(seat->cursor, NULL, 0, 0);
    }

    seat->cursor_motion.notify = cursor_motion_handler;
    wl_signal_add(&seat->cursor->events.motion, &seat->cursor_motion);

    seat->cursor_motion_absolute.notify = cursor_motion_absolute_handler;
    wl_signal_add(&seat->cursor->events.motion_absolute, &seat->cursor_motion_absolute);

    seat->cursor_button.notify = cursor_button_handler;
    wl_signal_add(&seat->cursor->events.button, &seat->cursor_button);

    seat->cursor_axis.notify = cursor_axis_handler;
    wl_signal_add(&seat->cursor->events.axis, &seat->cursor_axis);

    seat->cursor_frame.notify = cursor_frame_handler;
    wl_signal_add(&seat->cursor->events.frame, &seat->cursor_frame);

    seat->request_cursor.notify = seat_request_cursor_handler;
    wl_signal_add(&seat->wlr_seat->events.request_set_cursor, &seat->request_cursor);

    seat->request_set_selection.notify = seat_request_set_selection_handler;
    wl_signal_add(&seat->wlr_seat->events.request_set_selection, &seat->request_set_selection);

    seat->request_set_primary_selection.notify = seat_request_set_primary_selection_handler;
    wl_signal_add(&seat->wlr_seat->events.request_set_primary_selection,
                  &seat->request_set_primary_selection);



    seat->seat_destroy.notify = seat_destroy_handler;
    wl_signal_add(&seat->wlr_seat->events.destroy, &seat->seat_destroy);

    // Keyboard signals are added dynamically when keyboards are added in input.c

    return seat;
}

void duc_seat_destroy(struct duc_seat *seat) {
    if (!seat) return;

    wl_list_remove(&seat->cursor_motion.link);
    wl_list_remove(&seat->cursor_motion_absolute.link);
    wl_list_remove(&seat->cursor_button.link);
    wl_list_remove(&seat->cursor_axis.link);
    wl_list_remove(&seat->cursor_frame.link);
    wl_list_remove(&seat->request_cursor.link);
    wl_list_remove(&seat->request_set_selection.link);
    wl_list_remove(&seat->request_set_primary_selection.link);
    wl_list_remove(&seat->keyboard_key.link);
    wl_list_remove(&seat->keyboard_modifiers.link);
    wl_list_remove(&seat->seat_destroy.link);

    if (seat->xcursor_manager) wlr_xcursor_manager_destroy(seat->xcursor_manager);
    if (seat->cursor) wlr_cursor_destroy(seat->cursor);
    free(seat);
}

void duc_seat_set_focus(struct duc_seat *seat, struct duc_view *view) {
    if (!seat || !view) return;
    if (view->workspace && !view->workspace->visible) return;

    struct duc_workspace *ws = view->workspace;
    if (ws) {
        ws->active = view;
    }

    struct wlr_surface *surface = view->surface;
    if (!surface) return;

    struct wlr_keyboard *kb = wlr_seat_get_keyboard(seat->wlr_seat);
    if (kb) {
        wlr_seat_set_keyboard(seat->wlr_seat, kb);
    }

    wlr_seat_keyboard_notify_enter(seat->wlr_seat, surface,
                                   NULL, 0, NULL);
    wlr_seat_pointer_notify_clear_focus(seat->wlr_seat);

    seat->pointer_view = view;

    duc_ipc_broadcast_window_list(seat->server->ipc);
}

void duc_seat_begin_move(struct duc_seat *seat, struct duc_view *view) {
    seat->drag_view = view;
    seat->drag_x = seat->cursor->x - view->x;
    seat->drag_y = seat->cursor->y - view->y;
}

void duc_seat_begin_resize(struct duc_seat *seat, struct duc_view *view, uint32_t edges) {
    (void)seat;
    (void)view;
    (void)edges;
}

void duc_seat_cycle_windows(struct duc_seat *seat) {
    struct duc_workspace *ws = duc_workspace_active(seat->server->workspace_manager);
    if (!ws || wl_list_empty(&ws->views)) return;

    struct duc_view *first = NULL;
    struct duc_view *next = NULL;
    struct duc_view *view;

    bool found_active = false;
    wl_list_for_each(view, &ws->views, link) {
        if (!view->mapped) continue;
        if (!first) first = view;
        if (found_active) { next = view; break; }
        if (view == ws->active) found_active = true;
    }

    struct duc_view *target = next ? next : first;
    if (target) {
        duc_seat_set_focus(seat, target);
    }
}
