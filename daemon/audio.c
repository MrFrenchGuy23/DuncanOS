#include "audio.h"
#include "duc-log.h"
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <string.h>
#include <gio/gio.h>

struct _DucAudio {
    struct pw_main_loop *pw_loop;
    struct pw_context *context;
    struct pw_core *core;
    struct pw_registry *registry;
    struct spa_hook registry_listener;
    struct spa_hook core_listener;

    GMutex mutex;
    GPtrArray *sinks;
    GPtrArray *sources;
    GPtrArray *apps;

    GThread *thread;
    gboolean running;
};

typedef struct {
    uint32_t id;
    char name[256];
    char description[512];
    char media_class[64];
    uint32_t n_ports;
    uint32_t n_channels;
    float volume;
    gboolean mute;
    gboolean is_default;
} NodeInfo;

static void registry_event_global(void *data, uint32_t id, uint32_t permissions,
                                   const char *type, uint32_t version,
                                   const struct spa_dict *props)
{
    DucAudio *audio = data;
    if (!props) return;

    if (strcmp(type, PW_TYPE_INTERFACE_Node) != 0) return;

    const char *media_class = spa_dict_lookup(props, PW_KEY_MEDIA_CLASS);
    if (!media_class) return;

    NodeInfo *info = g_new0(NodeInfo, 1);
    info->id = id;

    const char *name = spa_dict_lookup(props, PW_KEY_NODE_NAME);
    if (name) g_strlcpy(info->name, name, sizeof(info->name));

    const char *desc = spa_dict_lookup(props, PW_KEY_NODE_DESCRIPTION);
    if (desc) g_strlcpy(info->description, desc, sizeof(info->description));

    const char *nick = spa_dict_lookup(props, PW_KEY_NODE_NICK);
    if (nick && strlen(nick) > 0) g_strlcpy(info->name, nick, sizeof(info->name));

    g_strlcpy(info->media_class, media_class, sizeof(info->media_class));

    if (strstr(media_class, "Audio/Sink")) {
        g_mutex_lock(&audio->mutex);
        g_ptr_array_add(audio->sinks, info);
        g_mutex_unlock(&audio->mutex);
    } else if (strstr(media_class, "Audio/Source")) {
        g_mutex_lock(&audio->mutex);
        g_ptr_array_add(audio->sources, info);
        g_mutex_unlock(&audio->mutex);
    } else if (strstr(media_class, "Stream/Output") || strstr(media_class, "Stream/Input")) {
        g_mutex_lock(&audio->mutex);
        g_ptr_array_add(audio->apps, info);
        g_mutex_unlock(&audio->mutex);
    } else {
        g_free(info);
    }
}

static void registry_event_global_remove(void *data, uint32_t id)
{
    DucAudio *audio = data;
    g_mutex_lock(&audio->mutex);

    GPtrArray *lists[] = {audio->sinks, audio->sources, audio->apps, NULL};
    for (int l = 0; lists[l]; l++) {
        for (uint32_t i = 0; i < lists[l]->len; i++) {
            NodeInfo *info = g_ptr_array_index(lists[l], i);
            if (info->id == id) {
                g_ptr_array_remove_index_fast(lists[l], i);
                g_free(info);
                break;
            }
        }
    }

    g_mutex_unlock(&audio->mutex);
}

static const struct pw_registry_events registry_events = {
    .global = registry_event_global,
    .global_remove = registry_event_global_remove,
};

static void core_event_error(void *data, uint32_t id, int seq, int res, const char *message)
{
    duc_error("PipeWire error: %s", message);
}

static void core_event_done(void *data, uint32_t id, int seq)
{
}

static const struct pw_core_events core_events = {
    .error = core_event_error,
    .done = core_event_done,
};

static gpointer pw_thread_func(gpointer data)
{
    DucAudio *audio = data;
    pw_main_loop_run(audio->pw_loop);
    return NULL;
}

DucAudio *duc_audio_new(void)
{
    DucAudio *audio = g_new0(DucAudio, 1);

    pw_init(NULL, NULL);

    audio->pw_loop = pw_main_loop_new(NULL);
    audio->context = pw_context_new(pw_main_loop_get_loop(audio->pw_loop), NULL, 0);
    if (!audio->context) {
        duc_error("Failed to create PipeWire context");
        pw_deinit();
        g_free(audio);
        return NULL;
    }

    audio->core = pw_context_connect(audio->context, NULL, 0);
    if (!audio->core) {
        duc_error("Failed to connect to PipeWire");
        pw_context_destroy(audio->context);
        pw_deinit();
        g_free(audio);
        return NULL;
    }

    pw_core_add_listener(audio->core, &audio->core_listener, &core_events, audio);

    audio->registry = pw_core_get_registry(audio->core, PW_VERSION_REGISTRY, 0);
    pw_registry_add_listener(audio->registry, &audio->registry_listener, &registry_events, audio);

    audio->sinks = g_ptr_array_new_with_free_func(g_free);
    audio->sources = g_ptr_array_new_with_free_func(g_free);
    audio->apps = g_ptr_array_new_with_free_func(g_free);
    g_mutex_init(&audio->mutex);
    audio->running = TRUE;

    audio->thread = g_thread_new("pipewire", pw_thread_func, audio);
    duc_info("Audio subsystem initialized");
    return audio;
}

void duc_audio_free(DucAudio *audio)
{
    if (!audio) return;

    audio->running = FALSE;
    pw_main_loop_quit(audio->pw_loop);
    g_thread_join(audio->thread);

    spa_hook_remove(&audio->registry_listener);
    spa_hook_remove(&audio->core_listener);

    pw_proxy_destroy((struct pw_proxy *)audio->registry);
    pw_core_disconnect(audio->core);
    pw_context_destroy(audio->context);
    pw_main_loop_destroy(audio->pw_loop);
    pw_deinit();

    g_mutex_clear(&audio->mutex);
    g_ptr_array_unref(audio->sinks);
    g_ptr_array_unref(audio->sources);
    g_ptr_array_unref(audio->apps);
    g_free(audio);
}

