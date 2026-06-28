#include "progress-reporter.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <stdlib.h>
#include <math.h>
#ifdef TIOCGWINSZ
#include <sys/ioctl.h>
#include <termios.h>
#endif

static const char *spinner_frames = "|/-\\";

static int get_terminal_width(void)
{
#ifdef TIOCGWINSZ
    struct winsize ws;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 && ws.ws_col > 0)
        return ws.ws_col;
#endif
    const char *cols = getenv("COLUMNS");
    if (cols) {
        int w = atoi(cols);
        if (w > 0) return w;
    }
    return 80;
}

ProgressReporter *progress_reporter_new(void)
{
    ProgressReporter *pr = g_new0(ProgressReporter, 1);
    pr->timer = g_timer_new();
    pr->terminal_width = get_terminal_width();
    pr->spinner_pos = 0;
    pr->show_spinner = TRUE;
    g_strlcpy(pr->downloaded, "0 B", sizeof(pr->downloaded));
    g_strlcpy(pr->total, "?", sizeof(pr->total));
    return pr;
}

void progress_reporter_start(ProgressReporter *pr, const char *app_name)
{
    pr->active = TRUE;
    pr->percentage = 0.0;
    pr->spinner_pos = 0;
    if (app_name)
        g_strlcpy(pr->current_app, app_name, sizeof(pr->current_app));
    g_strlcpy(pr->status, "installing", sizeof(pr->status));
    g_timer_reset(pr->timer);
    g_timer_start(pr->timer);
}

void progress_reporter_update(ProgressReporter *pr, const char *status,
                               double percentage, const char *downloaded,
                               const char *total)
{
    if (!pr->active)
        return;

    if (status)
        g_strlcpy(pr->status, status, sizeof(pr->status));
    if (percentage > 0)
        pr->percentage = percentage;
    if (downloaded && *downloaded)
        g_strlcpy(pr->downloaded, downloaded, sizeof(pr->downloaded));
    if (total && *total)
        g_strlcpy(pr->total, total, sizeof(pr->total));

    int width = pr->terminal_width;
    if (width > 72) width = 72;
    if (width < 40) width = 40;

    int bar_width = width - 30;
    if (bar_width < 10) bar_width = 10;

    int filled = (int)(pr->percentage / 100.0 * bar_width);
    if (filled > bar_width) filled = bar_width;
    if (filled < 0) filled = 0;

    char bar[128];
    int pos = 0;
    bar[pos++] = '[';
    for (int i = 0; i < filled; i++)
        bar[pos++] = '=';
    if (filled < bar_width) {
        bar[pos++] = '>';
        for (int i = filled + 1; i < bar_width; i++)
            bar[pos++] = ' ';
    }
    bar[pos++] = ']';
    bar[pos] = '\0';

    char eta[32] = "";
    double elapsed = g_timer_elapsed(pr->timer, NULL);
    if (pr->percentage > 5.0 && elapsed > 3.0) {
        double total_time = elapsed / (pr->percentage / 100.0);
        double remaining = total_time - elapsed;
        if (remaining > 0) {
            int mins = (int)(remaining / 60);
            int secs = (int)remaining % 60;
            if (mins > 0)
                g_snprintf(eta, sizeof(eta), "%dm %02ds", mins, secs);
            else
                g_snprintf(eta, sizeof(eta), "%ds", secs);
        }
    }

    char spinner[2] = {spinner_frames[pr->spinner_pos % 4], '\0'};
    pr->spinner_pos++;

    printf("\r  %s %-12s  %s %3.0f%%  %6s / %-6s  ETA: %s",
           spinner, pr->status, bar, pr->percentage,
           pr->downloaded, pr->total,
           *eta ? eta : "--");
    fflush(stdout);
}

void progress_reporter_finish(ProgressReporter *pr, gboolean success)
{
    if (!pr->active)
        return;

    pr->active = FALSE;

    int width = pr->terminal_width;
    if (width > 72) width = 72;
    if (width < 40) width = 40;

    int bar_width = width - 30;
    if (bar_width < 10) bar_width = 10;

    char bar[128];
    int pos = 0;
    bar[pos++] = '[';
    for (int i = 0; i < bar_width; i++)
        bar[pos++] = '=';
    bar[pos++] = ']';
    bar[pos] = '\0';

    char elapsed_str[32] = "";
    double elapsed = g_timer_elapsed(pr->timer, NULL);
    int mins = (int)(elapsed / 60);
    int secs = (int)elapsed % 60;
    if (mins > 0)
        g_snprintf(elapsed_str, sizeof(elapsed_str), "%dm %02ds", mins, secs);
    else
        g_snprintf(elapsed_str, sizeof(elapsed_str), "%ds", secs);

    const char *mark = success
        ? "\033[32m\xe2\x9c\x93\033[0m"
        : "\033[31m\xe2\x9c\x97\033[0m";
    printf("\r  %s %-12s  %s 100%%  %6s / %-6s  %s\n",
           mark, success ? "done" : "failed", bar,
           pr->total, pr->total, elapsed_str);
    fflush(stdout);
}

void progress_reporter_free(ProgressReporter *pr)
{
    if (!pr) return;
    g_timer_destroy(pr->timer);
    g_free(pr);
}
