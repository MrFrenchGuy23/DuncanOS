#ifndef DUC_MOD_MANAGER_H
#define DUC_MOD_MANAGER_H

#include <glib.h>
#include <json-glib/json-glib.h>

typedef enum {
    DUC_MOD_INACTIVE = 0,
    DUC_MOD_ACTIVE,
    DUC_MOD_ERROR,
    DUC_MOD_SUSPENDED,
} DucModState;

typedef enum {
    DUC_MOD_TYPE_WIDGET = 0,
    DUC_MOD_TYPE_SHELL,
} DucModType;

typedef struct {
    char        *id;
    char        *name;
    char        *description;
    char        *version;
    char        *author;
    DucModType   type;
    gboolean     enabled;
    DucModState  state;
    JsonNode    *config;
    char        *install_path;
    char        *config_path;
} DucModInfo;

DucModInfo *duc_mod_info_new(void);
void        duc_mod_info_free(DucModInfo *info);

typedef struct _DucModManager DucModManager;

DucModManager *duc_mod_manager_new(void);
void           duc_mod_manager_free(DucModManager *mgr);

gboolean       duc_mod_manager_load(DucModManager *mgr, const char *config_dir);
gboolean       duc_mod_manager_save(DucModManager *mgr);

gboolean       duc_mod_manager_install(DucModManager *mgr, const char *path);
gboolean       duc_mod_manager_remove(DucModManager *mgr, const char *id);

gboolean       duc_mod_manager_enable(DucModManager *mgr, const char *id);
gboolean       duc_mod_manager_disable(DucModManager *mgr, const char *id);

DucModInfo    *duc_mod_manager_get(DucModManager *mgr, const char *id);
GSList        *duc_mod_manager_list(DucModManager *mgr);

#endif
