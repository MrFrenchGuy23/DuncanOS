#include "settings-live-preview.h"
#include "duncanos.h"
#include "duc-ipc.h"
#include <gtk/gtk.h>

struct _SettingsLivePreview {
    GtkWidget parent;
    GtkPicture *preview;
    GtkBox *overlay_box;
    GtkLabel *caption;
    GdkTexture *base_screenshot;
    gboolean dark_mode;
    char *accent_color;
    char *wallpaper_path;
};

G_DEFINE_TYPE(SettingsLivePreview, settings_live_preview, GTK_TYPE_WIDGET)

static void settings_live_preview_finalize(GObject *obj) {
    SettingsLivePreview *self = SETTINGS_LIVE_PREVIEW(obj);
    g_free(self->accent_color);
    g_free(self->wallpaper_path);
    if (self->base_screenshot) g_object_unref(self->base_screenshot);
    G_OBJECT_CLASS(settings_live_preview_parent_class)->finalize(obj);
}

static void settings_live_preview_init(SettingsLivePreview *self) {
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_start(outer, 24);
    gtk_widget_set_margin_end(outer, 24);
    gtk_widget_set_margin_bottom(outer, 12);

    GtkWidget *label = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(label), "<b>Live Preview</b>");
    gtk_label_set_xalign(GTK_LABEL(label), 0.0);
    gtk_box_append(GTK_BOX(outer), label);

    GtkWidget *frame = gtk_frame_new(NULL);
    gtk_widget_set_size_request(frame, 320, 200);

    GtkWidget *overlay = gtk_overlay_new();
    self->preview = GTK_PICTURE(gtk_picture_new());
    gtk_picture_set_content_fit(self->preview, GTK_CONTENT_FIT_COVER);
    gtk_overlay_set_child(GTK_OVERLAY(overlay), GTK_WIDGET(self->preview));

    GtkWidget *badge_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_halign(badge_box, GTK_ALIGN_END);
    gtk_widget_set_valign(badge_box, GTK_ALIGN_END);
    gtk_widget_set_margin_end(badge_box, 8);
    gtk_widget_set_margin_bottom(badge_box, 8);

    self->caption = GTK_LABEL(gtk_label_new(""));
    gtk_widget_add_css_class(GTK_WIDGET(self->caption), "dim-label");
    gtk_box_append(GTK_BOX(badge_box), GTK_WIDGET(self->caption));
    gtk_overlay_add_overlay(GTK_OVERLAY(overlay), badge_box);

    gtk_frame_set_child(GTK_FRAME(frame), overlay);
    gtk_box_append(GTK_BOX(outer), frame);
    gtk_widget_set_parent(outer, GTK_WIDGET(self));
}

static void settings_live_preview_size_allocate(GtkWidget *widget, int width, int height, int baseline) {
    GtkWidget *child = gtk_widget_get_first_child(widget);
    if (child) gtk_widget_size_allocate(child, &(GtkAllocation){0, 0, width, height}, baseline);
    GTK_WIDGET_CLASS(settings_live_preview_parent_class)->size_allocate(widget, width, height, baseline);
}

static void settings_live_preview_class_init(SettingsLivePreviewClass *klass) {
    GObjectClass *obj_class = G_OBJECT_CLASS(klass);
    GtkWidgetClass *w_class = GTK_WIDGET_CLASS(klass);
    obj_class->finalize = settings_live_preview_finalize;
}

SettingsLivePreview *settings_live_preview_new(void) {
    return g_object_new(SETTINGS_LIVE_PREVIEW_TYPE, NULL);
}

void settings_live_preview_set_screenshot(SettingsLivePreview *lp, const char *path) {
    if (lp->base_screenshot) { g_object_unref(lp->base_screenshot); lp->base_screenshot = NULL; }
    GdkTexture *tex = gdk_texture_new_from_filename(path, NULL);
    if (tex) {
        lp->base_screenshot = tex;
        gtk_picture_set_paintable(lp->preview, GDK_PAINTABLE(tex));
    }
}

void settings_live_preview_set_dark_mode(SettingsLivePreview *lp, gboolean dark) {
    lp->dark_mode = dark;
}

void settings_live_preview_set_accent_color(SettingsLivePreview *lp, const char *color) {
    g_free(lp->accent_color);
    lp->accent_color = g_strdup(color);
}

void settings_live_preview_set_wallpaper(SettingsLivePreview *lp, const char *path) {
    g_free(lp->wallpaper_path);
    lp->wallpaper_path = g_strdup(path);
}

void settings_live_preview_update(SettingsLivePreview *lp) {
    char buf[512];
    g_snprintf(buf, sizeof(buf), "Preview: %s theme, accent %s",
               lp->dark_mode ? "dark" : "light",
               lp->accent_color ? lp->accent_color : "default");
    if (lp->wallpaper_path) {
        GdkTexture *tex = gdk_texture_new_from_filename(lp->wallpaper_path, NULL);
        if (tex) {
            gtk_picture_set_paintable(lp->preview, GDK_PAINTABLE(tex));
            g_object_unref(tex);
        }
    }
    gtk_label_set_text(lp->caption, buf);
}
