#include "dock-window.h"
#include <duncanos.h>
#include <duc-ipc.h>
#include <duc-log.h>
#include <gio/gio.h>
#include <string.h>

static DockWindow *dock_win = NULL;
static GSocket *ipc_socket = NULL;

gboolean duc_ipc_send(uint32_t type, uint32_t id, const void *payload, uint32_t len) {
    if (!ipc_socket) {
        g_autofree char *path = g_strdup_printf("/run/user/%d/duc/compositor.sock", getuid());
        GError *err = NULL;
        GSocketAddress *addr = g_unix_socket_address_new(path);
        ipc_socket = g_socket_new(G_SOCKET_FAMILY_UNIX, G_SOCKET_TYPE_STREAM, G_SOCKET_PROTOCOL_DEFAULT, &err);
        if (!ipc_socket || !g_socket_connect(ipc_socket, addr, NULL, &err)) {
            g_clear_object(&ipc_socket);
            return FALSE;
        }
        g_object_unref(addr);
    }
    uint8_t buf[sizeof(struct duc_ipc_msg) + len];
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

static void
on_activate(GtkApplication *app) {
    dock_win = dock_window_new(app);
    gtk_window_set_default_size(GTK_WINDOW(dock_win), -1, 80);
    gtk_window_present(GTK_WINDOW(dock_win));
}

int main(int argc, char *argv[]) {
    GtkApplication *app = gtk_application_new(
        "os.duncan.dock", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);

    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
