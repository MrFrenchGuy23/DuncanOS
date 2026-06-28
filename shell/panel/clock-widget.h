#ifndef CLOCK_WIDGET_H
#define CLOCK_WIDGET_H

#include <gtk/gtk.h>

#define CLOCK_TYPE_WIDGET (clock_widget_get_type())
G_DECLARE_FINAL_TYPE(ClockWidget, clock_widget, CLOCK, WIDGET, GtkWidget)

ClockWidget *clock_widget_new(void);
void clock_widget_set_24h(ClockWidget *self, gboolean use_24h);
gboolean clock_widget_get_24h(ClockWidget *self);

#endif
