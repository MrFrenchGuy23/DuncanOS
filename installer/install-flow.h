#ifndef DUC_INSTALL_FLOW_H
#define DUC_INSTALL_FLOW_H

#include <glib.h>

G_BEGIN_DECLS

gboolean install_flow_start(const char *app_id);
gboolean install_flow_search(const char *query);
gboolean install_flow_info(const char *app_id);
gboolean install_flow_list(void);
gboolean install_flow_remove(const char *app_id);
gboolean install_flow_update(const char *app_id);
gboolean install_flow_update_all(void);

G_END_DECLS

#endif
