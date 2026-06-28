#ifndef DUC_WORKSPACE_H
#define DUC_WORKSPACE_H

#include "server.h"

struct duc_view;

struct duc_workspace {
    struct wl_list link;
    struct duc_workspace_manager *manager;
    int id;
    char name[64];
    struct wl_list views;
    struct duc_view *active;
    bool visible;
};

struct duc_workspace_manager {
    struct duc_server *server;
    struct wl_list workspaces;
    int num_workspaces;
    int active_id;
};

struct duc_workspace_manager *duc_workspace_manager_create(struct duc_server *server, int count);
void duc_workspace_manager_destroy(struct duc_workspace_manager *manager);
struct duc_workspace *duc_workspace_get(struct duc_workspace_manager *manager, int id);
struct duc_workspace *duc_workspace_active(struct duc_workspace_manager *manager);
bool duc_workspace_switch(struct duc_workspace_manager *manager, int id);
int duc_workspace_create(struct duc_workspace_manager *manager, const char *name);
bool duc_workspace_remove(struct duc_workspace_manager *manager, int id);
bool duc_workspace_rename(struct duc_workspace_manager *manager, int id, const char *name);
bool duc_workspace_move_view(struct duc_workspace_manager *manager, struct duc_view *view, int workspace_id);
void duc_workspace_add_view(struct duc_workspace *workspace, struct duc_view *view);
void duc_workspace_remove_view(struct duc_workspace *workspace, struct duc_view *view);

#endif
