/* diag.c - startup diagnostics: step log, memory sampler, crash report
 *
 * Writes every milestone to stderr (prefix [musi-diag]) and to
 * $XDG_CACHE_HOME/musi/startup-<pid>.log (default ~/.cache/musi/).
 * A sampler thread records RSS/swap growth; signal handlers record the
 * last step reached before SIGABRT/SIGSEGV/SIGBUS/SIGFPE.
 */
#include "diag.h"

#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

static int    g_fd    = -1;
static double g_t0    = 0.0;
static char   g_step[192] = "arranque";
static volatile sig_atomic_t g_run = 0;
static pthread_t g_thread;
static int    g_enabled = 0; /* solo con MUSI_DEBUG=1; el juego normal es silencioso */

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static long status_kb(const char *field)
{
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long kb = -1;
    size_t n = strlen(field);
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, field, n)) { sscanf(line + n, " %ld", &kb); break; }
    }
    fclose(f);
    return kb;
}

static void emit(const char *fmt, ...)
{
    if (!g_enabled) return;
    char msg[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof(msg), fmt, ap);
    va_end(ap);

    long rss  = status_kb("VmRSS:");
    long swap = status_kb("VmSwap:");
    char line[600];
    int n = snprintf(line, sizeof(line), "[musi-diag] t=%7.2fs rss=%8ldkB swap=%7ldkB  %s\n",
                     now_s() - g_t0, rss, swap, msg);
    fputs(line, stderr);
    if (g_fd >= 0) {
        ssize_t rc = write(g_fd, line, (size_t)n);
        (void)rc;
    }
}

static void *sampler(void *arg)
{
    (void)arg;
    long last_rss = -1, last_log_rss = -1;
    double last_beat = g_t0;
    while (g_run) {
        struct timespec ts = { 0, 100 * 1000 * 1000 };
        nanosleep(&ts, NULL);
        if (!g_run) break;
        long rss = status_kb("VmRSS:");
        if (rss < 0) continue;
        if (last_rss >= 0 && labs(rss - last_rss) < 512) {
            if (now_s() - last_beat < 2.0) { last_rss = rss; continue; }
        }
        last_beat = now_s();
        emit("muestra (paso=%s)", g_step);
        last_log_rss = rss;
        (void)last_log_rss;
        last_rss = rss;
    }
    return NULL;
}

static void crash_handler(int sig)
{
    if (g_fd >= 0) {
        /* solo funciones async-signal-safe (write, aritmetica); snprintf no
         * lo es y puede bloquear con el allocador retenido por el crash */
        char line[160];
        size_t n = 0;
        const char *pre = "[musi-diag] CRASH senal=";
        for (const char *s = pre; *s && n < sizeof(line) - 1; s++) line[n++] = *s;
        int v = sig;
        if (v < 0) { line[n++] = '-'; v = -v; }
        char num[12];
        int m = 0;
        do { num[m++] = (char)('0' + v % 10); v /= 10; } while (v && m < 12);
        while (m > 0 && n < sizeof(line) - 1) line[n++] = num[--m];
        unsigned t = (unsigned)((now_s() - g_t0) * 100.0);   /* centesimas */
        const char *mid = " tras t=";
        for (const char *s = mid; *s && n < sizeof(line) - 1; s++) line[n++] = *s;
        v = (int)(t / 100);
        m = 0;
        do { num[m++] = (char)('0' + v % 10); v /= 10; } while (v && m < 12);
        while (m > 0 && n < sizeof(line) - 1) line[n++] = num[--m];
        if (n < sizeof(line) - 1) line[n++] = '.';
        v = (int)(t % 100);
        m = 0;
        do { num[m++] = (char)('0' + v % 10); v /= 10; } while (v && m < 2);
        while (m > 0 && n < sizeof(line) - 1) line[n++] = num[--m];
        const char *mid2 = "s  ultimo paso: ";
        for (const char *s = mid2; *s && n < sizeof(line) - 1; s++) line[n++] = *s;
        for (const char *s = g_step[0] ? g_step : "?"; *s && n < sizeof(line) - 1; s++)
            line[n++] = *s;
        if (n < sizeof(line) - 1) line[n++] = '\n';
        ssize_t rc = write(g_fd, line, n);
        (void)rc;
        rc = write(STDERR_FILENO, line, n);
        (void)rc;
    }
    signal(sig, SIG_DFL);
    raise(sig);
}

void diag_init(void)
{
    g_t0 = now_s();
    g_enabled = getenv("MUSI_DEBUG") != NULL;
    if (!g_enabled) {
        signal(SIGABRT, crash_handler);
        signal(SIGSEGV, crash_handler);
        signal(SIGBUS,  crash_handler);
        signal(SIGFPE,  crash_handler);
        return;
    }

    const char *base = getenv("XDG_CACHE_HOME");
    if (!base || !*base) {
        const char *home = getenv("HOME");
        static char buf[512];
        snprintf(buf, sizeof(buf), "%s/.cache", home && *home ? home : "/tmp");
        base = buf;
    }
    char dir[560], path[620];
    snprintf(dir, sizeof(dir), "%s/musi", base);
    mkdir(dir, 0755);
    snprintf(path, sizeof(path), "%s/startup-%d.log", dir, (int)getpid());
    g_fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);

    long total = -1, avail = -1;
    FILE *f = fopen("/proc/meminfo", "r");
    if (f) {
        char l[256];
        while (fgets(l, sizeof(l), f)) {
            if (!strncmp(l, "MemTotal:", 9))     sscanf(l + 9, " %ld", &total);
            if (!strncmp(l, "MemAvailable:", 13)) sscanf(l + 13, " %ld", &avail);
        }
        fclose(f);
    }

    char msg[1100];
    snprintf(msg, sizeof(msg), "diag: pid=%d log=%s | sistema: MemTotal=%ldkB MemAvailable=%ldkB",
             (int)getpid(), g_fd >= 0 ? path : "<stderr>", total, avail);
    emit("%s", msg);

    signal(SIGABRT, crash_handler);
    signal(SIGSEGV, crash_handler);
    signal(SIGBUS,  crash_handler);
    signal(SIGFPE,  crash_handler);

    g_run = 1;
    if (pthread_create(&g_thread, NULL, sampler, NULL) != 0) g_run = 0;
}

void diag_step(const char *fmt, ...)
{
    char tmp[192];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (!strcmp(tmp, g_step)) return;
    snprintf(g_step, sizeof(g_step), "%s", tmp);
    emit("paso: %s", tmp);
}

void diag_shutdown(void)
{
    if (!g_enabled) return;
    g_run = 0;
    pthread_join(g_thread, NULL);
    emit("fin");
    if (g_fd >= 0) { close(g_fd); g_fd = -1; }
}
