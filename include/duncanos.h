#ifndef DUNCANOS_H
#define DUNCANOS_H

#define DUC_VERSION_MAJOR 1
#define DUC_VERSION_MINOR 0
#define DUC_VERSION_PATCH 0

#define DUC_OS_NAME        "DuncanOS"
#define DUC_COMPOSITOR     "duc-compositor"
#define DUC_PANEL          "duc-panel"
#define DUC_DOCK           "duc-dock"
#define DUC_DAEMON         "duc-daemon"
#define DUC_SETTINGS       "duc-settings"
#define DUC_FILES          "duc-files"
#define DUC_TERMINAL       "duc-terminal"
#define DUC_INSTALL        "duc-install"
#define DUC_MOD_ENGINE     "duc-mod-engine"

#define DUC_IPC_PATH       "/run/user/%d/duc"
#define DUC_SOCKET_PATH    DUC_IPC_PATH "/daemon.sock"
#define DUC_SETTINGS_PATH  DUC_IPC_PATH "/settings.sock"

#define DUC_APP_ID         "os.duncan.shell"
#define DUC_SETTINGS_APP_ID "os.duncan.settings"
#define DUC_FILES_APP_ID   "os.duncan.files"

enum duc_log_level {
    DUC_LOG_DEBUG,
    DUC_LOG_INFO,
    DUC_LOG_WARN,
    DUC_LOG_ERROR,
};

enum duc_animation_level {
    DUC_ANIM_NONE    = 0,
    DUC_ANIM_ESSENTIAL = 1,
    DUC_ANIM_ENHANCED  = 2,
};

enum duc_theme_mode {
    DUC_THEME_LIGHT,
    DUC_THEME_DARK,
    DUC_THEME_SYSTEM,
};

enum duc_dock_position {
    DUC_DOCK_BOTTOM,
    DUC_DOCK_LEFT,
    DUC_DOCK_RIGHT,
};

enum duc_file_view_mode {
    DUC_VIEW_ICONS,
    DUC_VIEW_LIST,
    DUC_VIEW_COLUMNS,
    DUC_VIEW_GALLERY,
};

struct duc_version {
    int major, minor, patch;
    const char *build_id;
};

enum duc_window_state {
    DUC_WINDOW_NORMAL,
    DUC_WINDOW_MAXIMIZED,
    DUC_WINDOW_FULLSCREEN,
    DUC_WINDOW_MINIMIZED,
};

struct duc_rect {
    int x, y;
    int width, height;
};

struct duc_size {
    int width, height;
};

struct duc_point {
    int x, y;
};

#endif
