#ifndef DUC_UPDATES_H
#define DUC_UPDATES_H

#include <glib.h>

typedef struct _DucUpdates DucUpdates;

typedef struct {
    char id[256];
    char name[256];
    char version[64];
    char source[32];
    gboolean is_os_update;
} DucUpdateEntry;

DucUpdates *duc_updates_new(void);
void duc_updates_free(DucUpdates *updates);

GPtrArray *duc_updates_check(DucUpdates *updates, GError **error);
GPtrArray *duc_updates_list(DucUpdates *updates, GError **error);
gboolean duc_updates_apply(DucUpdates *updates, GPtrArray *selected, GError **error);
gboolean duc_updates_rollback(DucUpdates *updates, GError **error);

#endif
