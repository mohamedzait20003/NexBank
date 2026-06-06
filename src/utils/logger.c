#include <time.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>

#include "utils/logger.h"


static FILE *g_log_file = NULL;
static CRITICAL_SECTION g_log_cs;

static int g_initialized = 0;

static const char *level_str[] = {
    "DEBUG",
    "INFO ",
    "WARN ",
    "ERROR",
    "FATAL"
};

int log_init(const char *filepath) {
    InitializeCriticalSection(&g_log_cs);

    if (filepath) {
        g_log_file = fopen(filepath, "a");
        if (!g_log_file)
            return -1;
    }

    g_initialized = 1;
    return 0;
}

void log_close(void) {
    if (!g_initialized)
        return;
    
    EnterCriticalSection(&g_log_cs);

    if (g_log_file) {
        fclose(g_log_file);
        g_log_file = NULL;
    }
    
    g_initialized = 0;
    LeaveCriticalSection(&g_log_cs);
    DeleteCriticalSection(&g_log_cs);
}

void log_write(LogLevel level, const char *file, int line, const char *fmt, ...) {
    char msg[1024];

    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    time_t now = time(NULL);
    struct tm *t = localtime(&now);

    char ts[32];
    strftime(ts, sizeof(ts), "%Y-%m-%d %H:%M:%S", t);

    const char *base = strrchr(file, '\\');
    if (!base)
        base = strrchr(file, '/');
    
    base = base ? base + 1 : file;

    char line_buf[1280];
    snprintf(line_buf, sizeof(line_buf), "[%s] [%s] %s:%d  %s\n", ts, level_str[level], base, line, msg);

    if (g_initialized)
        EnterCriticalSection(&g_log_cs);

    FILE *out = (g_log_file ? g_log_file : stderr);
    fputs(line_buf, out);
    fflush(out);

    if (level <= LOG_LEVEL_INFO && g_log_file) {
        fputs(line_buf, stdout);
        fflush(stdout);
    }

    if (g_initialized) LeaveCriticalSection(&g_log_cs);
}
