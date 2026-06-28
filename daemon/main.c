#include "ipc-listener.h"
#include "settings-backend.h"
#include "app-tracker.h"
#include "updates.h"
#include "power.h"
#include "audio.h"
#include "notifications.h"
#include "trash.h"
#include "battery.h"
#include "network.h"
#include "duc-log.h"
#include <glib-unix.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/types.h>

static GMainLoop *main_loop;
static DucIpcListener *listener;
static DucSettingsBackend *settings;
static DucAppTracker *apps;
static DucAudio *audio;
static DucBattery *battery;
static DucNetwork *network;
static DucNotifications *notifications;
static DucTrash *trash;
static DucUpdates *updates;
static DucPower *power;

static gboolean
on_sigterm(gpointer data) {
    g_main_loop_quit(main_loop);
    return G_SOURCE_REMOVE;
}

int main(int argc, char *argv[]) {
    const char *log_env = g_getenv("DUC_LOG_LEVEL");
    if (log_env) duc_log_level = atoi(log_env);

    g_autofree char *socket_dir = g_strdup_printf("/run/user/%d/duc", getuid());
    g_autofree char *socket_path = g_strdup_printf("%s/daemon.sock", socket_dir);

    mkdir(socket_dir, 0700);
    unlink(socket_path);

    GDBusConnection *session_bus = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
    GDBusConnection *system_bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);

    settings = duc_settings_backend_new(session_bus);
    apps = duc_app_tracker_new();
    audio = duc_audio_new();
    battery = duc_battery_new();
    network = duc_network_new(system_bus);
    notifications = duc_notifications_new();
    trash = duc_trash_new();
    updates = duc_updates_new();
    power = duc_power_new(system_bus);

    main_loop = g_main_loop_new(NULL, FALSE);

    listener = duc_ipc_listener_new(socket_path);
    duc_ipc_listener_start(listener, g_main_context_default());

    GSource *term_src = g_unix_signal_source_new(SIGTERM);
    g_source_set_callback(term_src, on_sigterm, NULL, NULL);
    g_source_attach(term_src, NULL);

    GSource *int_src = g_unix_signal_source_new(SIGINT);
    g_source_set_callback(int_src, on_sigterm, NULL, NULL);
    g_source_attach(int_src, NULL);

    duc_info("duc-daemon ready on %s", socket_path);

    g_main_loop_run(main_loop);

    duc_ipc_listener_free(listener);
    g_source_unref(term_src);
    g_source_unref(int_src);

    g_object_unref(settings);
    g_object_unref(apps);
    g_object_unref(audio);
    g_object_unref(battery);
    g_object_unref(network);
    g_object_unref(notifications);
    g_object_unref(trash);
    g_object_unref(updates);
    g_object_unref(power);

    if (session_bus) g_object_unref(session_bus);
    if (system_bus) g_object_unref(system_bus);

    g_main_loop_unref(main_loop);
    unlink(socket_path);
    duc_info("duc-daemon shut down");

    return 0;
}
