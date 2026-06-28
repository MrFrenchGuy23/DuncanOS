#ifndef DUC_IPC_H
#define DUC_IPC_H

#include <stdint.h>
#include <sys/types.h>

#define DUC_IPC_MAX_MSG 65536
#define DUC_IPC_MAX_PATH 4096

enum duc_ipc_msg_type {
    DUC_IPC_PING,
    DUC_IPC_PONG,
    DUC_IPC_ERROR,

    DUC_IPC_GET_VERSION,

    DUC_IPC_WINDOW_LIST,
    DUC_IPC_WINDOW_FOCUS,
    DUC_IPC_WINDOW_CLOSE,
    DUC_IPC_WINDOW_MOVE,
    DUC_IPC_WINDOW_RESIZE,
    DUC_IPC_WINDOW_MINIMIZE,
    DUC_IPC_WINDOW_MAXIMIZE,
    DUC_IPC_WINDOW_FULLSCREEN,
    DUC_IPC_WINDOW_TITLE,
    DUC_IPC_WINDOW_APP_ID,

    DUC_IPC_WORKSPACE_LIST,
    DUC_IPC_WORKSPACE_SWITCH,
    DUC_IPC_WORKSPACE_CREATE,
    DUC_IPC_WORKSPACE_REMOVE,
    DUC_IPC_WORKSPACE_RENAME,
    DUC_IPC_WORKSPACE_MOVE_WINDOW,

    DUC_IPC_OUTPUT_LIST,
    DUC_IPC_OUTPUT_GET_MODE,
    DUC_IPC_OUTPUT_SET_MODE,
    DUC_IPC_OUTPUT_ARRANGE,

    DUC_IPC_INPUT_LIST,
    DUC_IPC_INPUT_GET_CONFIG,
    DUC_IPC_INPUT_SET_CONFIG,

    DUC_IPC_THEME_SET_MODE,
    DUC_IPC_THEME_GET_MODE,
    DUC_IPC_THEME_SET_ACCENT,
    DUC_IPC_THEME_GET_ACCENT,
    DUC_IPC_WALLPAPER_SET,
    DUC_IPC_WALLPAPER_GET,
    DUC_IPC_WALLPAPER_LIST,

    DUC_IPC_NOTIFICATION_SEND,
    DUC_IPC_NOTIFICATION_DISMISS,
    DUC_IPC_NOTIFICATION_LIST,
    DUC_IPC_DND_SET,
    DUC_IPC_DND_GET,

    DUC_IPC_SETTINGS_GET,
    DUC_IPC_SETTINGS_SET,
    DUC_IPC_SETTINGS_LIST,
    DUC_IPC_SETTINGS_RESET,
    DUC_IPC_SETTINGS_RESET_ALL,

    DUC_IPC_APP_LIST,
    DUC_IPC_APP_LAUNCH,
    DUC_IPC_APP_QUIT,
    DUC_IPC_APP_INFO,

    DUC_IPC_MOD_LIST,
    DUC_IPC_MOD_ENABLE,
    DUC_IPC_MOD_DISABLE,
    DUC_IPC_MOD_INSTALL,
    DUC_IPC_MOD_REMOVE,
    DUC_IPC_MOD_CONFIG_SET,
    DUC_IPC_MOD_CONFIG_GET,

    DUC_IPC_UPDATES_CHECK,
    DUC_IPC_UPDATES_LIST,
    DUC_IPC_UPDATES_APPLY,
    DUC_IPC_UPDATES_ROLLBACK,

    DUC_IPC_TRASH_LIST,
    DUC_IPC_TRASH_EMPTY,
    DUC_IPC_TRASH_RESTORE,
    DUC_IPC_TRASH_DELETE,

    DUC_IPC_FS_LIST,
    DUC_IPC_FS_STAT,
    DUC_IPC_FS_SEARCH,
    DUC_IPC_FS_COPY,
    DUC_IPC_FS_MOVE,
    DUC_IPC_FS_DELETE,
    DUC_IPC_FS_RENAME,
    DUC_IPC_FS_MKDIR,
    DUC_IPC_FS_TAG_SET,
    DUC_IPC_FS_TAG_GET,
    DUC_IPC_FS_TAG_LIST,

    DUC_IPC_BATTERY,
    DUC_IPC_VOLUME,
    DUC_IPC_VOLUME_SET,
    DUC_IPC_VOLUME_APP_LIST,
    DUC_IPC_VOLUME_APP_SET,
    DUC_IPC_NETWORK_STATE,
    DUC_IPC_NETWORK_SSIDS,
    DUC_IPC_NETWORK_CONNECT,
    DUC_IPC_NETWORK_DISCONNECT,
    DUC_IPC_BRIGHTNESS,
    DUC_IPC_BRIGHTNESS_SET,

    DUC_IPC_POWER_SUSPEND,
    DUC_IPC_POWER_HIBERNATE,
    DUC_IPC_POWER_REBOOT,
    DUC_IPC_POWER_SHUTDOWN,
    DUC_IPC_POWER_LOCK,
    DUC_IPC_POWER_LOGOUT,
};

struct duc_ipc_header {
    uint32_t magic;
    uint32_t type;
    uint32_t id;
    uint32_t flags;
    uint32_t payload_len;
    uint32_t pad;
};

#define DUC_IPC_MAGIC 0x44554300
#define DUC_IPC_FLAG_RESPONSE 0x1
#define DUC_IPC_FLAG_ERROR   0x2
#define DUC_IPC_FLAG_EVENT   0x4

struct duc_ipc_msg {
    struct duc_ipc_header hdr;
    char payload[];
};

struct duc_ipc_payload_window {
    uint64_t id;
    int32_t x, y, width, height;
    int32_t state;
    int32_t workspace;
    int32_t pinned;
    char title[256];
    char app_id[128];
};

struct duc_ipc_payload_workspace {
    int32_t id;
    char name[64];
    int32_t active;
    int32_t windows;
};

struct duc_ipc_payload_output {
    char name[64];
    char make[64];
    char model[64];
    int32_t width, height;
    int32_t scale;
    int32_t refresh;
    int32_t x, y;
    int32_t enabled;
};

struct duc_ipc_payload_notification {
    char app_id[64];
    char title[256];
    char body[1024];
    char urgency[16];
    uint64_t id;
};

struct duc_ipc_payload_file_info {
    char path[DUC_IPC_MAX_PATH];
    char name[256];
    char mime[128];
    int64_t size;
    int64_t modified;
    int64_t created;
    int32_t is_dir;
    int32_t is_symlink;
    char tags[256];
    int32_t permissions;
};

struct duc_ipc_payload_settings_value {
    char key[256];
    char value[4096];
    int32_t type;
};

struct duc_ipc_payload_app_entry {
    char id[128];
    char name[256];
    char comment[512];
    char exec[1024];
    char icon[256];
    char categories[512];
};

struct duc_ipc_payload_mod_info {
    char id[128];
    char name[256];
    char description[1024];
    char version[32];
    char author[128];
    char type[32];
    int32_t enabled;
    int32_t api_version;
};

#endif
