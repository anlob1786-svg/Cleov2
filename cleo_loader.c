// CLEO-style file loader for GTA SA iOS (non-jailbreak, injected dylib).
// Redirects the game's read-only file opens to Documents/CLEO/<same file name>
// when such a file exists. Drop a compiled mainV1.scm there to replace the
// game's main script without repacking the IPA. Anything not found falls
// through to the original file, so the game still runs untouched.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#ifndef HOST_TEST
#include <signal.h>
#include <stdint.h>
#include <execinfo.h>
#include <mach-o/dyld.h>
#include "fishhook.h"
#endif

static char g_dir[1024];
static FILE *(*orig_fopen)(const char *, const char *);
static int (*orig_stat)(const char *, struct stat *);

static void log_line(const char *fmt, ...) {
    if (!g_dir[0] || !orig_fopen) return;
    char p[1100];
    snprintf(p, sizeof p, "%s/cleo_loader.log", g_dir);
    FILE *f = orig_fopen(p, "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fclose(f);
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
static int g_trace_left = 400;  // log the first N opens, to see how the game reads files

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

static FILE *my_fopen(const char *path, const char *mode) {
    char alt[1200];
    if (resolve_override(g_dir, path, mode, alt, sizeof alt)) {
        FILE *f = orig_fopen(alt, mode);
        if (f) {
            log_line("fopen override: %s -> %s", path, alt);
            return f;
        }
    }
    FILE *r = orig_fopen(path, mode);
    if (g_trace_left > 0) {
        g_trace_left--;
        log_line("fopen %s [%s] -> %s", path ? path : "(null)", mode ? mode : "(null)",
                 r ? "ok" : "FAIL");
    }
    return r;
}

static int my_stat(const char *path, struct stat *st) {
    char alt[1200];
    if (resolve_override(g_dir, path, NULL, alt, sizeof alt) &&
        orig_stat(alt, st) == 0) {
        log_line("stat override: %s -> %s", path, alt);
        return 0;
    }
    return orig_stat(path, st);
}

__attribute__((constructor)) static void cleo_init(void) {
    const char *home = getenv("HOME");
    if (!home) return;
    snprintf(g_dir, sizeof g_dir, "%s/Documents/CLEO", home);
    mkdir(g_dir, 0755);
    struct rebinding r[] = {
        {"fopen", (void *)my_fopen, (void **)&orig_fopen},
        {"stat", (void *)my_stat, (void **)&orig_stat},
    };
    rebind_symbols(r, 2);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = crash_handler;
    sa.sa_flags = SA_SIGINFO;
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    log_line("loader ready, dir=%s fopen_hooked=%d stat_hooked=%d", g_dir,
             orig_fopen != NULL, orig_stat != NULL);
}
#endif
