#ifndef WORKSPACE_INDICATOR_H
#define WORKSPACE_INDICATOR_H

#include <gtk/gtk.h>
#include "duc-ipc.h"

#define WORKSPACE_TYPE_INDICATOR (workspace_indicator_get_type())
G_DECLARE_FINAL_TYPE(WorkspaceIndicator, workspace_indicator, WORKSPACE, INDICATOR, GtkBox)

WorkspaceIndicator *workspace_indicator_new(void);
void workspace_indicator_set_workspaces(WorkspaceIndicator *self, const struct duc_ipc_payload_workspace *workspaces, int count);
void workspace_indicator_set_active(WorkspaceIndicator *self, int workspace_id);

#endif
