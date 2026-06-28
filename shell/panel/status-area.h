#ifndef STATUS_AREA_H
#define STATUS_AREA_H

#include <gtk/gtk.h>

#define STATUS_TYPE_AREA (status_area_get_type())
G_DECLARE_FINAL_TYPE(StatusArea, status_area, STATUS, AREA, GtkBox)

StatusArea *status_area_new(void);
void status_area_set_battery(StatusArea *self, int percent, gboolean charging);
void status_area_set_network(StatusArea *self, gboolean connected, const char *ssid);
void status_area_set_volume(StatusArea *self, int percent);
void status_area_update_clock_format(StatusArea *self, gboolean use_24h);

#endif
