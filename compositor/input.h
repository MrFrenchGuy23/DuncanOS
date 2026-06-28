#ifndef DUC_INPUT_H
#define DUC_INPUT_H

#include "server.h"

struct duc_input_device {
    struct wl_list link;
    struct duc_server *server;
    struct wlr_input_device *wlr_device;
    struct wl_listener destroy;
};

struct duc_input_manager {
    struct duc_server *server;
    struct wl_list devices;
    struct wl_listener new_input;
};

struct duc_input_manager *duc_input_manager_create(struct duc_server *server);
void duc_input_manager_destroy(struct duc_input_manager *manager);

#endif
