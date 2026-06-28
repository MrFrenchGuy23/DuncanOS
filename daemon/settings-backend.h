#ifndef DUC_SETTINGS_BACKEND_H
#define DUC_SETTINGS_BACKEND_H

#include <glib.h>
#include <gio/gio.h>
#include <json-glib/json-glib.h>

typedef struct _DucSettingsBackend DucSettingsBackend;

typedef enum {
    DUC_SETTINGS_TYPE_INT = 0,
    DUC_SETTINGS_TYPE_FLOAT,
    DUC_SETTINGS_TYPE_STRING,
    DUC_SETTINGS_TYPE_BOOL,
    DUC_SETTINGS_TYPE_COLOR,
    DUC_SETTINGS_TYPE_ARRAY,
} DucSettingsType;

typedef struct {
    char key[256];
    char value[4096];
    DucSettingsType type;
} DucSettingsEntry;

DucSettingsBackend *duc_settings_backend_new(GDBusConnection *session_bus);
gboolean duc_settings_backend_load(DucSettingsBackend *sb, const char *filepath);
gboolean duc_settings_backend_save(DucSettingsBackend *sb);
void duc_settings_backend_free(DucSettingsBackend *sb);

gboolean duc_settings_backend_set(DucSettingsBackend *sb, const char *key, const char *value, DucSettingsType type);
const DucSettingsEntry *duc_settings_backend_get(DucSettingsBackend *sb, const char *key);
GPtrArray *duc_settings_backend_list(DucSettingsBackend *sb);
gboolean duc_settings_backend_reset(DucSettingsBackend *sb, const char *key);
void duc_settings_backend_reset_all(DucSettingsBackend *sb);

#endif