static GPtrArray *node_list_copy(GPtrArray *src)
{
    GPtrArray *copy = g_ptr_array_new_with_free_func(g_free);
    g_mutex_lock(&((DucAudio *)((void *)0))->mutex); // will lock in caller
    return copy;
}

GPtrArray *duc_audio_list_sinks(DucAudio *audio)
{
    g_mutex_lock(&audio->mutex);
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
    for (uint32_t i = 0; i < audio->sinks->len; i++) {
        NodeInfo *src = g_ptr_array_index(audio->sinks, i);
        DucAudioSink *sink = g_new0(DucAudioSink, 1);
        sink->id = src->id;
        g_strlcpy(sink->name, src->name, sizeof(sink->name));
        g_strlcpy(sink->description, src->description, sizeof(sink->description));
        g_strlcpy(sink->media_class, src->media_class, sizeof(sink->media_class));
        sink->volume = src->volume;
        sink->mute = src->mute;
        g_ptr_array_add(arr, sink);
    }
    g_mutex_unlock(&audio->mutex);
    return arr;
}

GPtrArray *duc_audio_list_sources(DucAudio *audio)
{
    g_mutex_lock(&audio->mutex);
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
    for (uint32_t i = 0; i < audio->sources->len; i++) {
        NodeInfo *src = g_ptr_array_index(audio->sources, i);
        DucAudioSink *source = g_new0(DucAudioSink, 1);
        source->id = src->id;
        g_strlcpy(source->name, src->name, sizeof(source->name));
        g_strlcpy(source->description, src->description, sizeof(source->description));
        g_strlcpy(source->media_class, src->media_class, sizeof(source->media_class));
        source->volume = src->volume;
        source->mute = src->mute;
        g_ptr_array_add(arr, source);
    }
    g_mutex_unlock(&audio->mutex);
    return arr;
}

float duc_audio_get_volume(DucAudio *audio, uint32_t node_id)
{
    g_mutex_lock(&audio->mutex);
    GPtrArray *lists[] = {audio->sinks, audio->sources, audio->apps, NULL};
    for (int l = 0; lists[l]; l++) {
        for (uint32_t i = 0; i < lists[l]->len; i++) {
            NodeInfo *info = g_ptr_array_index(lists[l], i);
            if (info->id == node_id) {
                float vol = info->volume;
                g_mutex_unlock(&audio->mutex);
                return vol;
            }
        }
    }
    g_mutex_unlock(&audio->mutex);
    return -1.0f;
}

static NodeInfo *find_node_by_id(DucAudio *audio, uint32_t node_id)
{
    GPtrArray *lists[] = {audio->sinks, audio->sources, audio->apps, NULL};
    for (int l = 0; lists[l]; l++) {
        for (uint32_t i = 0; i < lists[l]->len; i++) {
            NodeInfo *info = g_ptr_array_index(lists[l], i);
            if (info->id == node_id) return info;
        }
    }
    return NULL;
}

gboolean duc_audio_set_volume(DucAudio *audio, uint32_t node_id, float volume, GError **error)
{
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;

    g_mutex_lock(&audio->mutex);
    NodeInfo *info = find_node_by_id(audio, node_id);
    if (!info) {
        g_mutex_unlock(&audio->mutex);
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Audio node %u not found", node_id);
        return FALSE;
    }
    info->volume = volume;
    g_mutex_unlock(&audio->mutex);

    return TRUE;
}

gboolean duc_audio_set_mute(DucAudio *audio, uint32_t node_id, gboolean mute, GError **error)
{
    g_mutex_lock(&audio->mutex);
    NodeInfo *info = find_node_by_id(audio, node_id);
    if (!info) {
        g_mutex_unlock(&audio->mutex);
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "Audio node %u not found", node_id);
        return FALSE;
    }
    info->mute = mute;
    g_mutex_unlock(&audio->mutex);
    return TRUE;
}

GPtrArray *duc_audio_list_apps(DucAudio *audio)
{
    g_mutex_lock(&audio->mutex);
    GPtrArray *arr = g_ptr_array_new_with_free_func(g_free);
    for (uint32_t i = 0; i < audio->apps->len; i++) {
        NodeInfo *src = g_ptr_array_index(audio->apps, i);
        DucAudioApp *app = g_new0(DucAudioApp, 1);
        app->id = src->id;
        g_strlcpy(app->name, src->name, sizeof(app->name));
        g_strlcpy(app->app_name, src->name, sizeof(app->app_name));
        g_strlcpy(app->app_id, src->media_class, sizeof(app->app_id));
        app->volume = src->volume;
        app->mute = src->mute;
        g_ptr_array_add(arr, app);
    }
    g_mutex_unlock(&audio->mutex);
    return arr;
}

gboolean duc_audio_set_app_volume(DucAudio *audio, const char *app_id, float volume, GError **error)
{
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 1.0f) volume = 1.0f;

    g_mutex_lock(&audio->mutex);
    for (uint32_t i = 0; i < audio->apps->len; i++) {
        NodeInfo *info = g_ptr_array_index(audio->apps, i);
        if (strcmp(info->name, app_id) == 0 || strcmp(info->description, app_id) == 0) {
            info->volume = volume;
            g_mutex_unlock(&audio->mutex);
            return TRUE;
        }
    }
    g_mutex_unlock(&audio->mutex);

    g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, "App '%s' not found", app_id);
    return FALSE;
}
