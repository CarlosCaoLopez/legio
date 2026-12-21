/* Mide la máquina antes de diseñar nada: el reloj y lo que tarda en subir, crear y despertar hilos, fallos de
   página, lectura de ficheros y ancho de banda. Tarda unos segundos.

     cc -O3 -mcpu=native -pthread sonda.c -o sonda && ./sonda [fichero_de_100_MB_o_mas] | tee sonda.txt
     (en x86, -march=native)

   Con el Mac enchufado, sin modo de bajo consumo y sin nada más trabajando. */
#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include <fcntl.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <pthread/qos.h>
#include <sys/sysctl.h>
#endif

enum { MAXH = 64 };
#define MB (1u << 20)

/* ---------------------------------------------------------------- reloj */
/* En macOS, CLOCK_MONOTONIC (el que usa la arena) va de microsegundo en microsegundo; este, de 42 en 42 ns. */
static double ahora(void) {
#ifdef __APPLE__
    return (double)clock_gettime_nsec_np(CLOCK_UPTIME_RAW) * 1e-9;
#else
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9;
#endif
}
static void duerme(double s) { struct timespec t = {(time_t)s, (long)((s - (double)(time_t)s) * 1e9)}; nanosleep(&t, NULL); }
static void prioridad(void) {
#ifdef __APPLE__
    pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
#endif
}
static inline void respira(void) {
#if defined(__aarch64__)
    __asm__ volatile("yield");
#elif defined(__x86_64__)
    __asm__ volatile("pause");
#endif
}
/* 100 sumas encadenadas por vuelta: un ciclo cada una. */
static void cadena(int vueltas) {
    uint64_t x = 1, y = 3;
    for (int i = 0; i < vueltas; i++)
#if defined(__aarch64__)
        __asm__ volatile(".rept 100\n add %0, %0, %1\n .endr" : "+r"(x) : "r"(y));
#elif defined(__x86_64__)
        __asm__ volatile(".rept 100\n add %1, %0\n .endr" : "+r"(x) : "r"(y));
#else
#error "falta la cadena de sumas para esta arquitectura"
#endif
}
static double ghz(double s) {
    double t0 = ahora(), t; long n = 0;
    do { cadena(50); n += 5000; t = ahora(); } while (t - t0 < s);
    return (double)n / (t - t0) * 1e-9;
}
static int compara(const void *a, const void *b) { double x = *(const double *)a, y = *(const double *)b; return (x > y) - (x < y); }

/* ---------------------------------------------------------------- hilos */
typedef void (*Tarea)(int yo, int n, void *arg);
static struct { Tarea f; void *arg; int n; atomic_int listos, ya, fin; double hecho[MAXH]; } G;
static void *hilo(void *p) {
    int yo = (int)(intptr_t)p;
    prioridad();
    atomic_fetch_add(&G.listos, 1);
    while (!atomic_load_explicit(&G.ya, memory_order_acquire)) respira();
    G.f(yo, G.n, G.arg);
    G.hecho[yo] = ahora();
    return NULL;
}
/* Ejecuta f en n hilos que arrancan a la vez; devuelve lo que tarda el último. */
static double en_hilos(int n, Tarea f, void *arg) {
    pthread_t h[MAXH];
    G.f = f; G.arg = arg; G.n = n; atomic_store(&G.listos, 0); atomic_store(&G.ya, 0);
    for (int i = 0; i < n; i++) if (pthread_create(&h[i], NULL, hilo, (void *)(intptr_t)i)) { perror("pthread_create"); exit(1); }
    while (atomic_load(&G.listos) < n) respira();
    double t0 = ahora(), t = t0;
    atomic_store_explicit(&G.ya, 1, memory_order_release);
    for (int i = 0; i < n; i++) { pthread_join(h[i], NULL); if (G.hecho[i] > t) t = G.hecho[i]; }
    return t - t0;
}

