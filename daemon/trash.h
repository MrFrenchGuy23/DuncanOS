#ifndef DUC_TRASH_H
#define DUC_TRASH_H

#include <glib.h>
#include "duc-ipc.h"

typedef struct _DucTrash DucTrash;

typedef struct {
    char trash_path[DUC_IPC_MAX_PATH];
    char original_path[DUC_IPC_MAX_PATH];
    char name[256];
    int64_t deleted_at;
    int64_t size;
    gboolean is_dir;
} DucTrashEntry;

DucTrash *duc_trash_new(void);
void duc_trash_free(DucTrash *trash);

GPtrArray *duc_trash_list(DucTrash *trash, GError **error);
gboolean duc_trash_restore(DucTrash *trash, const char *trash_path, GError **error);
gboolean duc_trash_empty(DucTrash *trash, GError **error);
gboolean duc_trash_delete(DucTrash *trash, const char *trash_path, GError **error);

#endif
