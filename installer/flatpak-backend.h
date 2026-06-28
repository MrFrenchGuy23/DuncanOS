#ifndef DUC_FLATPAK_BACKEND_H
#define DUC_FLATPAK_BACKEND_H

#include <glib.h>
#include <gio/gio.h>

G_BEGIN_DECLS

typedef struct {
    char *id;
    char *name;
    char *summary;
    char *version;
    char *branch;
    char *origin;
} FlatpakSearchResult;

typedef struct {
    char *id;
    char *name;
    char *summary;
    char *version;
    char *branch;
    char *origin;
    char *license;
    char *homepage;
    char *publisher;
    uint64_t installed_size;
    char **permissions;
    GList *dependencies;
} FlatpakAppInfo;

typedef void (*FlatpakProgressCallback)(const char *status, double percentage,
                                        const char *downloaded,
                                        const char *total,
                                        gpointer user_data);

gboolean       flatpak_check_available(GError **error);
GPtrArray *    flatpak_search(const char *query, GError **error);
FlatpakAppInfo *flatpak_get_info(const char *app_id, GError **error);
GPtrArray *    flatpak_list_installed(GError **error);
gboolean       flatpak_run_install(const char *app_id,
                                   FlatpakProgressCallback cb,
                                   gpointer user_data,
                                   GCancellable *cancellable,
                                   GError **error);
gboolean       flatpak_run_remove(const char *app_id, GError **error);
gboolean       flatpak_run_update(const char *app_id,
                                  FlatpakProgressCallback cb,
                                  gpointer user_data,
                                  GCancellable *cancellable,
                                  GError **error);
gboolean       flatpak_run_update_all(FlatpakProgressCallback cb,
                                      gpointer user_data,
                                      GCancellable *cancellable,
                                      GError **error);
char **        flatpak_get_permissions(const char *app_id, GError **error);
GList *        flatpak_get_dependencies(const char *app_id, GError **error);
const char *   flatpak_permission_section(const char *perm);

void           flatpak_search_result_free(FlatpakSearchResult *r);
void           flatpak_app_info_free(FlatpakAppInfo *info);

G_END_DECLS

#endif
