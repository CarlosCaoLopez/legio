// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `recortes`: muchos recortes circulares seguidos, con la página pintada de un color opaco entre uno y otro. El color de una
// muestra es el último pintado antes del primer recorte que la deja fuera (Orden.recorta_ok); y si el centro de la tesela
// más su media diagonal cabe en un círculo, cabe entera (Disco.tesela_ok): con grupos de 16 y de 256 se evalúan solo los que cruzan el píxel.
#include "../../motor/motor.h"

enum { T = 16, A = 16, MINIMO = 64 };
static const float MEDIA = 0.7072f;
typedef struct { float *x, *y, *r; int n; } Circulos;
typedef struct { Circulos g; int *de; } Lista1;
typedef struct { Circulos c, g1, g2; float (*color)[4]; float SX[64], SY[64]; Capa *cp; Lista1 *l; } Obra;   // color[i]: lo que se ve de una muestra que muere en el recorte i (premultiplicado)

static Circulos hueco(Motor *M, int n) { const size_t b = (size_t)(n + 64) * 4; return (Circulos){pide(&M->M, b), pide(&M->M, b), pide(&M->M, b), n}; }
static void agrupa(const Circulos *c, int a, int k, Circulos *g, int j) {   // un círculo que cabe en los k, con margen por el redondeo
    double x = 0, y = 0, r = 1e30;
    for (int i = a; i < a + k; i++) { x += c->x[i]; y += c->y[i]; }
    x /= k; y /= k;
    for (int i = a; i < a + k; i++) r = dmin(r, c->r[i] - hypot(c->x[i] - x, c->y[i] - y));
    g->x[j] = (float)x; g->y[j] = (float)y; g->r[j] = (float)(r - 2e-3);
}
EN_LINEA uint64_t fuera(const float *restrict u, float e) {
    uint8_t b[64]; uint64_t m = 0;
    for (int j = 0; j < 64; j++) b[j] = u[j] > e;
    for (int k = 0; k < 8; k++) { uint64_t w; memcpy(&w, b + 8 * k, 8); m |= ((w * UINT64_C(0x0102040810204080)) >> 56) << (8 * k); }
    return m;
}
EN_LINEA float lejos(float x, float y) { return sqrtf(x * x + y * y); }
static int candidatos(const Obra *o, float px, float py, Lista1 *l) {
    const float h = T * MEDIA; int k = 0;
    for (int i = 0; i < o->g2.n; i++) {
        if (lejos(px - o->g2.x[i], py - o->g2.y[i]) + h <= o->g2.r[i]) continue;
        for (int j = i * A; j < (i + 1) * A && j < o->g1.n; j++) if (lejos(px - o->g1.x[j], py - o->g1.y[j]) + h > o->g1.r[j]) { l->g.x[k] = o->g1.x[j]; l->g.y[k] = o->g1.y[j]; l->g.r[k] = o->g1.r[j]; l->de[k++] = j; }
        const int p = i * A * A; if (lejos(px - o->c.x[p], py - o->c.y[p]) - h > o->c.r[p]) break;
    }
    return k;
}
static void pixel(const Obra *o, float px, float py, const Lista1 *l, int k, float *sal) {
    uint64_t viva = ~UINT64_C(0); float q[4] = {0}, nx = 9, ny = 9, u[64]; const Circulos *c = &o->c;
    for (int s = 0; s < k && viva; s += 32) {
        const int m = imin(k - s, 32); uint8_t cruza[32]; int alguno = 0;
        for (int i = 0; i < m; i++) cruza[i] = lejos(px - l->g.x[s + i], py - l->g.y[s + i]) + MEDIA > l->g.r[s + i];
        for (int i = 0; i < m; i++) alguno |= cruza[i];
        for (int i = 0; alguno && i < m && viva; i++) if (cruza[i]) {
            const int a = l->de[s + i] * A, b = imin(c->n - a, A); float dx[A], dy[A], d[A];
            for (int j = 0; j < b; j++) { dx[j] = px - c->x[a + j]; dy[j] = py - c->y[a + j]; d[j] = lejos(dx[j], dy[j]); }
            for (int j = 0; j < b && viva; j++) {
                const float e = c->r[a + j] - d[j]; if (e >= MEDIA) continue;
                uint64_t mueren = viva;
                if (e > -MEDIA) {
                    const float iv = 1 / d[j], mx = dx[j] * iv, my = dy[j] * iv;
                    if (fabsf(mx - nx) + fabsf(my - ny) > 0.004f) { nx = mx; ny = my; for (int z = 0; z < 64; z++) u[z] = nx * o->SX[z] + ny * o->SY[z]; }
                    mueren &= fuera(u, e);
                }
                if (!mueren) continue;
                viva &= ~mueren; const float *t = o->color[a + j], w = (float)__builtin_popcountll(mueren); for (int z = 0; z < 4; z++) q[z] += w * t[z];
            }
        }
    }
    const float w = (float)__builtin_popcountll(viva); for (int z = 0; z < 4; z++) sal[z] = (q[z] + w * o->color[c->n][z]) * (1 / 64.f);
}
static void tesela(void *v, int i, int hilo) {
    const Obra *o = v; Capa *c = o->cp; Lista1 *l = &o->l[hilo]; const int nx = (c->w + T - 1) / T, x0 = i % nx * T, y0 = i / nx * T, k = candidatos(o, (float)x0 + T / 2.f, (float)y0 + T / 2.f, l);
    for (int y = y0; y < imin(y0 + T, c->h); y++) for (int x = x0; x < imin(x0 + T, c->w); x++) pixel(o, (float)x + .5f, (float)y + .5f, l, k, c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4);
}
static int llena(const Lista *L, const Dib *d) {
    const Geo *g = geo_de(L, d); if (d->alfa < 1 || d->modo || d->pint >= 0 || d->masc >= 0 || g->factor < 1) return 0;
    if (g->tipo == G_TODO) return 1;
    const Caja *c = cajas_de(g); return g->tipo == G_CAJAS && g->n == 1 && c->x0 <= 0 && c->y0 <= 0 && c->x1 >= (float)L->w && c->y1 >= (float)L->h && c->dens >= 1;
}
static void una(Motor *M, Lista *L, size_t a, size_t b, const int32_t *cad, int n) {
    Obra o = {.c = hueco(M, n), .g1 = hueco(M, (n + A - 1) / A), .g2 = hueco(M, (n + A * A - 1) / (A * A))}; o.color = pide0(&M->M, (size_t)(n + 1) * 16);
    for (int i = 0; i < n; i++) { const Geo *g = &L->c.v[cad[i]].g; o.c.x[i] = (float)g->cx; o.c.y[i] = (float)g->cy; o.c.r[i] = (float)g->r; }
    size_t j = a; float v[4] = {0};                       // lo pintado antes del primer recorte de la cadena no entra aquí
    for (int i = 0; i < n; i++) { memcpy(o.color[i], v, 16); for (; j < b && L->d.v[j].clip == cad[i]; j++) { memcpy(v, L->d.v[j].rgb, 12); v[3] = 1; } }
    memcpy(o.color[n], v, 16);
    for (int k = 0; k < 64; k++) { const int p = k % 8, q = k / 8; o.SX[k] = ((float)p + ((float)q + .5f) / 8) / 8 - .5f; o.SY[k] = ((float)q + ((float)(p * 5 % 8) + .5f) / 8) / 8 - .5f; }
    for (int i = 0; i < o.g1.n; i++) agrupa(&o.c, i * A, imin(n - i * A, A), &o.g1, i);
    for (int i = 0; i < o.g2.n; i++) agrupa(&o.c, i * A * A, imin(n - i * A * A, A * A), &o.g2, i);
    Capa cp = {0, 0, L->w, L->h, pide(&M->M, (size_t)L->w * (size_t)L->h * 16)}; o.cp = &cp;
    o.l = pide(&M->M, (size_t)hilos_cuantos() * sizeof *o.l); for (int i = 0; i < hilos_cuantos(); i++) o.l[i] = (Lista1){hueco(M, o.g1.n), pide(&M->M, (size_t)(o.g1.n + 64) * 4)};
    reparte(((cp.w + T - 1) / T) * ((cp.h + T - 1) / T), tesela, &o);
    EMPUJA(&M->M, L->p) = (Pintura){.tipo = P_CAPA, .capa = cp}; EMPUJA(&M->M, L->g) = (Geo){.tipo = G_TODO, .factor = 1};
    L->d.v[a] = (Dib){.geo = (uint32_t)L->g.n - 1, .clip = L->c.v[cad[0]].padre, .pint = (int32_t)L->p.n - 1, .masc = -1, .alfa = 1};
    EMPUJA(&M->M, L->g) = (Geo){.tipo = G_CAJAS, .n = 1, .factor = 1};
    for (size_t i = a + 1; i < b; i++) L->d.v[i] = (Dib){.geo = (uint32_t)L->g.n - 1, .clip = -1, .pint = -1, .masc = -1, .alfa = 1};
    cronica("recortes: %d seguidos, %zu rellenos", n, b - a);
}
void ruta_recortes(Motor *M, Lista *L) {
    if (L->c.n < MINIMO) return;
    VEC(int32_t) cad = {0};
    for (size_t a = 0; a < L->d.n;) {
        const Dib *d = &L->d.v[a]; if (d->clip < 0 || !llena(L, d) || L->c.v[d->clip].g.tipo != G_CIRCULO) { a++; continue; }
        // La cadena crece mientras cada relleno use el recorte del anterior o uno que cuelgue de él por círculos.
        size_t b = a + 1; cad.n = 0; EMPUJA(&M->M, cad) = d->clip;
        for (; b < L->d.n && llena(L, &L->d.v[b]); b++) {
            const int32_t antes = L->d.v[b - 1].clip, c = L->d.v[b].clip; if (c == antes) continue;
            int32_t nuevos[16]; int k = 0; int32_t q = c; while (q >= 0 && q != antes && k < 16 && L->c.v[q].g.tipo == G_CIRCULO) { nuevos[k++] = q; q = L->c.v[q].padre; }
            if (q != antes || !k) break;
            while (k) EMPUJA(&M->M, cad) = nuevos[--k];
        }
        if (cad.n >= MINIMO) una(M, L, a, b, cad.v, (int)cad.n);
        a = b;
    }
}
