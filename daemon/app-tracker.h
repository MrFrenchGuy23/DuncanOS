#ifndef DUC_APP_TRACKER_H
#define DUC_APP_TRACKER_H

#include <glib.h>
#include "duc-ipc.h"

typedef struct _DucAppTracker DucAppTracker;

DucAppTracker *duc_app_tracker_new(void);
gboolean duc_app_tracker_rescan(DucAppTracker *tracker);
const struct duc_ipc_payload_app_entry *duc_app_tracker_lookup(DucAppTracker *tracker, const char *app_id);
GPtrArray *duc_app_tracker_list(DucAppTracker *tracker);
gboolean duc_app_tracker_launch(DucAppTracker *tracker, const char *app_id, GError **error);
void duc_app_tracker_free(DucAppTracker *tracker);

#endif
