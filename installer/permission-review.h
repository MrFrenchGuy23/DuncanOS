#ifndef DUC_PERMISSION_REVIEW_H
#define DUC_PERMISSION_REVIEW_H

#include <glib.h>

G_BEGIN_DECLS

typedef enum {
    DUC_PERM_LOW,
    DUC_PERM_MEDIUM,
    DUC_PERM_HIGH,
} DucPermissionRisk;

typedef struct {
    const char *id;
    const char *label;
    const char *explanation;
    DucPermissionRisk risk;
} PermissionEntry;

const PermissionEntry *permission_lookup(const char *perm_id,
                                         const char *section);
void permission_print_list(const char * const *permissions, int width);
const char *permission_risk_color(DucPermissionRisk risk);
const char *permission_risk_label(DucPermissionRisk risk);

G_END_DECLS

#endif
