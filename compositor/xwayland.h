#ifndef DUC_XWAYLAND_H
#define DUC_XWAYLAND_H

#include "server.h"
#include "xdg_shell.h"

struct duc_workspace;

struct duc_xwayland {
    struct duc_server *server;
    struct wlr_xwayland *wlr_xwayland;
    struct wl_listener ready;
    struct wl_listener new_surface;
};

struct duc_xwayland *duc_xwayland_create(struct duc_server *server);
void duc_xwayland_destroy(struct duc_xwayland *xwayland);

#endif
