#ifndef SETTINGS_LIVE_PREVIEW_H
#define SETTINGS_LIVE_PREVIEW_H

#include <gtk/gtk.h>

#define SETTINGS_LIVE_PREVIEW_TYPE (settings_live_preview_get_type())
G_DECLARE_FINAL_TYPE(SettingsLivePreview, settings_live_preview, SETTINGS, LIVE_PREVIEW, GtkWidget)


SettingsLivePreview *settings_live_preview_new(void);
void settings_live_preview_set_screenshot(SettingsLivePreview *lp, const char *path);
void settings_live_preview_set_dark_mode(SettingsLivePreview *lp, gboolean dark);
void settings_live_preview_set_accent_color(SettingsLivePreview *lp, const char *color);
void settings_live_preview_set_wallpaper(SettingsLivePreview *lp, const char *path);
void settings_live_preview_update(SettingsLivePreview *lp);

#endif
