#include "notifications.h"
#include "duc-log.h"
#include <string.h>

#define MAX_HISTORY 100
#define MAX_ACTIVE 50

struct _DucNotifications {
    GPtrArray *active;
    GPtrArray *history;
    gboolean dnd;
    uint64_t next_id;
    DucNotificationCallback callback;
    gpointer callback_data;
};

DucNotifications *duc_notifications_new(void)
{
    DucNotifications *n = g_new0(DucNotifications, 1);
    n->active = g_ptr_array_new_with_free_func(g_free);
    n->history = g_ptr_array_new_with_free_func(g_free);
    n->next_id = 1;
    n->dnd = FALSE;
    return n;
}

void duc_notifications_free(DucNotifications *n)
{
    if (!n) return;
    g_ptr_array_unref(n->active);
    g_ptr_array_unref(n->history);
    g_free(n);
}

static uint64_t generate_id(DucNotifications *n)
{
    uint64_t id;
    do {
        id = n->next_id++;
        if (n->next_id == 0) n->next_id = 1;
    } while (id == 0);
    return id;
}

uint64_t duc_notifications_send(DucNotifications *n, const struct duc_ipc_payload_notification *info)
{
    if (n->dnd) return 0;

    DucNotification *notif = g_new0(DucNotification, 1);
    notif->id = generate_id(n);
    notif->timestamp = (int64_t)time(NULL);
    notif->dismissed = FALSE;

    g_strlcpy(notif->app_id, info->app_id, sizeof(notif->app_id));
    g_strlcpy(notif->title, info->title, sizeof(notif->title));
    g_strlcpy(notif->body, info->body, sizeof(notif->body));
    g_strlcpy(notif->urgency, info->urgency, sizeof(notif->urgency));

    if (strlen(notif->urgency) == 0)
        g_strlcpy(notif->urgency, "normal", sizeof(notif->urgency));

    g_ptr_array_add(n->active, notif);

    if (n->active->len > MAX_ACTIVE) {
        DucNotification *old = g_ptr_array_index(n->active, 0);
        g_ptr_array_add(n->history, old);
        g_ptr_array_remove_index_fast(n->active, 0);
        if (n->history->len > MAX_HISTORY) {
            g_free(g_ptr_array_index(n->history, 0));
            g_ptr_array_remove_index(n->history, 0);
        }
    }

    if (n->callback)
        n->callback(notif, n->callback_data);

    return notif->id;
}

gboolean duc_notifications_dismiss(DucNotifications *n, uint64_t id)
{
    for (uint32_t i = 0; i < n->active->len; i++) {
        DucNotification *notif = g_ptr_array_index(n->active, i);
        if (notif->id == id) {
            notif->dismissed = TRUE;
            g_ptr_array_add(n->history, notif);
            g_ptr_array_remove_index_fast(n->active, i);
            if (n->history->len > MAX_HISTORY) {
                g_free(g_ptr_array_index(n->history, 0));
                g_ptr_array_remove_index(n->history, 0);
            }
            return TRUE;
        }
    }
    return FALSE;
}

GPtrArray *duc_notifications_list(DucNotifications *n)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
    for (uint32_t i = 0; i < n->active->len; i++) {
        DucNotification *src = g_ptr_array_index(n->active, i);
        DucNotification *copy = g_new0(DucNotification, 1);
        memcpy(copy, src, sizeof(DucNotification));
        g_ptr_array_add(arr, copy);
    }
    return arr;
}

GPtrArray *duc_notifications_history(DucNotifications *n)
{
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
    for (uint32_t i = 0; i < n->history->len; i++) {
        DucNotification *src = g_ptr_array_index(n->history, i);
        DucNotification *copy = g_new0(DucNotification, 1);
        memcpy(copy, src, sizeof(DucNotification));
        g_ptr_array_add(arr, copy);
    }
    return arr;
}

void duc_notifications_set_dnd(DucNotifications *n, gboolean enabled)
{
    n->dnd = enabled;
}

gboolean duc_notifications_get_dnd(DucNotifications *n)
{
    return n->dnd;
}

void duc_notifications_watch(DucNotifications *n, DucNotificationCallback callback, gpointer user_data)
{
    n->callback = callback;
    n->callback_data = user_data;
}
