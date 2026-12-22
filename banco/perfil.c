// Perfil por muestreo sin permisos de perf: cc -shared -fPIC -O2 banco/perfil.c -o perfil.so
#define _GNU_SOURCE
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <ucontext.h>
static unsigned long pc[1 << 20]; static atomic_uint n; static unsigned long base;
static void toma(int s, siginfo_t *i, void *u) { (void)s; (void)i; unsigned k = atomic_fetch_add(&n, 1); if (k < 1u << 20) pc[k] = (unsigned long)((ucontext_t *)u)->uc_mcontext.gregs[REG_RIP]; }
__attribute__((constructor)) static void ini(void) {
    char l[512]; FILE *f = fopen("/proc/self/maps", "r"); if (f && fgets(l, sizeof l, f)) base = strtoul(l, NULL, 16); if (f) fclose(f);
    struct sigaction a; memset(&a, 0, sizeof a); a.sa_sigaction = toma; a.sa_flags = SA_SIGINFO | SA_RESTART; sigaction(SIGPROF, &a, NULL);
    struct itimerval t = {{0, 1000}, {0, 1000}}; setitimer(ITIMER_PROF, &t, NULL);
}
__attribute__((destructor)) static void fin(void) {
    struct itimerval t = {{0, 0}, {0, 0}}; setitimer(ITIMER_PROF, &t, NULL); const char *r = getenv("PERFIL_SAL"); FILE *f = fopen(r ? r : "perfil.txt", "w"); if (!f) return;
    unsigned k = atomic_load(&n); if (k > 1u << 20) k = 1u << 20; for (unsigned i = 0; i < k; i++) fprintf(f, "0x%lx\n", pc[i] - base); fclose(f);
}
