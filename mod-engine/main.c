#include "duncanos.h"
#include "duc-ipc.h"
#include "duc-log.h"
#include "mod-manager.h"
#include "widget-runtime.h"
#include "shell-mod-hooks.h"
#include "mod-marketplace.h"
#include "theme-engine.h"

#include <glib.h>
#include <glib-unix.h>
#include <webkit/webkit.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static GMainLoop       *main_loop    = NULL;
static DucModManager   *mod_manager  = NULL;
static DucWidgetRuntime *widget_rt   = NULL;
static DucShellModHooks *shell_hooks = NULL;
static DucModMarketplace *marketplace = NULL;
static DucThemeEngine  *theme_engine = NULL;
static int              listen_fd    = -1;
static int              compositor_fd = -1;

static gboolean ensure_dir(const char *path)
{
    struct stat st;
    if (stat(path, &st) == 0) return S_ISDIR(st.st_mode) ? TRUE : FALSE;
    return (g_mkdir_with_parents(path, 0755) == 0);
}

static gboolean send_ipc_msg(int fd, uint32_t type, const void *payload, uint32_t len)
{
    struct duc_ipc_header hdr = {
        .magic       = DUC_IPC_MAGIC,
        .type        = type,
        .id          = 0,
        .flags       = 0,
        .payload_len = len,
        .pad         = 0,
    };
    if (write(fd, &hdr, sizeof(hdr)) != sizeof(hdr)) return FALSE;
    if (len > 0 && write(fd, payload, len) != (ssize_t)len) return FALSE;
    return TRUE;
}

static gboolean on_sigint(gpointer data)
{
    duc_info("Received SIGINT, shutting down");
    if (main_loop) g_main_loop_quit(main_loop);
    return G_SOURCE_REMOVE;
}

static gboolean on_sigterm(gpointer data)
{
    duc_info("Received SIGTERM, shutting down");
    if (main_loop) g_main_loop_quit(main_loop);
    return G_SOURCE_REMOVE;
}

static int unix_socket_connect(const char *path)
{
    struct sockaddr_un addr;
    if (strlen(path) >= sizeof(addr.sun_path)) {
        duc_error("Socket path too long: %s", path);
        return -1;
    }

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        duc_error("Failed to create socket: %s", strerror(errno));
        return -1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        duc_warn("Failed to connect to %s: %s", path, strerror(errno));
        close(fd);
        return -1;
    }

    return fd;
}

static int unix_socket_listen(const char *path)
{
    struct sockaddr_un addr;
    if (strlen(path) >= sizeof(addr.sun_path)) {
        duc_error("Socket path too long: %s", path);
        return -1;
    }

    unlink(path);

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, path, sizeof(addr.sun_path) - 1);

    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        close(fd);
        return -1;
    }

    chmod(path, 0700);

    if (listen(fd, 8) < 0) {
        close(fd);
        return -1;
    }

    return fd;
}

static gboolean handle_ipc_mod_list(void)
{
    GSList *mods = duc_mod_manager_list(mod_manager);
    JsonBuilder *builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "mods");
    json_builder_begin_array(builder);

    for (GSList *l = mods; l; l = l->next) {
        DucModInfo *info = (DucModInfo *)l->data;
        json_builder_begin_object(builder);
        json_builder_set_member_name(builder, "id");
        json_builder_add_string_value(builder, info->id);
        json_builder_set_member_name(builder, "name");
        json_builder_add_string_value(builder, info->name);
        json_builder_set_member_name(builder, "type");
        json_builder_add_string_value(builder,
            info->type == DUC_MOD_TYPE_WIDGET ? "widget" : "shell");
        json_builder_set_member_name(builder, "enabled");
        json_builder_add_boolean_value(builder, info->enabled);
        json_builder_set_member_name(builder, "state");
        const char *states[] = {"inactive","active","error","suspended"};
        json_builder_add_string_value(builder, states[info->state]);
        json_builder_end_object(builder);
    }

    json_builder_end_array(builder);
    json_builder_end_object(builder);

    if (compositor_fd >= 0) {
        JsonNode *root = json_builder_get_root(builder);
        JsonGenerator *gen = json_generator_new();
        json_generator_set_root(gen, root);
        gsize len;
        gchar *payload = json_generator_to_data(gen, &len);

        struct duc_ipc_header resp = {
            .magic       = DUC_IPC_MAGIC,
            .type        = DUC_IPC_MOD_LIST,
            .id          = 0,
            .flags       = DUC_IPC_FLAG_RESPONSE,
            .payload_len = len,
            .pad         = 0,
        };
        write(compositor_fd, &resp, sizeof(resp));
        write(compositor_fd, payload, len);
        g_free(payload);
        g_object_unref(gen);
        json_node_free(root);
    }

    g_slist_free(mods);
    g_object_unref(builder);
    return TRUE;
}

