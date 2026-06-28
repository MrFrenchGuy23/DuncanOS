#include "clock-widget.h"
#include "duncanos.h"
#include "duc-log.h"
#include <time.h>

struct _ClockWidget {
    GtkWidget parent_instance;
    gboolean use_24h;
    guint timer_id;
    GtkWidget *label;
};

G_DEFINE_TYPE(ClockWidget, clock_widget, GTK_TYPE_WIDGET)

static gboolean clock_widget_tick(gpointer data) {
    ClockWidget *self = CLOCK_WIDGET(data);
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char buf[64];
    if (self->use_24h)
        strftime(buf, sizeof(buf), "%H:%M", tm);
    else
        strftime(buf, sizeof(buf), "%I:%M %p", tm);
    gtk_label_set_text(GTK_LABEL(self->label), buf);
    return G_SOURCE_CONTINUE;
}

static void on_clock_clicked(GtkGestureClick *gesture, gint n_press, gdouble x, gdouble y, gpointer data) {
    ClockWidget *self = CLOCK_WIDGET(data);
    GtkWidget *popover = gtk_popover_new();
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char buf[128];
    strftime(buf, sizeof(buf), "%A, %B %d, %Y", tm);
    GtkWidget *lbl = gtk_label_new(buf);
    gtk_widget_set_halign(lbl, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(lbl, 8);
    gtk_widget_set_margin_bottom(lbl, 8);
    gtk_widget_set_margin_start(lbl, 12);
    gtk_widget_set_margin_end(lbl, 12);
    gtk_popover_set_child(GTK_POPOVER(popover), lbl);
    gtk_popover_present(GTK_POPOVER(popover));
}

static void clock_widget_dispose(GObject *object) {
    ClockWidget *self = CLOCK_WIDGET(object);
    if (self->timer_id) {
        g_source_remove(self->timer_id);
        self->timer_id = 0;
    }
    gtk_widget_dispose_template(GTK_WIDGET(object), CLOCK_TYPE_WIDGET);
    G_OBJECT_CLASS(clock_widget_parent_class)->dispose(object);
}

static void clock_widget_measure(GtkWidget *widget, GtkOrientation orientation, int for_size, int *minimum, int *natural, int *minimum_baseline, int *natural_baseline) {
    ClockWidget *self = CLOCK_WIDGET(widget);
    if (self->label)
        gtk_widget_measure(self->label, orientation, for_size, minimum, natural, minimum_baseline, natural_baseline);
}

static void clock_widget_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    ClockWidget *self = CLOCK_WIDGET(widget);
    if (self->label) {
        GtkAllocation alloc = {0, 0, width, height};
        gtk_widget_size_allocate(self->label, &alloc, baseline);
    }
}

static void clock_widget_snapshot(GtkWidget *widget, GtkSnapshot *snapshot) {
    ClockWidget *self = CLOCK_WIDGET(widget);
    if (self->label)
        gtk_widget_snapshot_child(widget, self->label, snapshot);
}

static void clock_widget_init(ClockWidget *self) {
    self->use_24h = FALSE;
    self->label = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(self->label), 0.5);
    gtk_widget_add_css_class(self->label, "clock");
    gtk_widget_set_parent(self->label, GTK_WIDGET(self));
    self->timer_id = g_timeout_add_seconds(1, clock_widget_tick, self);
    clock_widget_tick(self);
    GtkGesture *click = gtk_gesture_click_new();
    g_signal_connect(click, "pressed", G_CALLBACK(on_clock_clicked), self);
    gtk_widget_add_controller(GTK_WIDGET(self), GTK_EVENT_CONTROLLER(click));
}

static void clock_widget_class_init(ClockWidgetClass *klass) {
    GObjectClass *gobject_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *widget_class = GTK_WIDGET_CLASS(klass);
    gobject_class->dispose = clock_widget_dispose;
    widget_class->measure = clock_widget_measure;
    widget_class->size_allocate = clock_widget_size_allocate;
    widget_class->snapshot = clock_widget_snapshot;
}

ClockWidget *clock_widget_new(void) {
    return g_object_new(CLOCK_TYPE_WIDGET, NULL);
}

void clock_widget_set_24h(ClockWidget *self, gboolean use_24h) {
    g_return_if_fail(CLOCK_IS_WIDGET(self));
    self->use_24h = use_24h;
    clock_widget_tick(self);
}

gboolean clock_widget_get_24h(ClockWidget *self) {
    g_return_val_if_fail(CLOCK_IS_WIDGET(self), FALSE);
    return self->use_24h;
}
