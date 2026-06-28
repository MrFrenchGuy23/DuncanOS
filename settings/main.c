#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"
#include "settings-window.h"
#include "settings-categories.h"
#include "settings-search.h"
#include <gtk/gtk.h>

static void on_activate(GtkApplication *app, gpointer user_data) {
    SettingsWindow *win = settings_window_new(app);
    gtk_window_present(GTK_WINDOW(win));
}

int main(int argc, char *argv[]) {
    GtkApplication *app = gtk_application_new(DUC_SETTINGS_APP_ID,
                                              G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);

    GdkDisplay *display = gdk_display_get_default();
    if (display) {
        GdkRGBA accent = {0.26, 0.52, 0.96, 1.0};
        gtk_style_context_add_provider_for_display(
            display,
            GTK_STYLE_PROVIDER(gtk_css_provider_new()),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
