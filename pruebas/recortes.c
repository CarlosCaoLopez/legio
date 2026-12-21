/* Prototipo de una ruta: miles de recortes seguidos, cada uno con la página entera pintada debajo.

   Teoremas: el color de una muestra es el del último recorte antes del primero que la deja fuera (Orden.recorta_ok),
   y si las cuatro esquinas están dentro, todo el cuadro lo está (Convexo.dentro_ok). Con eso, una jerarquía: grupos
   de 256 y de 16 recortes con un círculo que cabe en todos ellos. Solo se evalúan los que cruzan el píxel (unos 37 de
   100.000), y cada uno es un semiplano sobre 64 muestras.

     python3 recortes.py ../../pdf-arena && cc -O3 -mcpu=native -fno-math-errno -pthread recortes.c -lm -o recortes
     ./recortes 8 && python3 recortes.py ../../pdf-arena --compara          (en x86, -march=native)

   Aquí los recortes ya vienen como círculos. En el motor hay que sacar del path un círculo inscrito y otro
   circunscrito (o los lados de un polígono convexo) y comprobar que el recorte es convexo. */
#include <math.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { N = 1000, T = 20, A = 16 };                     /* lado de la imagen, de la tesela y de cada grupo */
static const float MEDIA = 0.7072f;                    /* media diagonal de un píxel, por exceso */
typedef struct { float *x, *y, *r; int n; } Circulos;
static Circulos c, g1, g2;                             /* recortes, grupos de 16 y grupos de 256 */
static float (*color)[4], *img, SX[64], SY[64];
static atomic_int sig;

static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec * 1e-9; }
static Circulos pide(int n) { size_t b = (size_t)(n + 64) * 4; return (Circulos){malloc(b), malloc(b), malloc(b), n}; }

/* Un círculo que cabe en `k` círculos seguidos (con un pelo de margen por el redondeo). */
static void agrupa(int a, int k, Circulos *g, int j) {
    double x = 0, y = 0, r = 1e30;
    for (int i = a; i < a + k; i++) { x += c.x[i]; y += c.y[i]; }
    x /= k; y /= k;
    for (int i = a; i < a + k; i++) { double d = c.r[i] - hypot(c.x[i] - x, c.y[i] - y); if (d < r) r = d; }
    g->x[j] = (float)x; g->y[j] = (float)y; g->r[j] = (float)(r - 2e-3);
}
/* Bit j: la muestra j queda fuera del semiplano u <= e. */
static inline uint64_t fuera(const float *restrict u, float e) {
    uint8_t b[64]; uint64_t m = 0;
    for (int j = 0; j < 64; j++) b[j] = u[j] > e;
    for (int k = 0; k < 8; k++) { uint64_t w; memcpy(&w, b + 8 * k, 8); m |= ((w * UINT64_C(0x0102040810204080)) >> 56) << (8 * k); }
    return m;
}
typedef struct { Circulos g; int *de; } Lista;         /* grupos por mirar en una tesela y cuál es cada uno */

static inline float lejos(float x, float y) { return sqrtf(x * x + y * y); }

