#ifndef DUC_NOTIFICATIONS_H
#define DUC_NOTIFICATIONS_H

#include <glib.h>
#include "duc-ipc.h"

typedef struct _DucNotifications DucNotifications;

typedef struct {
    uint64_t id;
    char app_id[64];
    char title[256];
    char body[1024];
    char urgency[16];
    int64_t timestamp;
    gboolean dismissed;
} DucNotification;

DucNotifications *duc_notifications_new(void);
void duc_notifications_free(DucNotifications *n);

uint64_t duc_notifications_send(DucNotifications *n, const struct duc_ipc_payload_notification *info);
gboolean duc_notifications_dismiss(DucNotifications *n, uint64_t id);
GPtrArray *duc_notifications_list(DucNotifications *n);
GPtrArray *duc_notifications_history(DucNotifications *n);

void duc_notifications_set_dnd(DucNotifications *n, gboolean enabled);
gboolean duc_notifications_get_dnd(DucNotifications *n);

typedef void (*DucNotificationCallback)(DucNotification *notification, gpointer user_data);
void duc_notifications_watch(DucNotifications *n, DucNotificationCallback callback, gpointer user_data);

#endif