static gboolean handle_ipc_mod_enable(const char *id)
{
    if (!id) return FALSE;
    if (!duc_mod_manager_enable(mod_manager, id)) return FALSE;

    DucModInfo *info = duc_mod_manager_get(mod_manager, id);
    if (!info) return FALSE;

    if (info->type == DUC_MOD_TYPE_WIDGET && widget_rt)
        duc_widget_runtime_start(widget_rt, info);
    else if (info->type == DUC_MOD_TYPE_SHELL && shell_hooks)
        duc_shell_mod_hooks_apply(shell_hooks, info);

    return TRUE;
}

static gboolean handle_ipc_mod_disable(const char *id)
{
    if (!id) return FALSE;
    if (!duc_mod_manager_disable(mod_manager, id)) return FALSE;

    if (widget_rt) duc_widget_runtime_stop(widget_rt, id);
    if (shell_hooks) duc_shell_mod_hooks_remove(shell_hooks, id);
    return TRUE;
}

static gboolean handle_ipc_mod_install(const char *path)
{
    return duc_mod_manager_install(mod_manager, path);
}

static gboolean handle_ipc_mod_remove(const char *id)
{
    if (widget_rt) duc_widget_runtime_stop(widget_rt, id);
    if (shell_hooks) duc_shell_mod_hooks_remove(shell_hooks, id);
    return duc_mod_manager_remove(mod_manager, id);
}

static gboolean handle_ipc_mod_config_get(const char *id)
{
    DucModInfo *info = duc_mod_manager_get(mod_manager, id);
    if (!info) return FALSE;

    if (compositor_fd < 0) return TRUE;

    JsonNode *config = info->config;
    JsonGenerator *gen = json_generator_new();
    json_generator_set_root(gen, config);
    gsize len;
    gchar *payload = json_generator_to_data(gen, &len);

    struct duc_ipc_header resp = {
        .magic       = DUC_IPC_MAGIC,
        .type        = DUC_IPC_MOD_CONFIG_GET,
        .id          = 0,
        .flags       = DUC_IPC_FLAG_RESPONSE,
        .payload_len = len,
        .pad         = 0,
    };
    write(compositor_fd, &resp, sizeof(resp));
    write(compositor_fd, payload, len);
    g_free(payload);
    g_object_unref(gen);
    return TRUE;
}

static gboolean handle_ipc_mod_config_set(const char *id, const char *key, const char *value)
{
    DucModInfo *info = duc_mod_manager_get(mod_manager, id);
    if (!info) return FALSE;

    if (!info->config || !JSON_NODE_HOLDS_OBJECT(info->config)) {
        if (info->config) json_node_free(info->config);
        info->config = json_node_new(JSON_NODE_OBJECT);
        json_node_set_object(info->config, json_object_new());
    }

    JsonObject *obj = json_node_get_object(info->config);
    json_object_set_string_member(obj, key, value);
    duc_mod_manager_save(mod_manager);

    if (widget_rt) duc_widget_runtime_update_config(widget_rt, info);
    return TRUE;
}

