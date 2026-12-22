// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Un grupo de hilos y un contador atómico: quien acaba coge el siguiente índice. Giran un rato antes de dormir.
#include "comun.h"
#include <pthread.h>
#include <sched.h>
#include <stdarg.h>
#include <stdio.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <pthread/qos.h>
#endif
#if defined(__x86_64__)
#define RESPIRA() __builtin_ia32_pause()
#else
#define RESPIRA() __asm__ volatile("yield")
#endif

enum { MAX_HILOS = 64 };
static const double GIRO_S = 0.005;                       // que no se duerman mientras una página se lee en serie: medidas/bandas.md. En un Mac, sin medir
static const double CEDE_S = 20e-6;                      // a partir de aquí, quien espera cede el sitio: con otros programas en marcha, girar sin más los estorba a todos
static const double ROBO_S = 100e-6;
static pthread_mutex_t cerrojo = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t aviso = PTHREAD_COND_INITIALIZER;
static struct { _Alignas(LINEA_CACHE) atomic_int sig; _Alignas(LINEA_CACHE) atomic_int dentro; _Alignas(LINEA_CACHE) atomic_uint vuelta; } T;
static Tarea la_f; static void *el_ctx; static int la_n, nh = 1;
static _Thread_local int ocupado;

double ahora_s(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }

static void trabaja(int yo) {
    ocupado = 1;
    for (int i; (i = atomic_fetch_add_explicit(&T.sig, 1, memory_order_relaxed)) < la_n;) la_f(el_ctx, i, yo);
    ocupado = 0;
}
static void *hilo(void *p) {
    const int yo = (int)(intptr_t)p;
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
    unsigned vista = 0;
    for (;;) {
        const double t0 = ahora_s();
        while (atomic_load_explicit(&T.vuelta, memory_order_acquire) == vista) {
            for (int k = 0; k < 64; k++) RESPIRA();
            double t = ahora_s() - t0; if (t > CEDE_S) { sched_yield(); const double u = ahora_s() - t0; t = u - t > ROBO_S ? GIRO_S + 1 : u; }   // si al ceder ha entrado otro, a dormir
            if (t > GIRO_S) {
                pthread_mutex_lock(&cerrojo);
                while (atomic_load(&T.vuelta) == vista) pthread_cond_wait(&aviso, &cerrojo);
                pthread_mutex_unlock(&cerrojo);
            }
        }
        vista = atomic_load_explicit(&T.vuelta, memory_order_acquire);
        trabaja(yo);
        atomic_fetch_sub_explicit(&T.dentro, 1, memory_order_release);
    }
    return NULL;
}
void hilos_empieza(int n) {
    if (n <= 0) n = (int)sysconf(_SC_NPROCESSORS_ONLN);
    n = imax(1, imin(n, MAX_HILOS));
    pthread_attr_t a; pthread_attr_init(&a); pthread_attr_setstacksize(&a, 4u << 20); pthread_attr_setdetachstate(&a, PTHREAD_CREATE_DETACHED);
    for (int i = 1; i < n; i++) { pthread_t h; if (pthread_create(&h, &a, hilo, (void *)(intptr_t)i)) break; nh = i + 1; }
    pthread_attr_destroy(&a);
}
int hilos_cuantos(void) { return nh; }
void reparte(int n, Tarea f, void *ctx) {
    if (n <= 0) return;
    if (n == 1 || nh == 1 || ocupado) { const int o = ocupado; ocupado = 1; for (int i = 0; i < n; i++) f(ctx, i, 0); ocupado = o; return; }
    la_f = f; el_ctx = ctx; la_n = n;
    atomic_store(&T.sig, 0); atomic_store(&T.dentro, nh - 1);
    pthread_mutex_lock(&cerrojo);
    atomic_fetch_add(&T.vuelta, 1);
    pthread_cond_broadcast(&aviso);
    pthread_mutex_unlock(&cerrojo);
    trabaja(0);
    for (int k = 0; atomic_load_explicit(&T.dentro, memory_order_acquire); k++) if (k < 512) RESPIRA(); else sched_yield();
}

