#include "workspace.h"
#include "xdg_shell.h"
#include "seat.h"
#include "render.h"
#include "ipc.h"
#include <duc-log.h>
#include <stdlib.h>
#include <string.h>

void duc_workspace_add_view(struct duc_workspace *workspace, struct duc_view *view) {
    if (!workspace || !view) return;
    view->workspace = workspace;
    wl_list_insert(&workspace->views, &view->link);
    if (!workspace->active) {
        workspace->active = view;
    }
    duc_info("View '%s' added to workspace '%s'", view->title, workspace->name);
}

void duc_workspace_remove_view(struct duc_workspace *workspace, struct duc_view *view) {
    if (!workspace || !view) return;
    if (workspace->active == view) {
        workspace->active = NULL;
        struct duc_view *v;
        wl_list_for_each(v, &workspace->views, link) {
            if (v != view && v->mapped) {
                workspace->active = v;
                break;
            }
        }
    }
    wl_list_remove(&view->link);
    view->workspace = NULL;
    duc_info("View '%s' removed from workspace '%s'", view->title, workspace->name);
}

struct duc_workspace_manager *duc_workspace_manager_create(struct duc_server *server, int count) {
    struct duc_workspace_manager *manager = calloc(1, sizeof(struct duc_workspace_manager));
    if (!manager) return NULL;
    manager->server = server;
    manager->num_workspaces = count;
    manager->active_id = 0;
    wl_list_init(&manager->workspaces);

    for (int i = 0; i < count; i++) {
        struct duc_workspace *ws = calloc(1, sizeof(struct duc_workspace));
        if (!ws) continue;
        ws->manager = manager;
        ws->id = i;
        snprintf(ws->name, sizeof(ws->name), "Space %d", i + 1);
        ws->visible = (i == 0);
        ws->active = NULL;
        wl_list_init(&ws->views);
        wl_list_insert(&manager->workspaces, &ws->link);
    }

    duc_info("Created %d workspaces", count);
    return manager;
}

void duc_workspace_manager_destroy(struct duc_workspace_manager *manager) {
    if (!manager) return;
    struct duc_workspace *ws, *tmp;
    wl_list_for_each_safe(ws, tmp, &manager->workspaces, link) {
        wl_list_remove(&ws->link);
        free(ws);
    }
    free(manager);
}

struct duc_workspace *duc_workspace_get(struct duc_workspace_manager *manager, int id) {
    if (!manager) return NULL;
    struct duc_workspace *ws;
    wl_list_for_each(ws, &manager->workspaces, link) {
        if (ws->id == id) return ws;
    }
    return NULL;
}

struct duc_workspace *duc_workspace_active(struct duc_workspace_manager *manager) {
    return duc_workspace_get(manager, manager->active_id);
}

bool duc_workspace_switch(struct duc_workspace_manager *manager, int id) {
    if (!manager) return false;
    struct duc_workspace *ws = duc_workspace_get(manager, id);
    if (!ws || ws->id == manager->active_id) return false;

    struct duc_workspace *old = duc_workspace_active(manager);
    if (old) old->visible = false;

    manager->active_id = id;
    ws->visible = true;

    duc_info("Switched to workspace '%s' (id=%d)", ws->name, ws->id);

    if (ws->active) {
        duc_seat_set_focus(manager->server->seat, ws->active);
    }

    duc_ipc_broadcast_workspace_list(manager->server->ipc);
    return true;
}

int duc_workspace_create(struct duc_workspace_manager *manager, const char *name) {
    if (!manager) return -1;
    int max_id = -1;
    struct duc_workspace *ws;
    wl_list_for_each(ws, &manager->workspaces, link) {
        if (ws->id > max_id) max_id = ws->id;
    }
    int new_id = max_id + 1;
    struct duc_workspace *new_ws = calloc(1, sizeof(struct duc_workspace));
    if (!new_ws) return -1;
    new_ws->manager = manager;
    new_ws->id = new_id;
    if (name && name[0]) {
        strncpy(new_ws->name, name, sizeof(new_ws->name) - 1);
    } else {
        snprintf(new_ws->name, sizeof(new_ws->name), "Space %d", new_id + 1);
    }
    new_ws->visible = false;
    new_ws->active = NULL;
    wl_list_init(&new_ws->views);
    wl_list_insert(&manager->workspaces, &new_ws->link);
    manager->num_workspaces++;
    duc_info("Created workspace '%s' (id=%d)", new_ws->name, new_id);
    return new_id;
}

bool duc_workspace_remove(struct duc_workspace_manager *manager, int id) {
    if (!manager || manager->num_workspaces <= 1) return false;
    struct duc_workspace *ws = duc_workspace_get(manager, id);
    if (!ws) return false;

    struct duc_view *view, *tmp;
    wl_list_for_each_safe(view, tmp, &ws->views, link) {
        struct duc_workspace *target = duc_workspace_get(manager, 0);
        if (target) {
            duc_workspace_remove_view(ws, view);
            duc_workspace_add_view(target, view);
        }
    }

    if (manager->active_id == id) {
        manager->active_id = 0;
    }

    wl_list_remove(&ws->link);
    free(ws);
    manager->num_workspaces--;
    duc_info("Removed workspace id=%d", id);
    return true;
}

bool duc_workspace_rename(struct duc_workspace_manager *manager, int id, const char *name) {
    struct duc_workspace *ws = duc_workspace_get(manager, id);
    if (!ws || !name || !name[0]) return false;
    strncpy(ws->name, name, sizeof(ws->name) - 1);
    duc_info("Renamed workspace %d to '%s'", id, ws->name);
    return true;
}

bool duc_workspace_move_view(struct duc_workspace_manager *manager,
                             struct duc_view *view, int workspace_id) {
    if (!manager || !view) return false;
    struct duc_workspace *target = duc_workspace_get(manager, workspace_id);
    if (!target) return false;

    if (view->workspace) {
        duc_workspace_remove_view(view->workspace, view);
    }
    duc_workspace_add_view(target, view);
    duc_ipc_broadcast_window_list(manager->server->ipc);
    return true;
}
