#ifndef DUC_LOG_H
#define DUC_LOG_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#ifdef __cplusplus
extern "C" {
#endif

extern int duc_log_level;

#define duc_log(level, fmt, ...) do { \
    if ((level) >= duc_log_level) { \
        const char *lvl_str = ""; \
        switch (level) { \
            case 0: lvl_str = "DEBUG"; break; \
            case 1: lvl_str = "INFO"; break; \
            case 2: lvl_str = "WARN"; break; \
            case 3: lvl_str = "ERROR"; break; \
        } \
        struct timespec ts; \
        clock_gettime(CLOCK_MONOTONIC, &ts); \
        fprintf(stderr, "[%s] [%ld.%03ld] %s:%d: " fmt "\n", \
                lvl_str, ts.tv_sec, ts.tv_nsec / 1000000, \
                __FILE__, __LINE__, ##__VA_ARGS__); \
    } \
} while (0)

#define duc_debug(fmt, ...) duc_log(0, fmt, ##__VA_ARGS__)
#define duc_info(fmt, ...)  duc_log(1, fmt, ##__VA_ARGS__)
#define duc_warn(fmt, ...)  duc_log(2, fmt, ##__VA_ARGS__)
#define duc_error(fmt, ...) duc_log(3, fmt, ##__VA_ARGS__)

#ifdef __cplusplus
}
#endif

#endif
