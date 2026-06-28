#ifndef DUC_SEAT_H
#define DUC_SEAT_H

#include "server.h"

struct duc_input_device;
struct duc_view;

struct duc_seat {
    struct duc_server *server;
    struct wlr_cursor *cursor;
    struct wlr_xcursor_manager *xcursor_manager;
    struct wlr_seat *wlr_seat;
    struct wlr_scene_tree *cursor_tree;
    struct duc_view *drag_view;
    double drag_x, drag_y;
    struct wlr_surface *pointer_surface;
    double pointer_sx, pointer_sy;
    struct duc_view *pointer_view;

    struct wl_listener cursor_motion;
    struct wl_listener cursor_motion_absolute;
    struct wl_listener cursor_button;
    struct wl_listener cursor_axis;
    struct wl_listener cursor_frame;

    struct wl_listener request_cursor;
    struct wl_listener request_set_selection;
    struct wl_listener request_set_primary_selection;

    struct wl_listener keyboard_key;
    struct wl_listener keyboard_modifiers;

    struct wl_listener seat_destroy;
};

struct duc_seat *duc_seat_create(struct duc_server *server);
void duc_seat_destroy(struct duc_seat *seat);
void duc_seat_set_focus(struct duc_seat *seat, struct duc_view *view);
void duc_seat_begin_move(struct duc_seat *seat, struct duc_view *view);
void duc_seat_begin_resize(struct duc_seat *seat, struct duc_view *view, uint32_t edges);
void duc_seat_cycle_windows(struct duc_seat *seat);

#endif
