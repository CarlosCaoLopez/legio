/* ¿Cuánto gana la forma normal? Mismo resultado, la mitad de pasos.
     python3 rondas_gen.py && cc -O3 -mcpu=native -ffp-contract=off -fno-math-errno -fno-trapping-math rondas.c -lm -o rondas && ./rondas
   (en x86, -march=native en vez de -mcpu=native) */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { G = 64 };                 /* puntos por lote: llena los cauces y cabe en registros + L1 */
typedef float V[G];
#define TODOS for (int i = 0; i < G; i++)

static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static float *lee(FILE *f, int n) {
    float *a = malloc((size_t)n * 4);
    if (!a || fread(a, 4, (size_t)n, f) != (size_t)n) { fputs("falta rondas.bin o normal.bin: ejecuta rondas_gen.py\n", stderr); exit(1); }
    return a;
}
static float P, INV;
static inline float reduce(float v) { return fmaf(-rintf(v * INV), P, v); }   /* exacto: |v| < 2^24 */

/* Los dos valores se turnan el sitio (se intercambian los punteros), así que nada se copia. */
static void directo(const float *r, int n, float *restrict x, float *restrict y) {
    for (int j = 0; j < n; j++) {
        const float c = r[2 * j], k = r[2 * j + 1];
        float *restrict a = j & 1 ? y : x, *restrict b = j & 1 ? x : y;
        if (c == 0) TODOS a[i] = reduce(a[i] + fmaf(b[i], b[i], k));
        else        TODOS a[i] = reduce(a[i] + fmaf(b[i], c, k));
    }
    if (n & 1) TODOS { float v = x[i]; x[i] = y[i]; y[i] = v; }
}
static void afin(const float *a, V x, V y) {
    TODOS {
        float u = reduce(x[i]), t = reduce(y[i]);
        x[i] = reduce(fmaf(a[0], u, fmaf(a[1], t, a[2])));
        y[i] = reduce(fmaf(a[3], u, fmaf(a[4], t, a[5])));
    }
}
static void normal(const float *pr, int n, float *restrict u, float *restrict t) {
    for (int j = 0; j < n; j++) {
        const float b = pr[2 * j], d = pr[2 * j + 1];
        float *restrict v = j & 1 ? t : u, *restrict w = j & 1 ? u : t;
        TODOS v[i] = reduce(fmaf(w[i], w[i], fmaf(b, v[i], d)));
    }
    if (n & 1) TODOS { float v = u[i]; u[i] = t[i]; t[i] = v; }
}
int main(void) {
    int h[2], n, tr;
    FILE *f = fopen("rondas.bin", "rb"), *g = fopen("normal.bin", "rb");
    if (!f || !g || fread(h, 4, 2, f) != 2) { fputs("ejecuta antes rondas_gen.py\n", stderr); return 1; }
    const int p = h[0]; n = h[1]; P = (float)p; INV = 1.0f / P;
    if (p > 5787) { fputs("p > 5787: no cabe en float32, va por el camino normal\n", stderr); return 1; }
    float *r = lee(f, 2 * n);
    if (fread(h, 4, 2, g) != 2) return 1;
    tr = h[1];
    int *np = malloc(sizeof(int) * (size_t)tr); float **af = malloc(sizeof(float *) * (size_t)tr), **pr = malloc(sizeof(float *) * (size_t)tr);
    long pasos = 0;
    for (int i = 0; i < tr; i++) { if (fread(&np[i], 4, 1, g) != 1) return 1; af[i] = lee(g, 12); pr[i] = lee(g, 2 * np[i]); pasos += np[i]; }
    static V x __attribute__((aligned(128))), y __attribute__((aligned(128))), a __attribute__((aligned(128))),
             b __attribute__((aligned(128))), c __attribute__((aligned(128))), d __attribute__((aligned(128)));
    TODOS { x[i] = (float)((uint32_t)(i * 2654435761u) % (uint32_t)p); y[i] = (float)((uint32_t)(i * 40503u + 77) % (uint32_t)p); }
    double ta = 1e9, tb = 1e9;
    for (int q = 0; q < 7; q++) {
        TODOS { a[i] = c[i] = x[i]; b[i] = d[i] = y[i]; }
        double t0 = ahora(); directo(r, n, a, b); double t1 = ahora();
        for (int j = 0; j < tr; j++) { afin(af[j], c, d); normal(pr[j], np[j], c, d); afin(af[j] + 6, c, d); }
        double t2 = ahora();
        if (t1 - t0 < ta) ta = t1 - t0;
        if (t2 - t1 < tb) tb = t2 - t1;
    }
    int mal = 0;
    TODOS {
        int64_t u = (int64_t)x[i], t = (int64_t)y[i];
        for (int j = 0; j < n; j++) {
            int64_t cc = ((int64_t)r[2 * j] + p) % p, k = ((int64_t)r[2 * j + 1] + p) % p, z = (u + (cc ? cc * t : t * t) + k) % p;
            u = t; t = z;
        }
#define M(v) ((((int64_t)(v)) % p + p) % p)
        mal += M(a[i]) != u || M(b[i]) != t || M(c[i]) != u || M(d[i]) != t;
    }
    printf("%d rondas -> %ld pasos.  directo %.2f ms, forma normal %.2f ms: %.2fx.  puntos distintos del entero exacto: %d de %d\n",
           n, pasos, ta * 1e3, tb * 1e3, ta / tb, mal, G);
    printf("un millon de pixeles en un nucleo: %.1f s -> %.1f s\n", ta * 1e6 / G, tb * 1e6 / G);
    return mal != 0;
}
