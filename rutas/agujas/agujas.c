// Ruta `agujas`: un relleno con cientos de miles de aristas largas y piezas mucho más finas que un píxel. En vez de ordenar los
// cruces de cada línea se cuentan: COL columnas por píxel y LIN líneas por fila, sumando vueltas. No es un estimador.
#include "../../motor/motor.h"

#ifndef COL
#define COL 256
#endif
#ifndef LIN
#define LIN 4
#endif
enum { ALTO = 4, NL = ALTO * LIN, GRUPO = 32, TROZO = 8192 };   // ALTO filas a la vez; GRUPO tandas de esas por tarea
typedef struct { float x, m; int16_t a, b; int32_t d; } Arista;   // líneas [a, b) de la tanda; x en columnas en la línea 0
typedef struct { float x, m; } Entera;                    // cruza las NL líneas: es lo normal, y ocupa la mitad
typedef struct { int16_t *dif; Entera *e[2], *ord; Arista *ar; uint32_t *de; } Taller;
typedef struct { const Seg *s; size_t n; int x0, y0, w, h; float *cob; Taller *t; } Obra;
static void suma(int16_t *df, const Entera *e, size_t n, float l, float W, int d) {
    float x[64];
    for (size_t k = 0; k < n; k += 64) {
        const size_t m = n - k < 64 ? n - k : 64; for (size_t j = 0; j < m; j++) { const float v = e[k + j].x + e[k + j].m * l; x[j] = v > 0 ? (v < W ? v : W) : 0; }
        for (size_t j = 0; j < m; j++) { const int c = (int)x[j]; df[c] = (int16_t)(df[c] + d); }
    }
}
// Por x, en casillas de 4 píxeles: los cruces seguidos caen cerca y la cuenta no sale de la caché.
static void ordena(Entera *e, Entera *t, size_t n, int w, uint32_t *c) {
    const int k = w / 4 + 2; memset(c, 0, (size_t)(k + 1) * 4); const float q = 1.f / (4 * COL);
    #define CASILLA(v) (entero((v).x * q, 0, k - 1))
    for (size_t i = 0; i < n; i++) c[CASILLA(e[i]) + 1]++;
    for (int i = 0; i < k; i++) c[i + 1] += c[i];
    for (size_t i = 0; i < n; i++) t[c[CASILLA(e[i])]++] = e[i];
    memcpy(e, t, n * sizeof *e);
}
static void banda(void *v, int i, int hilo) {
    Obra *o = v; Taller *T = &o->t[hilo]; const float W = (float)o->w * COL; const int g0 = i * GRUPO * ALTO, g1 = imin(o->h, g0 + GRUPO * ALTO); size_t nd = 0;
    for (size_t k = 0; k < o->n; k++) { const float a = fmin2(o->s[k].y0, o->s[k].y1), b = fmax2(o->s[k].y0, o->s[k].y1); T->de[nd] = (uint32_t)k; nd += (b > (float)(o->y0 + g0)) & (a < (float)(o->y0 + g1)) & (a < b); }
    for (int y0 = g0; y0 < g1; y0 += ALTO) {
        const int y1 = imin(o->h, y0 + ALTO), nl = (y1 - y0) * LIN; const float base = (float)(o->y0 + y0); size_t na = 0, ne[2] = {0};
        for (size_t j = 0; j < nd; j++) {
            const Seg *s = &o->s[T->de[j]]; float ax = s->x0, ay = s->y0, bx = s->x1, by = s->y1; int d = 1; if (ay > by) { float t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; d = -1; }
            const float la = (ay - base) * LIN - .5f, lb = (by - base) * LIN - .5f; if (lb <= 0 || la > (float)(nl - 1)) continue;
            const double m = ((double)bx - ax) / ((double)by - ay); const float x = (float)((ax - o->x0 + (base + .5 / LIN - ay) * m) * COL), mm = (float)(m / LIN * COL);
            if (la <= 0 && lb >= (float)nl) { T->e[d < 0][ne[d < 0]++] = (Entera){x, mm}; continue; }
            const int a = la <= 0 ? 0 : (int)ceilf(la), b = lb >= (float)nl ? nl : (int)ceilf(lb); if (a < b) T->ar[na++] = (Arista){x, mm, (int16_t)a, (int16_t)b, d};
        }
        for (int z = 0; z < 2; z++) { if (ne[z] > TROZO) ordena(T->e[z], T->ord, ne[z], o->w, T->de + o->n); for (size_t k = 0; k < ne[z]; k += TROZO) for (int l = 0; l < nl; l++) suma(T->dif + (size_t)l * ((size_t)o->w * COL + 64), T->e[z] + k, ne[z] - k < TROZO ? ne[z] - k : TROZO, (float)l, W, z ? -1 : 1); }
        for (size_t k = 0; k < na; k++) for (int l = T->ar[k].a; l < T->ar[k].b; l++) { const float x = T->ar[k].x + T->ar[k].m * (float)l; int16_t *q = &T->dif[(size_t)l * ((size_t)o->w * COL + 64) + (size_t)(int)(x > 0 ? (x < W ? x : W) : 0)]; *q = (int16_t)(*q + T->ar[k].d); }
        for (int y = y0; y < y1; y++) memset(o->cob + (size_t)y * (size_t)o->w, 0, (size_t)o->w * 4);
        for (int l = 0; l < nl; l++) {
            float *c = o->cob + (size_t)(y0 + l / LIN) * (size_t)o->w; int vu = 0; int16_t *q = T->dif + (size_t)l * ((size_t)o->w * COL + 64);
            for (int x = 0; x < o->w; x++, q += COL) {
                uint64_t algo = 0; for (int k = 0; k < COL / 4; k++) { uint64_t r; memcpy(&r, q + 4 * k, 8); algo |= r; }
                if (!algo) { c[x] += vu ? 1.f / LIN : 0; continue; }
                int n = 0; for (int k = 0; k < COL; k++) { vu += q[k]; n += vu != 0; } memset(q, 0, COL * 2); c[x] += (float)n * (1.f / (COL * LIN));
            }
            q[0] = 0;                                     // lo que cae fuera por la derecha
        }
    }
}
int ruta_agujas(Motor *M, const Geo *g, int w, int h, float *cob, int x0, int y0, int cw, int ch) {
    (void)w; (void)h; const Seg *s = g->v; double alto = 0; if (g->n > 30000000) return 0;
    for (size_t i = 0; i < g->n; i += 16) alto += fabsf(s[i].y1 - s[i].y0);
    if (alto * 16 / (double)g->n < 8) return 0;           // aristas cortas: el camino normal es exacto y no sale más caro
    // Las cuentas son de 16 bits y vuelven al pasarse, pero la suma de vueltas también: solo importa que |vueltas| < 32768 en cada columna,
    // y en complemento a dos la suma final es la buena aunque una casilla se desborde por el camino. `vu` es de 32: se comprueba el total.
    Obra o = {s, g->n, x0, y0, cw, ch, cob, NULL}; const int nh = hilos_cuantos(); o.t = pide(&M->M, (size_t)nh * sizeof *o.t);
    for (int i = 0; i < nh; i++) o.t[i] = (Taller){pide0(&M->M, ((size_t)cw * COL + 64) * 2 * NL), {pide(&M->M, g->n * 8 + 64), pide(&M->M, g->n * 8 + 64)}, pide(&M->M, g->n * 8 + 64), pide(&M->M, g->n * sizeof(Arista) + 64), pide(&M->M, (g->n + (size_t)cw + 64) * 4)};
    reparte((ch + GRUPO * ALTO - 1) / (GRUPO * ALTO), banda, &o); cronica("agujas: %zu aristas", g->n);
    return 1;
}
