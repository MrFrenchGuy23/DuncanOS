#ifndef DUC_CONFIG_H
#define DUC_CONFIG_H

#include <stdbool.h>
#include <duncanos.h>

struct duc_config {
    enum duc_animation_level animation_level;
    enum duc_theme_mode theme_mode;
    int num_workspaces;
    int idle_timeout;
    bool enable_xwayland;
    char wallpaper_path[512];
    bool alt_f4_close;
    bool alt_tab_switch;
    bool super_num_workspace;
    bool ctrl_alt_f_fullscreen;
    bool super_d_dock;
};

struct duc_config *duc_config_create(const char *path);
void duc_config_destroy(struct duc_config *config);

#endif