/* ---------------------------------------------------------------- 1. quién es */
static int nucleos(void) { long n = sysconf(_SC_NPROCESSORS_ONLN); return n < 1 ? 1 : n > MAXH ? MAXH : (int)n; }
static void quien(void) {
#ifdef __APPLE__
    static const char *txt[] = {"machdep.cpu.brand_string", "hw.model", "kern.osproductversion"};
    static const char *num[] = {"hw.memsize", "hw.pagesize", "hw.cachelinesize", "hw.nperflevels",
        "hw.perflevel0.physicalcpu", "hw.perflevel0.cpusperl2", "hw.perflevel0.l1dcachesize", "hw.perflevel0.l2cachesize",
        "hw.perflevel1.physicalcpu", "hw.perflevel1.cpusperl2", "hw.perflevel1.l2cachesize"};
    for (size_t i = 0; i < sizeof txt / sizeof *txt; i++) {
        char b[256] = ""; size_t n = sizeof b;
        if (!sysctlbyname(txt[i], b, &n, NULL, 0)) printf("%-28s %s\n", txt[i], b);
    }
    for (size_t i = 0; i < sizeof num / sizeof *num; i++) {
        int64_t v = 0; size_t n = sizeof v;
        if (!sysctlbyname(num[i], &v, &n, NULL, 0)) printf("%-28s %lld\n", num[i], (long long)v);
    }
#else
    printf("nucleos %d  pagina %ld\n", nucleos(), sysconf(_SC_PAGESIZE));
#endif
}

/* ---------------------------------------------------------------- 2. reloj y rampa */
static double GH[MAXH];
static void t_ghz(int yo, int n, void *arg) { (void)n; GH[yo] = ghz(*(double *)arg); }
enum { VENT = 240 };                                    /* ventanas de 0,5 ms */
static float RAMPA[MAXH][VENT];
static void t_rampa(int yo, int n, void *arg) { (void)n; (void)arg; for (int i = 0; i < VENT; i++) RAMPA[yo][i] = (float)ghz(0.0005); }
static void reloj(int nh) {
    puts("\n== Reloj sostenido (GHz de cada hilo, del más rápido al más lento)");
    for (int n = 1; n <= nh; n = n < 4 ? n + 1 : n + 2 > nh && n < nh ? nh : n + 2) {
        double s = 0.25; en_hilos(n, t_ghz, &s);
        qsort(GH, (size_t)n, sizeof *GH, compara);
        printf("%2d hilos:", n); for (int i = n - 1; i >= 0; i--) printf(" %.2f", GH[i]); puts("");
    }
    puts("\n== Rampa: GHz medios tras 400 ms parado (la arena lanza cada lector en frío)");
    static const int en[] = {0, 1, 3, 9, 19, 39, 79, 119, 159, 239};
    printf("%9s", "ms:"); for (size_t i = 0; i < sizeof en / sizeof *en; i++) printf(" %6.1f", (en[i] + 1) * 0.5); puts("");
    int cu[] = {1, nh > 4 ? 4 : nh, nh};
    for (int q = 0; q < 3; q++) {
        if (q && cu[q] == cu[q - 1]) continue;
        duerme(0.4); en_hilos(cu[q], t_rampa, NULL);
        printf("%2d hilos:", cu[q]);
        for (size_t i = 0; i < sizeof en / sizeof *en; i++) {
            double m = 0; for (int h = 0; h < cu[q]; h++) m += (double)RAMPA[h][en[i]];
            printf(" %6.2f", m / cu[q]);
        }
        puts("");
    }
}

/* ---------------------------------------------------------------- 3. crear y despertar */
static void t_nada(int yo, int n, void *arg) { (void)yo; (void)n; (void)arg; }
static struct { pthread_mutex_t m; pthread_cond_t c; int gen, gira; atomic_int agen, listos; double t[MAXH]; } D =
    {.m = PTHREAD_MUTEX_INITIALIZER, .c = PTHREAD_COND_INITIALIZER};
