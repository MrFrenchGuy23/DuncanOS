#include "battery.h"
#include "duc-log.h"
#include <string.h>
#include <math.h>

#define BATTERY_POLL_MS 5000

struct _DucBattery {
    char *sys_path;
    DucBatteryState last_state;
    DucBatteryCallback callback;
    gpointer callback_data;
    GSource *poll_source;
};

static gboolean read_sys_value(const char *path, char *buf, size_t len)
{
    g_autofree char *content = NULL;
    if (!g_file_get_contents(path, &content, NULL, NULL))
        return FALSE;
    g_strlcpy(buf, g_strstrip(content), len);
    return TRUE;
}

static int read_sys_int(const char *path)
{
    char buf[64] = {0};
    if (!read_sys_value(path, buf, sizeof(buf))) return -1;
    return atoi(buf);
}

static int64_t read_sys_int64(const char *path)
{
    char buf[64] = {0};
    if (!read_sys_value(path, buf, sizeof(buf))) return -1;
    return atoll(buf);
}

static gboolean is_charging(const char *status)
{
    return g_strcmp0(status, "Charging") == 0 ||
           g_strcmp0(status, "Full") == 0;
}

static gboolean update_battery_state(DucBattery *battery)
{
    DucBatteryState *s = &battery->last_state;
    char buf[64];

    if (!read_sys_value(battery->sys_path, buf, sizeof(buf))) {
        if (s->present) {
            s->present = FALSE;
            if (battery->callback) battery->callback(s, battery->callback_data);
        }
        return FALSE;
    }

    GDir *dir = g_dir_open(battery->sys_path, 0, NULL);
    if (!dir) return FALSE;

    s->present = TRUE;
    const char *name;
    while ((name = g_dir_read_name(dir)) != NULL) {
        g_autofree char *filepath = g_build_filename(battery->sys_path, name, NULL);

        if (g_strcmp0(name, "status") == 0) {
            char status[32];
            if (read_sys_value(filepath, status, sizeof(status)))
                s->charging = is_charging(status);
        } else if (g_strcmp0(name, "capacity") == 0) {
            int cap = read_sys_int(filepath);
            if (cap >= 0) s->percentage = cap / 100.0f;
        } else if (g_strcmp0(name, "voltage_now") == 0) {
            int64_t v = read_sys_int64(filepath);
            if (v > 0) s->voltage = v / 1000000.0f;
        } else if (g_strcmp0(name, "power_now") == 0) {
            int64_t p = read_sys_int64(filepath);
            if (p > 0) s->rate = p / 1000000.0f;
        } else if (g_strcmp0(name, "current_now") == 0) {
            if (s->rate == 0) {
                int64_t c = read_sys_int64(filepath);
                if (c > 0) s->rate = c / 1000000.0f;
            }
        } else if (g_strcmp0(name, "charge_full") == 0 || g_strcmp0(name, "energy_full") == 0) {
            int64_t f = read_sys_int64(filepath);
            if (f > 0) s->capacity = f / 1000000.0f;
        } else if (g_strcmp0(name, "cycle_count") == 0) {
            int c = read_sys_int(filepath);
            if (c >= 0) s->cycle_count = c;
        }
    }
    g_dir_close(dir);

    if (s->charging) {
        if (s->rate > 0 && s->capacity > 0) {
            float remaining = (1.0f - s->percentage) * s->capacity;
            s->time_remaining = (int64_t)(remaining / s->rate * 3600);
        } else {
            s->time_remaining = -1;
        }
    } else {
        if (s->rate > 0 && s->capacity > 0) {
            float remaining = s->percentage * s->capacity;
            s->time_remaining = (int64_t)(remaining / s->rate * 3600);
        } else {
            s->time_remaining = -1;
        }
    }

    return TRUE;
}

static gboolean poll_battery(gpointer user_data)
{
    DucBattery *battery = user_data;
    DucBatteryState prev = battery->last_state;

    if (!update_battery_state(battery))
        return G_SOURCE_CONTINUE;

    DucBatteryState *s = &battery->last_state;
    if (fabs(s->percentage - prev.percentage) > 0.01f ||
        s->charging != prev.charging ||
        s->present != prev.present) {
        if (battery->callback)
            battery->callback(s, battery->callback_data);
    }

    return G_SOURCE_CONTINUE;
}

DucBattery *duc_battery_new(void)
{
    DucBattery *battery = g_new0(DucBattery, 1);

    GDir *dir = g_dir_open("/sys/class/power_supply", 0, NULL);
    if (dir) {
        const char *name;
        while ((name = g_dir_read_name(dir)) != NULL) {
            if (g_str_has_prefix(name, "BAT") || g_str_has_prefix(name, "bat")) {
                battery->sys_path = g_build_filename("/sys/class/power_supply", name, NULL);
                break;
            }
        }
        g_dir_close(dir);
    }

    if (!battery->sys_path)
        duc_warn("No battery found in /sys/class/power_supply");

    battery->last_state.present = FALSE;
    return battery;
}

void duc_battery_free(DucBattery *battery)
{
    if (!battery) return;
    if (battery->poll_source) {
        g_source_destroy(battery->poll_source);
        g_source_unref(battery->poll_source);
    }
    g_free(battery->sys_path);
    g_free(battery);
}

gboolean duc_battery_get_state(DucBattery *battery, DucBatteryState *state)
{
    if (battery->sys_path)
        update_battery_state(battery);
    memcpy(state, &battery->last_state, sizeof(DucBatteryState));
    return battery->last_state.present;
}

void duc_battery_watch(DucBattery *battery, DucBatteryCallback callback, gpointer user_data)
{
    battery->callback = callback;
    battery->callback_data = user_data;

    if (battery->sys_path && !battery->poll_source) {
        battery->poll_source = g_timeout_source_new(BATTERY_POLL_MS);
        g_source_set_callback(battery->poll_source, poll_battery, battery, NULL);
        g_source_attach(battery->poll_source, g_main_context_default());
    }
}