static gboolean on_compositor_msg(GIOChannel *channel, GIOCondition cond, gpointer data)
{
    if (cond & (G_IO_HUP | G_IO_ERR | G_IO_NVAL)) {
        duc_warn("Compositor IPC connection lost");
        compositor_fd = -1;
        return G_SOURCE_REMOVE;
    }

    struct duc_ipc_header hdr;
    ssize_t n = read(compositor_fd, &hdr, sizeof(hdr));
    if (n <= 0) {
        compositor_fd = -1;
        return G_SOURCE_REMOVE;
    }

    if (hdr.magic != DUC_IPC_MAGIC) {
        duc_warn("Invalid IPC magic from compositor");
        return G_SOURCE_CONTINUE;
    }

    char payload[DUC_IPC_MAX_MSG] = {0};
    if (hdr.payload_len > 0 && hdr.payload_len < DUC_IPC_MAX_MSG)
        read(compositor_fd, payload, hdr.payload_len);

    switch (hdr.type) {
    case DUC_IPC_PING:
        if (compositor_fd >= 0) {
            struct duc_ipc_header pong = {
                .magic = DUC_IPC_MAGIC,
                .type  = DUC_IPC_PONG,
                .id    = hdr.id,
                .flags = DUC_IPC_FLAG_RESPONSE,
            };
            write(compositor_fd, &pong, sizeof(pong));
        }
        break;

    case DUC_IPC_MOD_LIST:
        handle_ipc_mod_list();
        break;

    case DUC_IPC_MOD_ENABLE:
        handle_ipc_mod_enable(payload);
        break;

    case DUC_IPC_MOD_DISABLE:
        handle_ipc_mod_disable(payload);
        break;

    case DUC_IPC_MOD_INSTALL:
        handle_ipc_mod_install(payload);
        break;

    case DUC_IPC_MOD_REMOVE:
        handle_ipc_mod_remove(payload);
        break;

    case DUC_IPC_MOD_CONFIG_GET:
        handle_ipc_mod_config_get(payload);
        break;

    case DUC_IPC_MOD_CONFIG_SET: {
        JsonParser *parser = json_parser_new();
        if (json_parser_load_from_data(parser, payload, -1, NULL)) {
            JsonObject *obj = json_node_get_object(json_parser_get_root(parser));
            handle_ipc_mod_config_set(
                json_object_get_string_member(obj, "id"),
                json_object_get_string_member(obj, "key"),
                json_object_get_string_member(obj, "value"));
        }
        g_object_unref(parser);
        break;
    }

    case DUC_IPC_THEME_SET_MODE: {
        JsonParser *parser = json_parser_new();
        if (json_parser_load_from_data(parser, payload, -1, NULL)) {
            JsonObject *obj = json_node_get_object(json_parser_get_root(parser));
            const char *theme_path = json_object_get_string_member(obj, "path");
            if (theme_path && *theme_path)
                duc_theme_engine_apply(theme_engine, theme_path);
        }
        g_object_unref(parser);
        break;
    }

    case DUC_IPC_THEME_GET_MODE:
        if (compositor_fd >= 0) {
            DucThemeInfo *ti = theme_engine ?
                duc_theme_engine_get_current(theme_engine) : NULL;
            const char *name = ti ? ti->name : "";
            struct duc_ipc_header resp = {
                .magic       = DUC_IPC_MAGIC,
                .type        = DUC_IPC_THEME_GET_MODE,
                .id          = hdr.id,
                .flags       = DUC_IPC_FLAG_RESPONSE,
                .payload_len = strlen(name) + 1,
            };
            write(compositor_fd, &resp, sizeof(resp));
            write(compositor_fd, name, strlen(name) + 1);
            duc_theme_info_free(ti);
        }
        break;

    case DUC_IPC_WALLPAPER_SET: {
        if (theme_engine) {
            char img_path[1024];
            g_snprintf(img_path, sizeof(img_path), "%s/wallpaper/%s",
                       duc_theme_engine_get_themes_dir(theme_engine), payload);
            if (g_file_test(img_path, G_FILE_TEST_EXISTS))
                send_ipc_msg(compositor_fd, DUC_IPC_WALLPAPER_SET,
                             img_path, strlen(img_path) + 1);
        }
        break;
    }

    default:
        duc_debug("Unhandled IPC message type: %u", hdr.type);
        break;
    }

    return G_SOURCE_CONTINUE;
}

static gboolean on_ipc_connection(GIOChannel *channel, GIOCondition cond, gpointer data)
{
    if (cond & G_IO_HUP) return G_SOURCE_REMOVE;

    int client = accept(listen_fd, NULL, NULL);
    if (client < 0) return G_SOURCE_CONTINUE;

    GIOChannel *client_ch = g_io_channel_unix_new(client);
    g_io_channel_set_encoding(client_ch, NULL, NULL);
    g_io_channel_set_close_on_unref(client_ch, TRUE);
    g_io_add_watch(client_ch, G_IO_IN | G_IO_HUP, on_compositor_msg, NULL);
    g_io_channel_unref(client_ch);

    return G_SOURCE_CONTINUE;
}