/* Los grupos de 16 que no contienen la tesela entera; se para en cuanto un recorte la deja toda fuera. */
static int candidatos(float px, float py, Lista *l) {
    const float h = T * MEDIA; int k = 0;
    for (int i = 0; i < g2.n; i++) {
        if (lejos(px - g2.x[i], py - g2.y[i]) + h <= g2.r[i]) continue;
        for (int j = i * A; j < (i + 1) * A && j < g1.n; j++)
            if (lejos(px - g1.x[j], py - g1.y[j]) + h > g1.r[j]) {
                l->g.x[k] = g1.x[j]; l->g.y[k] = g1.y[j]; l->g.r[k] = g1.r[j]; l->de[k++] = j;
            }
        const int p = i * A * A;
        if (lejos(px - c.x[p], py - c.y[p]) - h > c.r[p]) break;
    }
    return k;
}
static void pixel(float px, float py, const Lista *l, int k, float *sal) {
    uint64_t viva = ~UINT64_C(0);                      /* muestras que ningún recorte ha dejado fuera todavía */
    float q[4] = {0}, nx = 9, ny = 9, u[64];
    for (int o = 0; o < k && viva; o += 32) {
        const int m = k - o < 32 ? k - o : 32;
        uint8_t cruza[32]; int alguno = 0;
        for (int i = 0; i < m; i++) cruza[i] = lejos(px - l->g.x[o + i], py - l->g.y[o + i]) + MEDIA > l->g.r[o + i];
        for (int i = 0; i < m; i++) alguno |= cruza[i];
        for (int i = 0; alguno && i < m && viva; i++) if (cruza[i]) {
            const int a = l->de[o + i] * A, b = c.n - a < A ? c.n - a : A;
            float dx[A], dy[A], d[A];
            for (int j = 0; j < b; j++) { dx[j] = px - c.x[a + j]; dy[j] = py - c.y[a + j]; d[j] = lejos(dx[j], dy[j]); }
            for (int j = 0; j < b && viva; j++) {
                const float e = c.r[a + j] - d[j];     /* del centro del píxel al borde del recorte */
                if (e >= MEDIA) continue;
                uint64_t mueren = viva;
                if (e > -MEDIA) {
                    const float iv = 1 / d[j], mx = dx[j] * iv, my = dy[j] * iv;
                    if (fabsf(mx - nx) + fabsf(my - ny) > 0.004f) {   /* la normal casi nunca cambia de uno al siguiente */
                        nx = mx; ny = my;
                        for (int s = 0; s < 64; s++) u[s] = nx * SX[s] + ny * SY[s];
                    }
                    mueren &= fuera(u, e);
                }
                if (!mueren) continue;
                viva &= ~mueren;
                static const float papel[4] = {1, 1, 1, 0};
                const float *t = a + j ? color[a + j - 1] : papel, w = (float)__builtin_popcountll(mueren);
                for (int s = 0; s < 4; s++) q[s] += w * t[s];
            }
        }
    }
    const float w = (float)__builtin_popcountll(viva);
    for (int s = 0; s < 3; s++) sal[s] = (q[s] + w * color[c.n - 1][s]) * (1 / 64.f);
}
static void *hilo(void *nada) {
    Lista l = {pide(g1.n), malloc((size_t)(g1.n + 64) * sizeof(int))};
    for (int i; (i = atomic_fetch_add(&sig, 1)) < (N / T) * (N / T);) {
        const int x0 = i % (N / T) * T, y0 = i / (N / T) * T;
        const int k = candidatos((float)x0 + T / 2.f, (float)y0 + T / 2.f, &l);
        for (int y = y0; y < y0 + T; y++) for (int x = x0; x < x0 + T; x++)
            pixel((float)x + .5f, (float)y + .5f, &l, k, img + 3 * ((N - 1 - y) * N + x));
    }
    free(l.g.x); free(l.g.y); free(l.g.r); free(l.de);
    return nada;
}
int main(int argc, char **argv) {
    const int nh = argc > 1 ? atoi(argv[1]) : 1;
    FILE *f = fopen("recortes.bin", "rb");
    if (!f || nh < 1 || nh > 64) { fputs("uso: python3 recortes.py ARENA && ./recortes HILOS (1-64)\n", stderr); return 1; }
    fseek(f, 0, SEEK_END); const int n = (int)(ftell(f) / 24); rewind(f);
    float (*v)[6] = malloc((size_t)n * 24);
    if (!v || n < 1 || fread(v, 24, (size_t)n, f) != (size_t)n) return 1;
    c = pide(n); g1 = pide((n + A - 1) / A); g2 = pide((n + A * A - 1) / (A * A));
    color = malloc((size_t)n * 16); img = calloc(N * N * 3, 4);
    for (int i = 0; i < n; i++) { c.x[i] = v[i][0]; c.y[i] = v[i][1]; c.r[i] = v[i][2]; for (int s = 0; s < 3; s++) color[i][s] = v[i][3 + s]; color[i][3] = 0; }
    for (int j = 0; j < 64; j++) {                     /* 64 muestras giradas, para que un borde recto no las mate de 8 en 8 */
        const int a = j % 8, b = j / 8;
        SX[j] = ((float)a + ((float)b + .5f) / 8) / 8 - .5f; SY[j] = ((float)b + ((float)(a * 5 % 8) + .5f) / 8) / 8 - .5f;
    }
    double mejor = 1e9;
    for (int r = 0; r < 7; r++) {
        const double t = ahora(); pthread_t h[64];
        for (int i = 0; i < g1.n; i++) agrupa(i * A, n - i * A < A ? n - i * A : A, &g1, i);
        for (int i = 0; i < g2.n; i++) agrupa(i * A * A, n - i * A * A < A * A ? n - i * A * A : A * A, &g2, i);
        atomic_store(&sig, 0);
        for (int i = 0; i < nh; i++) if (pthread_create(&h[i], NULL, hilo, NULL)) return 1;
        for (int i = 0; i < nh; i++) pthread_join(h[i], NULL);
        const double d = ahora() - t; if (d < mejor) mejor = d;
    }
    printf("%d recortes, %d hilos: %.1f ms\n", n, nh, mejor * 1e3);
    f = fopen("recortes_img.bin", "wb");
    return !f || fwrite(img, 4, N * N * 3, f) != N * N * 3 || fclose(f);
}