static void *espera(void *p) {
    int yo = (int)(intptr_t)p;
    prioridad();
    for (int g = 1;; g++) {
        if (D.gira) while (atomic_load_explicit(&D.agen, memory_order_acquire) < g) respira();
        else { pthread_mutex_lock(&D.m); while (D.gen < g) pthread_cond_wait(&D.c, &D.m); pthread_mutex_unlock(&D.m); }
        double t = ahora();
        if (yo < 0 || D.t[yo] < 0) return NULL;
        D.t[yo] = t;
        atomic_fetch_add(&D.listos, 1);
    }
}
static void avisa(void) {
    if (D.gira) atomic_fetch_add_explicit(&D.agen, 1, memory_order_release);
    else { pthread_mutex_lock(&D.m); D.gen++; pthread_cond_broadcast(&D.c); pthread_mutex_unlock(&D.m); }
}
static void despertar(int nh) {
    puts("\n== Hilos (microsegundos)");
    double c[50];
    for (int r = 0; r < 50; r++) { double t = ahora(); en_hilos(nh - 1, t_nada, NULL); c[r] = (ahora() - t) * 1e6; }
    qsort(c, 50, sizeof *c, compara);
    printf("crear y unir %d hilos: mediana %.0f, p90 %.0f\n", nh - 1, c[25], c[45]);
    for (D.gira = 0; D.gira < 2; D.gira++) {
        pthread_t h[MAXH]; int n = nh - 1;
        D.gen = 0; atomic_store(&D.agen, 0); atomic_store(&D.listos, 0);
        for (int i = 0; i < n; i++) { D.t[i] = 0; pthread_create(&h[i], NULL, espera, (void *)(intptr_t)i); }
        duerme(0.05);
        static const double pausa[] = {0.0001, 0.001, 0.02};
        for (int q = 0; q < 3; q++) {
            enum { R = 60 }; double pri[R], ult[R];
            for (int r = 0; r < R; r++) {
                if (D.gira || q) duerme(pausa[q]); else { double t = ahora(); while (ahora() - t < pausa[q]) respira(); }
                atomic_store(&D.listos, 0);
                double t0 = ahora(); avisa();
                while (atomic_load(&D.listos) < n) respira();
                pri[r] = 1e9; ult[r] = 0;
                for (int i = 0; i < n; i++) { double d = (D.t[i] - t0) * 1e6; if (d < pri[r]) pri[r] = d; if (d > ult[r]) ult[r] = d; }
            }
            qsort(pri, R, sizeof *pri, compara); qsort(ult, R, sizeof *ult, compara);
            printf("%s, tras %5.1f ms: el primero %7.1f   el último %7.1f (mediana) %8.1f (p90) %8.1f (peor)\n",
                   D.gira ? "girando " : "dormidos", pausa[q] * 1e3, pri[R / 2], ult[R / 2], ult[R * 9 / 10], ult[R - 1]);
        }
        for (int i = 0; i < n; i++) D.t[i] = -1;
        avisa();
        for (int i = 0; i < n; i++) pthread_join(h[i], NULL);
    }
}

/* ---------------------------------------------------------------- 4. memoria */
typedef struct { uint8_t *p, *q; size_t n; atomic_uint_fast64_t suma; } Zona;
static uint64_t suma(const uint8_t *p, size_t n) {
    uint64_t s = 0; const uint64_t *w = (const uint64_t *)(const void *)p;
    for (size_t i = 0; i < n / 8; i++) s += w[i];
    return s;
}
#define PARTE(z, yo, n, a, b) size_t a = (z)->n / (size_t)(n) * (size_t)(yo) & ~(size_t)16383, \
    b = (yo) + 1 == (n) ? (z)->n : (z)->n / (size_t)(n) * (size_t)((yo) + 1) & ~(size_t)16383
static void t_llena(int yo, int n, void *arg) { Zona *z = arg; PARTE(z, yo, n, a, b); memset(z->p + a, yo + 1, b - a); }
static void t_suma(int yo, int n, void *arg) { Zona *z = arg; PARTE(z, yo, n, a, b); atomic_fetch_add(&z->suma, suma(z->p + a, b - a)); }
static void t_copia(int yo, int n, void *arg) { Zona *z = arg; PARTE(z, yo, n, a, b); memcpy(z->q + a, z->p + a, b - a); }
static uint8_t *pide(size_t n) {
    void *p = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (p == MAP_FAILED) { perror("mmap"); exit(1); }
    return p;
}
static void memoria(int nh) {
    puts("\n== Memoria (GB/s)            primera escritura   reescribir      leer    copiar     fallo de página");
    size_t n = 256 * (size_t)MB, pag = (size_t)sysconf(_SC_PAGESIZE);
    for (int h = 1; h <= nh; h = h * 2 > nh && h < nh ? nh : h * 2) {
        Zona z = {.p = pide(n), .q = pide(n), .n = n};
        double a = en_hilos(h, t_llena, &z), b = en_hilos(h, t_llena, &z), c = en_hilos(h, t_suma, &z);
        en_hilos(h, t_copia, &z);
        double d = en_hilos(h, t_copia, &z), g = (double)n * 1e-9;
        printf("%2d hilos: %32.1f %12.1f %9.1f %9.1f %11.2f us/página\n", h, g / a, g / b, g / c, g / d,
               (a - b) * 1e6 / ((double)n / (double)pag));
        munmap(z.p, n); munmap(z.q, n);
    }
}