int main(int argc, char *argv[])
{
    const char *config_dir  = g_get_user_config_dir();
    const char *data_dir    = g_get_user_data_dir();
    char *duc_config_dir    = g_build_filename(config_dir, "duncanos", NULL);
    char *duc_data_dir      = g_build_filename(data_dir, "duncanos", NULL);
    char *duc_cache_dir     = g_build_filename(g_get_user_cache_dir(), "duncanos", NULL);

    if (!ensure_dir(duc_config_dir) || !ensure_dir(duc_data_dir) || !ensure_dir(duc_cache_dir)) {
        duc_error("Failed to create DuncanOS data directories");
        return 1;
    }

    char ipc_path[256];
    g_snprintf(ipc_path, sizeof(ipc_path), DUC_IPC_PATH, geteuid());
    ensure_dir(ipc_path);

    char listen_path[256];
    g_snprintf(listen_path, sizeof(listen_path), "%s/mod-engine.sock", ipc_path);

    mod_manager = duc_mod_manager_new();
    if (!duc_mod_manager_load(mod_manager, duc_config_dir)) {
        duc_error("Failed to load mod list");
        return 1;
    }

    char compositor_path[256];
    g_snprintf(compositor_path, sizeof(compositor_path),
               DUC_SOCKET_PATH, geteuid());
    compositor_fd = unix_socket_connect(compositor_path);

    if (compositor_fd >= 0) {
        GIOChannel *ch = g_io_channel_unix_new(compositor_fd);
        g_io_channel_set_encoding(ch, NULL, NULL);
        g_io_channel_set_close_on_unref(ch, TRUE);
        g_io_add_watch(ch, G_IO_IN | G_IO_HUP, on_compositor_msg, NULL);
        g_io_channel_unref(ch);

        struct duc_ipc_header reg = {
            .magic       = DUC_IPC_MAGIC,
            .type        = DUC_IPC_PING,
            .id          = 0,
            .flags       = 0,
            .payload_len = 0,
            .pad         = 0,
        };
        write(compositor_fd, &reg, sizeof(reg));
    } else {
        duc_warn("Could not connect to compositor, running standalone");
    }

    listen_fd = unix_socket_listen(listen_path);
    if (listen_fd >= 0) {
        GIOChannel *ch = g_io_channel_unix_new(listen_fd);
        g_io_channel_set_encoding(ch, NULL, NULL);
        g_io_channel_set_close_on_unref(ch, TRUE);
        g_io_add_watch(ch, G_IO_IN, on_ipc_connection, NULL);
        g_io_channel_unref(ch);
    }

    widget_rt = duc_widget_runtime_new(mod_manager, compositor_fd);
    shell_hooks = duc_shell_mod_hooks_new(mod_manager, compositor_fd);

    char marketplace_url[512];
    g_snprintf(marketplace_url, sizeof(marketplace_url),
               "%s/marketplace_url.txt", duc_config_dir);
    char *api_url = NULL;
    if (g_file_test(marketplace_url, G_FILE_TEST_EXISTS))
        g_file_get_contents(marketplace_url, &api_url, NULL, NULL);
    marketplace = duc_mod_marketplace_new(api_url);
    g_free(api_url);

    char themes_dir[4096];
    g_snprintf(themes_dir, sizeof(themes_dir), "%s/themes", duc_data_dir);
    theme_engine = duc_theme_engine_new(themes_dir, compositor_fd);

    GSList *mods = duc_mod_manager_list(mod_manager);
    for (GSList *l = mods; l; l = l->next) {
        DucModInfo *info = (DucModInfo *)l->data;
        if (!info->enabled) continue;

        if (info->type == DUC_MOD_TYPE_WIDGET) {
            if (webkit_get_major_version() > 0)
                duc_widget_runtime_start(widget_rt, info);
            else
                duc_warn("WebKit not available, skipping widget: %s", info->id);
        } else if (info->type == DUC_MOD_TYPE_SHELL) {
            duc_shell_mod_hooks_apply(shell_hooks, info);
        }
    }
    g_slist_free(mods);

    duc_theme_engine_apply_current(theme_engine);

    main_loop = g_main_loop_new(NULL, FALSE);
    g_unix_signal_add(SIGINT,  on_sigint, NULL);
    g_unix_signal_add(SIGTERM, on_sigterm, NULL);

    duc_info("DuncanOS Mod Engine v%d.%d.%d started",
             DUC_VERSION_MAJOR, DUC_VERSION_MINOR, DUC_VERSION_PATCH);

    g_main_loop_run(main_loop);

    duc_info("Shutting down DuncanOS Mod Engine");
    duc_widget_runtime_stop_all(widget_rt);

    duc_widget_runtime_free(widget_rt);
    duc_shell_mod_hooks_free(shell_hooks);
    duc_mod_marketplace_free(marketplace);
    duc_theme_engine_free(theme_engine);
    duc_mod_manager_save(mod_manager);
    duc_mod_manager_free(mod_manager);

    if (compositor_fd >= 0) close(compositor_fd);
    if (listen_fd >= 0) { close(listen_fd); unlink(listen_path); }

    g_main_loop_unref(main_loop);
    g_free(duc_config_dir);
    g_free(duc_data_dir);
    g_free(duc_cache_dir);

    return 0;
}
