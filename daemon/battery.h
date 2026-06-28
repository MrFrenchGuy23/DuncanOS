#ifndef DUC_BATTERY_H
#define DUC_BATTERY_H

#include <glib.h>

typedef struct _DucBattery DucBattery;

typedef struct {
    char name[64];
    gboolean present;
    gboolean charging;
    float percentage;
    float capacity;
    float voltage;
    float rate;
    int64_t time_remaining;
    int32_t cycle_count;
} DucBatteryState;

DucBattery *duc_battery_new(void);
void duc_battery_free(DucBattery *battery);

gboolean duc_battery_get_state(DucBattery *battery, DucBatteryState *state);

typedef void (*DucBatteryCallback)(DucBatteryState *state, gpointer user_data);
void duc_battery_watch(DucBattery *battery, DucBatteryCallback callback, gpointer user_data);

#endif
