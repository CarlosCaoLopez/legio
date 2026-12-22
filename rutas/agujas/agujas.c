// Ruta `agujas`: un relleno con cientos de miles de aristas largas y piezas mucho más finas que un píxel. En vez de ordenar los
// cruces de cada línea se cuentan: 1024 columnas por píxel y cuatro líneas por fila, sumando vueltas. No es un estimador.
#include "../../motor/motor.h"

enum { COL = 1024, LIN = 4, ALTO = 8 };
typedef struct { float x, m; int16_t a, b; int32_t d; } Arista;   // líneas [a, b) de la banda; x en columnas en la línea 0
typedef struct { const Seg *s; size_t n; int x0, y0, w, h; float *cob; int16_t **dif; Arista **ar; } Obra;
static void banda(void *v, int i, int hilo) {
    Obra *o = v; Arista *A = o->ar[hilo]; int16_t *df = o->dif[hilo]; const int y0 = i * ALTO, y1 = imin(o->h, y0 + ALTO), nl = (y1 - y0) * LIN; size_t na = 0; const float W = (float)o->w * COL;
    for (size_t k = 0; k < o->n; k++) {
        float ax = o->s[k].x0, ay = o->s[k].y0, bx = o->s[k].x1, by = o->s[k].y1; int d = 1; if (ay > by) { float t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; d = -1; }
        const float la = (ay - (float)(o->y0 + y0)) * LIN - .5f, lb = (by - (float)(o->y0 + y0)) * LIN - .5f; if (lb <= 0 || la > (float)(nl - 1) || ay == by) continue;
        const int a = la <= 0 ? 0 : (int)ceilf(la), b = lb >= (float)nl ? nl : (int)ceilf(lb); if (a >= b) continue;
        const double m = ((double)bx - ax) / ((double)by - ay);
        A[na++] = (Arista){(float)((ax - o->x0 + (o->y0 + y0 + .5 / LIN - ay) * m) * COL), (float)(m / LIN * COL), (int16_t)a, (int16_t)b, d};
    }
    for (int y = y0; y < y1; y++) memset(o->cob + (size_t)y * (size_t)o->w, 0, (size_t)o->w * 4);
    for (int l = 0; l < nl; l++) {
        for (size_t k = 0; k < na; k++) { if (l < A[k].a || l >= A[k].b) continue; float x = A[k].x + A[k].m * (float)l; if (x >= W) continue; x = x > 0 ? x : 0; df[(int)x] = (int16_t)(df[(int)x] + A[k].d); }
        float *c = o->cob + (size_t)(y0 + l / LIN) * (size_t)o->w; int vu = 0;
        for (int x = 0; x < o->w; x++) { int n = 0; int16_t *q = df + (size_t)x * COL; for (int k = 0; k < COL; k++) { vu += q[k]; n += vu != 0; } memset(q, 0, COL * 2); c[x] += (float)n * (1.f / (COL * LIN)); }
    }
}
int ruta_agujas(Motor *M, const Geo *g, int w, int h, float *cob, int x0, int y0, int cw, int ch) {
    (void)w; (void)h; const Seg *s = g->v; double alto = 0; if (g->n > 30000000) return 0;
    for (size_t i = 0; i < g->n; i += 16) alto += fabsf(s[i].y1 - s[i].y0);
    if (alto * 16 / (double)g->n < 8) return 0;           // aristas cortas: el camino normal es exacto y no sale más caro
    // Con más de 32767 cruces en la misma casilla se desbordaría la cuenta: no puede pasar si hay menos aristas que eso por línea y casilla.
    Obra o = {s, g->n, x0, y0, cw, ch, cob, NULL, NULL}; const int nh = hilos_cuantos(); o.dif = pide(&M->M, (size_t)nh * 8); o.ar = pide(&M->M, (size_t)nh * 8);
    for (int i = 0; i < nh; i++) { o.dif[i] = pide0(&M->M, (size_t)cw * COL * 2 + 64); if ((size_t)cw * COL * 2 + 64 <= 1u << 20) memset(o.dif[i], 0, (size_t)cw * COL * 2); o.ar[i] = pide(&M->M, g->n * sizeof(Arista) + 64); }
    reparte((ch + ALTO - 1) / ALTO, banda, &o); cronica("agujas: %zu aristas", g->n);
    return 1;
}
