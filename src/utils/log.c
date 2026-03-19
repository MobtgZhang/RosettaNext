#include "rosetta/log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static log_level_t g_min_level = LOG_INFO;
static FILE       *g_log_file = NULL;

static const char *level_names[] = {
    "TRACE", "DEBUG", "INFO", "WARN", "ERROR", "FATAL"
};

static const char *level_colors[] = {
    "\033[90m",   /* TRACE: gray */
    "\033[36m",   /* DEBUG: cyan */
    "\033[32m",   /* INFO:  green */
    "\033[33m",   /* WARN:  yellow */
    "\033[31m",   /* ERROR: red */
    "\033[35m",   /* FATAL: magenta */
};

void log_init(log_level_t min_level, const char *log_file)
{
    g_min_level = min_level;
    if (log_file) {
        g_log_file = fopen(log_file, "w");
    }
}

void log_shutdown(void)
{
    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = NULL;
    }
}

void log_set_level(log_level_t level)
{
    g_min_level = level;
}

void log_msg(log_level_t level, const char *file, int line,
             const char *fmt, ...)
{
    if (level < g_min_level)
        return;

    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    char time_buf[32];
    strftime(time_buf, sizeof(time_buf), "%H:%M:%S", tm_info);

    /* 只取文件名，不要完整路径 */
    const char *basename = strrchr(file, '/');
    basename = basename ? basename + 1 : file;

    FILE *out = (level >= LOG_ERROR) ? stderr : stdout;

    fprintf(out, "%s%-5s\033[0m %s %s:%d: ",
            level_colors[level], level_names[level],
            time_buf, basename, line);

    va_list ap;
    va_start(ap, fmt);
    vfprintf(out, fmt, ap);
    va_end(ap);

    fprintf(out, "\n");
    fflush(out);

    if (g_log_file) {
        fprintf(g_log_file, "%-5s %s %s:%d: ",
                level_names[level], time_buf, basename, line);
        va_start(ap, fmt);
        vfprintf(g_log_file, fmt, ap);
        va_end(ap);
        fprintf(g_log_file, "\n");
        fflush(g_log_file);
    }

    if (level == LOG_FATAL) {
        abort();
    }
}
