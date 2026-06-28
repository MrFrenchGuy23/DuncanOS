#ifndef DUC_PROGRESS_REPORTER_H
#define DUC_PROGRESS_REPORTER_H

#include <glib.h>

G_BEGIN_DECLS

typedef struct {
    char current_app[256];
    char status[32];
    double percentage;
    char downloaded[32];
    char total[32];
    gboolean active;
    int terminal_width;
    int spinner_pos;
    gboolean show_spinner;
    GTimer *timer;
} ProgressReporter;

ProgressReporter *progress_reporter_new(void);
void progress_reporter_start(ProgressReporter *pr, const char *app_name);
void progress_reporter_update(ProgressReporter *pr, const char *status,
                               double percentage, const char *downloaded,
                               const char *total);
void progress_reporter_finish(ProgressReporter *pr, gboolean success);
void progress_reporter_free(ProgressReporter *pr);

G_END_DECLS

#endif
