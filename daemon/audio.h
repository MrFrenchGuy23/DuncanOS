#ifndef DUC_AUDIO_H
#define DUC_AUDIO_H

#include <glib.h>

typedef struct _DucAudio DucAudio;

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
} DucAudioSink;

typedef struct {
    uint32_t id;
    char name[256];
    char app_name[256];
    char app_id[128];
    float volume;
    gboolean mute;
} DucAudioApp;

DucAudio *duc_audio_new(void);
void duc_audio_free(DucAudio *audio);

GPtrArray *duc_audio_list_sinks(DucAudio *audio);
GPtrArray *duc_audio_list_sources(DucAudio *audio);
float duc_audio_get_volume(DucAudio *audio, uint32_t node_id);
gboolean duc_audio_set_volume(DucAudio *audio, uint32_t node_id, float volume, GError **error);
gboolean duc_audio_set_mute(DucAudio *audio, uint32_t node_id, gboolean mute, GError **error);
GPtrArray *duc_audio_list_apps(DucAudio *audio);
gboolean duc_audio_set_app_volume(DucAudio *audio, const char *app_id, float volume, GError **error);

#endif
