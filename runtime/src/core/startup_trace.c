/*
 * The start-up trace (see include/vt3/vt3_startup.h). One append-only descriptor, one write(2) per
 * line, no allocation, no locks, no stdio buffering: a launch that hangs or dies still leaves the
 * milestones it reached on disk, and a concurrent reader (the Diagnostics screen) always sees whole
 * lines.
 *
 * Nothing here changes what the engine does. It records what happened and in which order, so a
 * white screen or a silent output can be traced to the stage that stopped.
 */
#define _GNU_SOURCE 1

#include "vt3/vt3_startup.h"
#include "vt3/vt3_log.h"

#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#define TRACE_NAME "VT3_STARTUP_DIAGNOSTICS.txt"
#define TRACE_ROTATE_BYTES (512 * 1024)
#define TRACE_LINE 800
#define TRACE_ONCE_MAX 24
#define TRACE_ONCE_NAME 40

static int g_fd = -1;
static int g_tried;
static char g_path[512];
static long long g_start_ns;
static char g_once[TRACE_ONCE_MAX][TRACE_ONCE_NAME];
static int g_nonce;

static long long mono_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000000000ll + ts.tv_nsec;
}

static void write_all(const char *p, size_t n)
{
    while (n) {
        ssize_t w = write(g_fd, p, n);
        if (w <= 0) return;
        p += w;
        n -= (size_t)w;
    }
}

void vt3_startup_open(const char *dir)
{
    if (g_tried) return;
    g_tried = 1;
    g_start_ns = mono_ns();
    if (getenv("VT3_NO_STARTUP_TRACE")) {
        VT3_INFO("startup trace: off (VT3_NO_STARTUP_TRACE)");
        return;
    }
    if (!dir || !dir[0]) return;
    /* The app creates this directory on its first launch; mkdir only covers a cleared one. */
    if (mkdir(dir, 0770) != 0 && errno != EEXIST) {
        VT3_WARN("startup trace: cannot create %s (%s)", dir, strerror(errno));
        return;
    }
    snprintf(g_path, sizeof g_path, "%s/" TRACE_NAME, dir);
    struct stat st;
    if (stat(g_path, &st) == 0 && st.st_size > TRACE_ROTATE_BYTES) {
        char old[600];
        snprintf(old, sizeof old, "%s.1", g_path);
        rename(g_path, old);   /* one previous trace is kept; repeated launches cannot grow this */
    }
    g_fd = open(g_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (g_fd < 0) {
        VT3_WARN("startup trace: cannot open %s (%s)", g_path, strerror(errno));
        g_path[0] = 0;
        return;
    }
    vt3_startup_mark("trace", "session open: %s, pid %ld", g_path, (long)getpid());
}

const char *vt3_startup_path(void)
{
    return g_path;
}

/* One line: wall clock, milliseconds since the trace opened, stage, verdict, detail. */
static void emit(const char *stage, const char *verdict, int code, const char *fmt, va_list ap)
{
    if (g_fd < 0) return;
    char detail[480];
    detail[0] = 0;
    if (fmt) vsnprintf(detail, sizeof detail, fmt, ap);
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    struct tm tmv;
    time_t sec = ts.tv_sec;
    localtime_r(&sec, &tmv);
    long long ms = (mono_ns() - g_start_ns) / 1000000;
    char codes[24];
    codes[0] = 0;
    if (code) snprintf(codes, sizeof codes, " (%d)", code);
    char line[TRACE_LINE];
    int n = snprintf(line, sizeof line, "%04d-%02d-%02d %02d:%02d:%02d.%03ld  +%lldms  %-24s %s%s: %s\n",
                     tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min,
                     tmv.tm_sec, (long)(ts.tv_nsec / 1000000), ms, stage ? stage : "?",
                     verdict, codes, detail);
    if (n <= 0) return;
    if (n >= (int)sizeof line) n = (int)sizeof line - 1;
    write_all(line, (size_t)n);
}

void vt3_startup_mark(const char *stage, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    emit(stage, "ok", 0, fmt, ap);
    va_end(ap);
}

void vt3_startup_fail(const char *stage, int code, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    emit(stage, "FAILED", code, fmt, ap);
    va_end(ap);
    if (g_fd >= 0) fsync(g_fd);
}

void vt3_startup_once(const char *stage, const char *fmt, ...)
{
    if (!stage || !stage[0]) return;
    for (int i = 0; i < g_nonce; i++)
        if (strcmp(g_once[i], stage) == 0) return;
    if (g_nonce < TRACE_ONCE_MAX) {
        snprintf(g_once[g_nonce], TRACE_ONCE_NAME, "%s", stage);
        g_nonce++;
    }
    va_list ap;
    va_start(ap, fmt);
    emit(stage, "ok", 0, fmt, ap);
    va_end(ap);
}

void vt3_startup_flush(void)
{
    if (g_fd >= 0) fsync(g_fd);
}
