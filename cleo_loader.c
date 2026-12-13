// CLEO-style file loader for GTA SA iOS (non-jailbreak, injected dylib).
// Redirects the game's read-only file opens to Documents/CLEO/<same file name>
// when such a file exists. Anything not found falls through to the original.
// CLEO_MODE: 0 = do nothing (injection test), 1 = mkdir+log only, 2 = full loader.
#ifndef CLEO_MODE
#define CLEO_MODE 2
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifndef HOST_TEST
#include <dirent.h>
#include <dlfcn.h>
#include <signal.h>
#include <stdint.h>
#include <execinfo.h>
#include <mach-o/dyld.h>
#include "fishhook.h"
#endif

static char g_dir[1024];
static FILE *(*real_fopen)(const char *, const char *);
static int (*real_stat)(const char *, struct stat *);

static void log_line(const char *fmt, ...) {
    if (!g_dir[0] || !real_fopen) return;
    int saved = errno;
    char p[1100];
    snprintf(p, sizeof p, "%s/cleo_loader.log", g_dir);
    FILE *f = real_fopen(p, "a");
    if (f) {
        va_list ap;
        va_start(ap, fmt);
        vfprintf(f, fmt, ap);
        va_end(ap);
        fputc('\n', f);
        fclose(f);
    }
    errno = saved;
}

// Returns 1 and fills `out` when Documents/CLEO/<basename(path)> exists.
// `mode` may be NULL (stat). Only plain read opens are redirected.
int resolve_override(const char *dir, const char *path, const char *mode,
                     char *out, size_t n) {
    if (!dir || !dir[0] || !path) return 0;
    if (mode && (mode[0] != 'r' || strchr(mode, '+'))) return 0;
    if (strstr(path, "/Documents/CLEO/")) return 0;  // never redirect ourselves
    const char *b = path;
    for (const char *p = path; *p; ++p)
        if (*p == '/' || *p == '\\') b = p + 1;
    if (!*b || strlen(b) > 128) return 0;
    snprintf(out, n, "%s/%s", dir, b);
    return access(out, R_OK) == 0;
}

#ifndef HOST_TEST
static int g_trace_fopen = 300;
static int g_trace_stat = 100;

static void crash_handler(int sig, siginfo_t *si, void *uc) {
    (void)uc;
    void *bt[32];
    int n = backtrace(bt, 32);
    intptr_t slide = _dyld_get_image_vmaddr_slide(0);
    log_line("CRASH sig=%d fault_addr=%p slide=0x%lx", sig, si ? si->si_addr : 0,
             (unsigned long)slide);
    for (int i = 0; i < n; i++)
        log_line("  bt[%d] addr=%p unslid=0x%lx", i, bt[i],
                 (unsigned long)((uintptr_t)bt[i] - (uintptr_t)slide));
    signal(sig, SIG_DFL);
    raise(sig);
}

// On a failed open, record why and what the containing folder really holds.
static void diag_fail(const char *path) {
    int err = errno;
    log_line("  errno=%d (%s)", err, strerror(err));
    char dir[1100];
    snprintf(dir, sizeof dir, "%s", path);
    char *sl = strrchr(dir, '/');
    if (sl) *sl = 0;
    DIR *d = opendir(dir);
    if (!d) {
        log_line("  opendir(%s) failed errno=%d", dir, errno);
    } else {
        struct dirent *e;
        int n = 0;
        while ((e = readdir(d)) && n < 60) {
            log_line("  ls: %s", e->d_name);
            n++;
        }
        closedir(d);
    }
    errno = err;
}

static FILE *my_fopen(const char *path, const char *mode) {
    char alt[1200];
    if (resolve_override(g_dir, path, mode, alt, sizeof alt)) {
        FILE *f = real_fopen(alt, mode);
        if (f) {
            log_line("fopen override: %s -> %s", path, alt);
            return f;
        }
    }
    FILE *r = real_fopen(path, mode);
    if (g_trace_fopen > 0) {
        int err = errno;
        g_trace_fopen--;
        log_line("fopen %s [%s] -> %s", path ? path : "(null)", mode ? mode : "(null)",
                 r ? "ok" : "FAIL");
        if (!r && path) diag_fail(path);
        errno = err;
    }
    return r;
}

static int my_stat(const char *path, struct stat *st) {
    char alt[1200];
    if (resolve_override(g_dir, path, NULL, alt, sizeof alt) &&
        real_stat(alt, st) == 0) {
        log_line("stat override: %s -> %s", path, alt);
        return 0;
    }
    int rc = real_stat(path, st);
    if (g_trace_stat > 0) {
        int err = errno;
        g_trace_stat--;
        log_line("stat %s -> %d", path ? path : "(null)", rc);
        errno = err;
    }
    return rc;
}

static int marker(const char *name) {
    char p[1100];
    snprintf(p, sizeof p, "%s/%s", g_dir, name);
    return access(p, F_OK) == 0;
}

__attribute__((constructor)) static void cleo_init(void) {
#if CLEO_MODE == 0
    return;
#endif
    const char *home = getenv("HOME");
    if (!home) return;
    snprintf(g_dir, sizeof g_dir, "%s/Documents/CLEO", home);
    mkdir(g_dir, 0755);
    // Call the real functions directly instead of fishhook's saved pointers
    // (a lazy-bound slot would hand back a stub helper, not the function).
    real_fopen = (FILE * (*)(const char *, const char *)) dlsym(RTLD_DEFAULT, "fopen");
    real_stat = (int (*)(const char *, struct stat *))dlsym(RTLD_DEFAULT, "stat");
    if (!real_fopen || !real_stat) return;  // do nothing rather than break the game
#if CLEO_MODE == 1
    log_line("passive mode ready (no hooks), dir=%s", g_dir);
    return;
#endif
    // Runtime switches for debugging: create an empty FOLDER with one of these
    // names inside Documents/CLEO (Files app can do that) to turn a part off.
    int off_fopen = marker("no_fopen");
    int off_stat = marker("no_stat");
    int off_sig = marker("no_signal");
    struct rebinding r[2];
    int nr = 0;
    if (!off_fopen) r[nr++] = (struct rebinding){"fopen", (void *)my_fopen, NULL};
    if (!off_stat) r[nr++] = (struct rebinding){"stat", (void *)my_stat, NULL};
    if (nr) rebind_symbols(r, nr);
    if (!off_sig) {
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = crash_handler;
        sa.sa_flags = SA_SIGINFO;
        sigaction(SIGSEGV, &sa, NULL);
        sigaction(SIGBUS, &sa, NULL);
        sigaction(SIGABRT, &sa, NULL);
        sigaction(SIGILL, &sa, NULL);
    }
    log_line("loader v4 ready, dir=%s fopen=%d stat=%d signal=%d", g_dir, !off_fopen,
             !off_stat, !off_sig);
}
#endif