// ---- memoria de la página
// Los bloques se guardan de una página a otra: pedir páginas nuevas al núcleo y estrenarlas cuesta más que dibujar una página normal.
struct Bloque { Bloque *sig; size_t n; int usado; char pad[44]; };
static pthread_mutex_t de_libres = PTHREAD_MUTEX_INITIALIZER;   // varios hilos piden a la vez, cada uno para su Memoria
static Bloque *libres; static size_t en_libres; enum { GUARDA = 256 << 20 };
static Bloque *bloque(Memoria *m, size_t n) {
    if (n > m->tope || m->total > m->tope - n) falla(m, "demasiada memoria");
    n = (n + 65535) & ~(size_t)65535; Bloque **mejor = NULL;
    if (m->comun && atomic_fetch_add(m->comun, n) + n > m->tope) falla(m, "demasiada memoria");
    pthread_mutex_lock(&de_libres);
    for (Bloque **q = &libres; *q; q = &(*q)->sig) if ((*q)->n >= n && (*q)->n <= 2 * n && (!mejor || (*q)->n < (*mejor)->n)) mejor = q;
    Bloque *b = mejor ? *mejor : NULL;
    if (b) { *mejor = b->sig; en_libres -= b->n; }
    pthread_mutex_unlock(&de_libres);
    if (b) { b->usado = 1; b->sig = m->lista; m->lista = b; m->total += b->n; return b; }
    b = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (b == MAP_FAILED) falla(m, "no hay memoria");
#ifdef MADV_HUGEPAGE
    if (n >= 16u << 20) madvise(b, n, MADV_HUGEPAGE);    // en Linux, estrenar páginas de 4 KB desde 16 hilos es lo que más pesa
#endif
    b->n = n; b->sig = m->lista; m->lista = b; m->total += n;
    return b;
}
void *pide(Memoria *m, size_t n) {
    if (n > (size_t)1 << 40) falla(m, "tamaño absurdo");
    n = (n + 63) & ~(size_t)63;
    if (n > 1u << 20) return (char *)bloque(m, n + sizeof(Bloque)) + sizeof(Bloque);
    if ((size_t)(m->fin - m->p) < n) { const size_t t = m->paso ? m->paso : 4u << 20; Bloque *b = bloque(m, t); m->p = (char *)b + sizeof *b; m->fin = (char *)b + t; }
    void *r = m->p; m->p += n;
    return r;
}
// Con páginas de 2 MB, si varios hilos estrenan la misma a la vez, cada uno pone a cero una entera y sobran todas menos una: medidas/memoria.md.
typedef struct { volatile char *p; size_t n; } Nueva; enum { DOS_MB = 2 << 20 };
#ifdef MADV_HUGEPAGE
static void toca(void *v, int i, int hilo) { const Nueva *c = v; (void)hilo; const size_t a = (size_t)i * DOS_MB; if (a < c->n) c->p[a] = 0; }
#endif
void estrena_entre(void *p, size_t n) {
#ifdef MADV_HUGEPAGE
    const size_t sobra = (DOS_MB - (uintptr_t)p % DOS_MB) % DOS_MB; if (n < 4 * (size_t)DOS_MB) return;
    Nueva c = {(char *)p + sobra, n - sobra}; reparte((int)((n - sobra + DOS_MB - 1) / DOS_MB), toca, &c);
#else
    (void)p; (void)n;
#endif
}
enum { PIEZA = 8 << 20 };
static void vacia(void *v, int i, int hilo) { const Nueva *c = v; (void)hilo; const size_t a = (size_t)i * PIEZA; madvise((void *)(uintptr_t)(c->p + a), c->n - a < PIEZA ? c->n - a : PIEZA, MADV_DONTNEED); }
void devuelve(void *p, size_t n) {
    if (n >= 8 * (size_t)PIEZA) { Nueva c = {p, n}; reparte((int)((n + PIEZA - 1) / PIEZA), vacia, &c); }
    munmap(p, n);
}
void *pide_entre(Memoria *m, size_t n) { void *p = pide(m, n); if (n >= 16u << 20 && !m->lista->usado) estrena_entre(p, n); return p; }
typedef struct { char *p; size_t n; } Cero;
static void cero(void *v, int i, int hilo) { const Cero *c = v; (void)hilo; const size_t a = (size_t)i << 18; memset(c->p + a, 0, c->n - a < 1u << 18 ? c->n - a : 1u << 18); }
void *pide0(Memoria *m, size_t n) {                       // lo grande recién salido de mmap ya es cero
    void *p = pide(m, n); if (n <= 1u << 20) { memset(p, 0, n); return p; }
    if (m->lista->usado) { Cero c = {p, n}; reparte((int)((n + (1u << 18) - 1) >> 18), cero, &c); }
    return p;
}
void hereda(Memoria *m, Memoria *de) {
    if (!de->lista) return;
    Bloque *b = de->lista; while (b->sig) b = b->sig;
    b->sig = m->lista; m->lista = de->lista; m->total += de->total; de->lista = NULL; de->p = de->fin = NULL; de->total = 0;
}
typedef struct { char *p; size_t n; } Resto_;
static void uno_fuera(void *v, int i, int hilo) { const Resto_ *r = (Resto_ *)v + i; (void)hilo; madvise(r->p, r->n, MADV_DONTNEED); }
void suelta_todo(Memoria *m) {
    Bloque *fuera = NULL;
    pthread_mutex_lock(&de_libres);
    for (Bloque *b = m->lista, *s; b; b = s) { s = b->sig; if (b->n <= GUARDA - en_libres) { en_libres += b->n; b->sig = libres; libres = b; } else { b->sig = fuera; fuera = b; } }
    pthread_mutex_unlock(&de_libres);
    // Vaciar las páginas es lo que cuesta y se puede hacer a la vez; munmap de lo ya vacío, no. En piezas iguales: un bloque puede ser cien veces otro.
    // La primera página de cada bloque queda para el final, que lleva la lista.
    size_t k = 0, tot = 0; for (Bloque *b = fuera; b; b = b->sig) { k += b->n / PIEZA + 1; tot += b->n; }
    if (tot >= 8 * (size_t)PIEZA && k < INT32_MAX) {
        Resto_ *v = malloc(k * sizeof *v);
        if (v) {
            k = 0; for (Bloque *b = fuera; b; b = b->sig) for (size_t a = 16384; a < b->n; a += PIEZA) v[k++] = (Resto_){(char *)b + a, b->n - a < PIEZA ? b->n - a : PIEZA};
            reparte((int)k, uno_fuera, v); free(v);
            for (Bloque *b = fuera, *s; b; b = s) { s = b->sig; munmap(b, b->n); }
            fuera = NULL;
        }
    }
    for (Bloque *b = fuera, *s; b; b = s) { s = b->sig; devuelve(b, b->n); }
    m->lista = NULL; m->p = m->fin = NULL; m->total = 0;
}
void falla(Memoria *m, const char *motivo) { m->lanza(m->quien, motivo); abort(); }
void crece_vec(Memoria *m, void **v, size_t *cap, size_t n, size_t tam) {
    const size_t c = *cap ? *cap * 2 : 16;
    void *p = pide(m, c * tam);
    if (n) memcpy(p, *v, n * tam);
    *v = p; *cap = c;
}
void cronica(const char *fmt, ...) {
    static int si = -1;
    if (si < 0) si = getenv("MOTOR_CRONICA") != NULL;
    if (!si) return;
    va_list a; va_start(a, fmt); vfprintf(stderr, fmt, a); va_end(a); fputc('\n', stderr);
}
