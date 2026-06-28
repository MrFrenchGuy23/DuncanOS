#ifndef APP_MENU_H
#define APP_MENU_H

#include <gtk/gtk.h>

#define APP_TYPE_MENU (app_menu_get_type())
G_DECLARE_FINAL_TYPE(AppMenu, app_menu, APP, MENU, GtkBox)

AppMenu *app_menu_new(void);
void app_menu_set_active_app(AppMenu *self, const char *app_name, const char *app_id);
void app_menu_set_dbus_menu(AppMenu *self, const char *bus_name, const char *menu_object_path);

#endif
