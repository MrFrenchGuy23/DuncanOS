#ifndef CONTROL_CENTER_H
#define CONTROL_CENTER_H

#include <gtk/gtk.h>

#define CONTROL_TYPE_CENTER (control_center_get_type())
G_DECLARE_FINAL_TYPE(ControlCenter, control_center, CONTROL, CENTER, GtkPopover)

ControlCenter *control_center_new(void);
void control_center_set_brightness(ControlCenter *self, gint value);
void control_center_set_volume(ControlCenter *self, gint value);
void control_center_set_wifi(ControlCenter *self, gboolean enabled);
void control_center_set_bluetooth(ControlCenter *self, gboolean enabled);
void control_center_set_dnd(ControlCenter *self, gboolean enabled);
void control_center_set_night_light(ControlCenter *self, gboolean enabled);

#endif
