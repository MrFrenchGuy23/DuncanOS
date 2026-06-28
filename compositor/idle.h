#ifndef DUC_IDLE_H
#define DUC_IDLE_H

#include "server.h"

struct duc_idle {
    struct duc_server *server;
    struct wl_event_source *idle_timer;
    int timeout;
    bool blanked;
};

struct duc_idle *duc_idle_create(struct duc_server *server, int timeout_sec);
void duc_idle_destroy(struct duc_idle *idle);
void duc_idle_reset(struct duc_idle *idle);
void duc_idle_set_timeout(struct duc_idle *idle, int timeout_sec);

#endif
