#ifndef PANEL_WINDOW_H
#define PANEL_WINDOW_H

#include <gtk/gtk.h>
#include "duncanos.h"
#include "duc-ipc.h"

#define PANEL_TYPE_WINDOW (panel_window_get_type())
G_DECLARE_FINAL_TYPE(PanelWindow, panel_window, PANEL, WINDOW, GtkWindow)

gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len);
gboolean duc_ipc_is_connected(void);

PanelWindow *panel_window_new(GtkApplication *app);
void panel_window_handle_event(PanelWindow *self, const struct duc_ipc_msg *msg);

#endif
