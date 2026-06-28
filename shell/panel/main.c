#include <gtk/gtk.h>
#include <gdk/wayland/gdkwayland.h>
#include <gio/gio.h>
#include <signal.h>
#include <string.h>
#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"
#include "panel-window.h"

#define PANEL_APP_ID "os.duncan.panel"

static PanelWindow *panel_window = NULL;
static GSocket *ipc_socket = NULL;
static GSource *ipc_watch = NULL;

gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len) {
    if (!ipc_socket) return FALSE;
    uint8_t buf[sizeof(struct duc_ipc_msg) + (len ? len : 0)];
    struct duc_ipc_msg *msg = (struct duc_ipc_msg *)buf;
    msg->hdr.magic = DUC_IPC_MAGIC;
    msg->hdr.type = type;
    msg->hdr.id = id;
    msg->hdr.flags = 0;
    msg->hdr.payload_len = len;
    msg->hdr.pad = 0;
    if (len && payload) memcpy(msg->payload, payload, len);
    gssize sent = g_socket_send(ipc_socket, buf, sizeof(struct duc_ipc_header) + len, NULL, NULL);
    return sent > 0;
}

gboolean duc_ipc_is_connected(void) {
    return ipc_socket != NULL;
}

static gboolean on_ipc_message(GSocket *socket, GIOCondition condition, gpointer data) {
    uint8_t buf[DUC_IPC_MAX_MSG];
    struct duc_ipc_msg *msg = (struct duc_ipc_msg *)buf;
    gssize n = g_socket_receive(socket, buf, sizeof(buf), NULL, NULL);
    if (n <= 0) {
        duc_warn("IPC connection lost");
        g_object_unref(ipc_socket);
        ipc_socket = NULL;
        ipc_watch = NULL;
        return G_SOURCE_REMOVE;
    }
    if ((gsize)n < sizeof(struct duc_ipc_header)) return G_SOURCE_CONTINUE;
    if (msg->hdr.magic != DUC_IPC_MAGIC) return G_SOURCE_CONTINUE;
    if (panel_window && (msg->hdr.flags & DUC_IPC_FLAG_EVENT))
        panel_window_handle_event(panel_window, msg);
    return G_SOURCE_CONTINUE;
}

static gboolean connect_to_daemon(void) {
    char path[256];
    snprintf(path, sizeof(path), DUC_SOCKET_PATH, getuid());
    GError *error = NULL;
    ipc_socket = g_socket_new(G_SOCKET_FAMILY_UNIX, G_SOCKET_TYPE_STREAM, G_SOCKET_PROTOCOL_DEFAULT, &error);
    if (!ipc_socket) {
        duc_warn("IPC socket create failed: %s", error->message);
        g_error_free(error);
        return FALSE;
    }
    GSocketAddress *addr = g_unix_socket_address_new(path);
    if (!g_socket_connect(ipc_socket, addr, NULL, &error)) {
        duc_warn("IPC connect failed: %s", error->message);
        g_error_free(error);
        g_object_unref(ipc_socket);
        ipc_socket = NULL;
        return FALSE;
    }
    ipc_watch = g_socket_create_source(ipc_socket, G_IO_IN, NULL);
    g_source_set_callback(ipc_watch, (GSourceFunc)on_ipc_message, NULL, NULL);
    g_source_attach(ipc_watch, g_main_context_default());
    duc_info("Panel connected to daemon at %s", path);
    return TRUE;
}

static void apply_css(void) {
    GtkCssProvider *provider = gtk_css_provider_new();
    gtk_css_provider_load_from_string(provider,
        "window { background-color: rgba(26, 26, 26, 0.95); color: #ffffff; "
        "border: none; min-height: 32px; font-family: 'Segoe UI', 'Cantarell', sans-serif; }"
        ".clock { padding: 0 10px; font-size: 12px; font-weight: 500; }"
        ".status-button { padding: 0 6px; min-height: 24px; min-width: 20px; "
        "border: none; border-radius: 4px; background: transparent; color: #ffffff; }"
        ".status-button:hover { background: rgba(255,255,255,0.1); }"
        ".status-button:active { background: rgba(255,255,255,0.15); }"
        ".app-menu { padding: 0 4px; }"
        ".app-name { padding: 0 8px; font-size: 12px; font-weight: 600; }"
        ".menu-bar { padding: 0; }"
        ".menu-bar > button { padding: 2px 7px; border: none; background: transparent; "
        "color: #ffffff; font-size: 12px; }"
        ".menu-bar > button:hover { background: rgba(255,255,255,0.1); border-radius: 4px; }"
        ".workspace-button { padding: 2px 10px; margin: 2px 1px; border: none; "
        "border-radius: 4px; background: transparent; color: #aaaaaa; font-size: 11px; }"
        ".workspace-button:hover { background: rgba(255,255,255,0.08); color: #ffffff; }"
        ".workspace-button.active { background: rgba(255,255,255,0.15); color: #ffffff; }"
        ".control-center-popover { background: #1e1e1e; border: 1px solid rgba(255,255,255,0.1); "
        "border-radius: 8px; padding: 12px; }"
        ".control-center-popover .slider { margin: 4px 0; }"
        ".control-center-popover .power-button { padding: 6px 12px; border: none; "
        "border-radius: 6px; background: rgba(255,255,255,0.05); color: #ffffff; "
        "font-size: 11px; }"
        ".control-center-popover .power-button:hover { background: rgba(255,255,255,0.1); }"
        ".power-button.shutdown { color: #ff4444; }"
        ".control-center-label { font-size: 11px; color: #aaaaaa; padding: 0 4px; }"
        ".media-card { padding: 6px; background: rgba(255,255,255,0.05); "
        "border-radius: 6px; margin: 4px 0; }"
    );
    gtk_style_context_add_provider_for_display(gdk_display_get_default(),
        GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(provider);
}

static void on_activate(GtkApplication *app, gpointer data) {
    apply_css();
    panel_window = panel_window_new(app);
    gtk_window_present(GTK_WINDOW(panel_window));
    connect_to_daemon();
    duc_ipc_send(DUC_IPC_WORKSPACE_LIST, 0, NULL, 0);
    duc_ipc_send(DUC_IPC_BATTERY, 0, NULL, 0);
}

int main(int argc, char *argv[]) {
    signal(SIGPIPE, SIG_IGN);
    GtkApplication *app = gtk_application_new(PANEL_APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