/* ---------------------------------------------------------------- 5. fichero ya en la caché del sistema */
typedef struct { int fd; size_t n, bloque; atomic_size_t sig; atomic_uint_fast64_t suma; const uint8_t *m; } Fich;
static void t_pread(int yo, int n, void *arg) {
    (void)yo; (void)n; Fich *f = arg; uint8_t *b = aligned_alloc(16384, f->bloque); uint64_t s = 0;
    if (!b) exit(1);
    for (;;) {
        size_t o = atomic_fetch_add(&f->sig, f->bloque);
        if (o >= f->n) break;
        ssize_t l = pread(f->fd, b, f->bloque, (off_t)o);
        if (l <= 0) break;
        s += suma(b, (size_t)l);
    }
    atomic_fetch_add(&f->suma, s); free(b);
}
static void t_mmap(int yo, int n, void *arg) {
    (void)yo; (void)n; Fich *f = arg; uint64_t s = 0;
    for (;;) {
        size_t o = atomic_fetch_add(&f->sig, f->bloque);
        if (o >= f->n) break;
        s += suma(f->m + o, f->n - o < f->bloque ? f->n - o : f->bloque);
    }
    atomic_fetch_add(&f->suma, s);
}
static void fichero(const char *ruta, int nh) {
    Fich f = {.fd = open(ruta, O_RDONLY)}; struct stat st;
    if (f.fd < 0 || fstat(f.fd, &st)) { perror(ruta); return; }
    f.n = (size_t)st.st_size; f.bloque = 4 * MB;
    en_hilos(nh, t_pread, &f);                                       /* a la caché del sistema */
    printf("\n== Leer %s (%.0f MB, en caché) sumando sus bytes (GB/s)\n", strrchr(ruta, '/') ? strrchr(ruta, '/') + 1 : ruta, (double)f.n / 1e6);
    for (int h = 1; h <= nh; h = h * 2 > nh && h < nh ? nh : h * 2) {
        printf("%2d hilos:", h);
        static const unsigned blq[] = {128, 256, 1024, 4096};
        for (int q = 0; q < 4; q++) {
            double m = 1e9; f.bloque = blq[q] * (size_t)1024;
            for (int r = 0; r < 3; r++) { atomic_store(&f.sig, 0); double t = en_hilos(h, t_pread, &f); if (t < m) m = t; }
            printf("  pread %uK %.1f", blq[q], (double)f.n * 1e-9 / m);
        }
        double m = 1e9; f.bloque = MB;
        for (int r = 0; r < 3; r++) {                                 /* cada vez, un mapa nuevo: como en un proceso nuevo */
            void *p = mmap(NULL, f.n, PROT_READ, MAP_PRIVATE, f.fd, 0);
            if (p == MAP_FAILED) { perror("mmap"); return; }
            f.m = p; atomic_store(&f.sig, 0);
            double t = en_hilos(h, t_mmap, &f); if (t < m) m = t;
            munmap(p, f.n);
        }
        printf("  mmap %.1f\n", (double)f.n * 1e-9 / m);
    }
    close(f.fd);
}

int main(int argc, char **argv) {
    int nh = nucleos();
    prioridad();
    quien();
    reloj(nh);
    if (nh > 1) despertar(nh);
    memoria(nh);
    if (argc > 1) fichero(argv[1], nh);
    return 0;
}
