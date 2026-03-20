#ifndef AARCH64_EMU_LOG_H
#define AARCH64_EMU_LOG_H

#include <stdarg.h>

typedef enum {
    LOG_TRACE = 0,
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARN,
    LOG_ERROR,
    LOG_FATAL,
} log_level_t;

void log_init(log_level_t min_level, const char *log_file);
void log_shutdown(void);
void log_set_level(log_level_t level);

void log_msg(log_level_t level, const char *file, int line,
             const char *fmt, ...) __attribute__((format(printf, 4, 5)));

#ifdef ROSETTA_DEBUG
#define LOG_TRACE(...) log_msg(LOG_TRACE, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_DEBUG(...) log_msg(LOG_DEBUG, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_INFO(...)  log_msg(LOG_INFO,  __FILE__, __LINE__, __VA_ARGS__)
#define LOG_WARN(...)  log_msg(LOG_WARN,  __FILE__, __LINE__, __VA_ARGS__)
#else
#define LOG_TRACE(...) ((void)0)
#define LOG_DEBUG(...) ((void)0)
#define LOG_INFO(...)  ((void)0)
#define LOG_WARN(...)  ((void)0)
#endif

#define LOG_ERROR(...) log_msg(LOG_ERROR, __FILE__, __LINE__, __VA_ARGS__)
#define LOG_FATAL(...) log_msg(LOG_FATAL, __FILE__, __LINE__, __VA_ARGS__)

#endif /* AARCH64_EMU_LOG_H */
