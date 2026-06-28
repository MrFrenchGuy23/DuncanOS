#include "config.h"
#include <duc-log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *skip_ws(const char *s) {
    while (*s == ' ' || *s == '\t' || *s == '\n' || *s == '\r') s++;
    return s;
}

static const char *parse_string(const char *s, char *out, size_t out_size) {
    s = skip_ws(s);
    if (*s != '"') return NULL;
    s++;
    size_t i = 0;
    while (*s && *s != '"' && i < out_size - 1) {
        if (*s == '\\' && *(s+1)) { s++; }
        out[i++] = *s++;
    }
    out[i] = '\0';
    if (*s == '"') s++;
    return s;
}

static const char *parse_number(const char *s, int *out) {
    s = skip_ws(s);
    *out = (int)strtol(s, (char **)&s, 10);
    return s;
}

static const char *parse_bool(const char *s, bool *out) {
    s = skip_ws(s);
    if (strncmp(s, "true", 4) == 0) { *out = true; return s + 4; }
    if (strncmp(s, "false", 5) == 0) { *out = false; return s + 5; }
    return NULL;
}

static const char *parse_value(const char *s, struct duc_config *config);

static const char *parse_object(const char *s, struct duc_config *config) {
    s = skip_ws(s);
    if (*s != '{') return NULL;
    s++;
    while (*s && *s != '}') {
        char key[64];
        s = skip_ws(s);
        s = parse_string(s, key, sizeof(key));
        if (!s) return NULL;
        s = skip_ws(s);
        if (*s != ':') return NULL;
        s++;
        s = skip_ws(s);

        if (strcmp(key, "animation_level") == 0) {
            int v; s = parse_number(s, &v);
            if (v < 0) v = 0; if (v > 2) v = 2;
            config->animation_level = (enum duc_animation_level)v;
        } else if (strcmp(key, "theme_mode") == 0) {
            char val[32]; s = parse_string(s, val, sizeof(val));
            if (strcmp(val, "light") == 0) config->theme_mode = DUC_THEME_LIGHT;
            else if (strcmp(val, "dark") == 0) config->theme_mode = DUC_THEME_DARK;
            else config->theme_mode = DUC_THEME_SYSTEM;
        } else if (strcmp(key, "num_workspaces") == 0) {
            s = parse_number(s, &config->num_workspaces);
            if (config->num_workspaces < 1) config->num_workspaces = 1;
            if (config->num_workspaces > 16) config->num_workspaces = 16;
        } else if (strcmp(key, "idle_timeout") == 0) {
            s = parse_number(s, &config->idle_timeout);
        } else if (strcmp(key, "enable_xwayland") == 0) {
            s = parse_bool(s, &config->enable_xwayland);
        } else if (strcmp(key, "wallpaper_path") == 0) {
            s = parse_string(s, config->wallpaper_path, sizeof(config->wallpaper_path));
        } else if (strcmp(key, "shortcuts") == 0) {
            s = skip_ws(s);
            if (*s == '{') {
                s++;
                while (*s && *s != '}') {
                    char sk[64];
                    s = skip_ws(s);
                    s = parse_string(s, sk, sizeof(sk));
                    if (!s) return NULL;
                    s = skip_ws(s);
                    if (*s != ':') return NULL;
                    s++;
                    s = skip_ws(s);
                    bool bv;
                    s = parse_bool(s, &bv);
                    if (strcmp(sk, "alt_f4_close") == 0) config->alt_f4_close = bv;
                    else if (strcmp(sk, "alt_tab_switch") == 0) config->alt_tab_switch = bv;
                    else if (strcmp(sk, "super_num_workspace") == 0) config->super_num_workspace = bv;
                    else if (strcmp(sk, "ctrl_alt_f_fullscreen") == 0) config->ctrl_alt_f_fullscreen = bv;
                    else if (strcmp(sk, "super_d_dock") == 0) config->super_d_dock = bv;
                    s = skip_ws(s);
                    if (*s == ',') s++;
                }
                if (*s == '}') s++;
            }
        } else {
            while (*s && *s != ',' && *s != '}') s++;
        }
        s = skip_ws(s);
        if (*s == ',') s++;
    }
    if (*s == '}') s++;
    return s;
}

static struct duc_config *duc_config_default(void) {
    struct duc_config *c = calloc(1, sizeof(struct duc_config));
    if (!c) return NULL;
    c->animation_level = DUC_ANIM_ESSENTIAL;
    c->theme_mode = DUC_THEME_DARK;
    c->num_workspaces = 4;
    c->idle_timeout = 300;
    c->enable_xwayland = true;
    c->wallpaper_path[0] = '\0';
    c->alt_f4_close = true;
    c->alt_tab_switch = true;
    c->super_num_workspace = true;
    c->ctrl_alt_f_fullscreen = true;
    c->super_d_dock = true;
    return c;
}

struct duc_config *duc_config_create(const char *path) {
    struct duc_config *config = duc_config_default();
    if (!config) return NULL;

    if (!path || !path[0]) {
        const char *home = getenv("HOME");
        if (home) {
            static char p[1024];
            snprintf(p, sizeof(p), "%s/.config/duncanos/compositor.json", home);
            path = p;
        }
    }

    FILE *f = fopen(path, "r");
    if (!f) {
        duc_info("No config at %s, using defaults", path ? path : "(none)");
        return config;
    }

    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    if (len <= 0) { fclose(f); return config; }
    fseek(f, 0, SEEK_SET);

    char *buf = malloc((size_t)len + 1);
    if (!buf) { fclose(f); return config; }
    size_t nread = fread(buf, 1, (size_t)len, f);
    fclose(f);
    buf[nread] = '\0';

    const char *s = skip_ws(buf);
    if (*s == '{') {
        parse_object(s, config);
    }

    free(buf);
    duc_info("Config loaded from %s", path);
    return config;
}

void duc_config_destroy(struct duc_config *config) {
    free(config);
}
