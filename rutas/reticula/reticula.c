// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `reticula`: mallas de triángulos en retícula (tipo 5) con coordenadas y colores de bytes enteros. Cada hilo pinta sus filas;
// en cada muestra se queda el triángulo de número más alto, que es el que el PDF pinta el último (Orden.pinta_eq).
#include "../../motor/motor.h"
#include "../../motor/inflar.h"

#define FALLA(t) falla(&M->M, t)
#define DA(k) pdf_dict_gets(ctx, o, k)
enum { SS = 3 };
typedef struct { const uint8_t *d; int bv, bc, bk, col; int64_t filas; double dec[10]; Mat m; _Atomic uint64_t *b; int w, h, x0, y0, tandas; } Obra;   // muestra: número << 24 | RGB
typedef struct { float x, y, c[3]; } Ver;
static uint32_t lee(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static void fila(const Obra *o, int64_t f, Ver *v) {
    const uint8_t *p = o->d + (size_t)f * (size_t)o->col * (size_t)o->bv; const double mx = o->bc == 4 ? 4294967295. : o->bc == 2 ? 65535. : 255., mk = o->bk == 2 ? 65535. : 255.;
    for (int i = 0; i < o->col; i++, p += o->bv) {
        const double x = o->dec[0] + lee(p, o->bc) * (o->dec[1] - o->dec[0]) / mx, y = o->dec[2] + lee(p + o->bc, o->bc) * (o->dec[3] - o->dec[2]) / mx; double u, z; aplica(&o->m, x, y, &u, &z);
        v[i].x = (float)((u - o->x0) * SS - .5); v[i].y = (float)((z - o->y0) * SS - .5); for (int k = 0; k < 3; k++) v[i].c[k] = 255 * acota01((float)(o->dec[4 + 2 * k] + lee(p + 2 * o->bc + k * o->bk, o->bk) * (o->dec[5 + 2 * k] - o->dec[4 + 2 * k]) / mk));
    }
}
static void triangulo(const Obra *o, const Ver *a, const Ver *b, const Ver *c, uint64_t id) {
    const float x0 = fmin2(a->x, fmin2(b->x, c->x)), x1 = fmax2(a->x, fmax2(b->x, c->x)), y0 = fmin2(a->y, fmin2(b->y, c->y)), y1 = fmax2(a->y, fmax2(b->y, c->y));
    if (!(x1 >= 0) || !(y1 >= 0) || !(x0 <= (float)(o->w - 1)) || !(y0 <= (float)(o->h - 1))) return;
    const int ix0 = x0 > 0 ? (int)ceilf(x0) : 0, iy0 = y0 > 0 ? (int)ceilf(y0) : 0, ix1 = x1 < (float)(o->w - 1) ? (int)x1 : o->w - 1, iy1 = y1 < (float)(o->h - 1) ? (int)y1 : o->h - 1; if (ix0 > ix1 || iy0 > iy1) return;
    const float d = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y); if (d == 0) return; const float iv = 1 / d;
    const float dux = (c->y - a->y) * iv, dvx = -(b->y - a->y) * iv, e = -1e-5f;
    for (int y = iy0; y <= iy1; y++) {
        const float py = (float)y - a->y; int xa = ix0, xb = ix1;
        if (ix1 - ix0 > 3) {                              // el tramo que puede tocar, con un píxel de más a cada lado; decide la prueba de abajo
            const float u0 = -(c->x - a->x) * py * iv, v0 = (b->x - a->x) * py * iv, q[3] = {u0, v0, 1 - u0 - v0}, dq[3] = {dux, dvx, -dux - dvx}; float lo = (float)ix0 - a->x, hi = (float)ix1 - a->x;
            for (int k = 0; k < 3; k++) { if (dq[k] > 0) lo = fmax2(lo, (-2e-5f - q[k]) / dq[k]); else if (dq[k] < 0) hi = fmin2(hi, (-2e-5f - q[k]) / dq[k]); }
            xa = imax(ix0, entero(lo + a->x - 1, ix0, ix1 + 1)); xb = imin(ix1, entero(hi + a->x + 2, ix0 - 1, ix1));
        }
        for (int x = xa; x <= xb; x++) {
            _Atomic uint64_t *p = &o->b[(size_t)y * (size_t)o->w + (size_t)x]; uint64_t ya = atomic_load_explicit(p, memory_order_relaxed); if (ya >> 24 >= id) continue;   // ya hay uno posterior
            const float px = (float)x - a->x, u = (px * (c->y - a->y) - (c->x - a->x) * py) * iv, v = ((b->x - a->x) * py - px * (b->y - a->y)) * iv; if (!(u >= e && v >= e && u + v <= 1 - e)) continue;
            uint64_t val = id << 24; for (int k = 0; k < 3; k++) { const float t = a->c[k] + u * (b->c[k] - a->c[k]) + v * (c->c[k] - a->c[k]); val |= (uint64_t)entero(t + .5f, 0, 255) << (16 - 8 * k); }
            while (ya < val && !atomic_compare_exchange_weak_explicit(p, &ya, val, memory_order_relaxed, memory_order_relaxed)) {}
        }
    }
}
enum { PASO = 8 };
static void tanda(void *v, int i, int hilo) {
    const Obra *o = v; (void)hilo; i = o->tandas - 1 - i; /* las últimas primero: tapan a las demás */ Ver *a = malloc((size_t)o->col * 2 * sizeof *a), *b = a + o->col; if (!a) return; Ver *p = a, *q = b; fila(o, (int64_t)i * PASO, p);
    for (int64_t f = (int64_t)i * PASO; f < o->filas - 1 && f < (int64_t)(i + 1) * PASO; f++) { fila(o, f + 1, q); for (int k = 0; k < o->col - 1; k++) { const uint64_t id = ((uint64_t)f * (uint64_t)(o->col - 1) + (uint64_t)k) * 2 + 1; triangulo(o, &p[k], &p[k + 1], &q[k], id); triangulo(o, &p[k + 1], &q[k], &q[k + 1], id + 1); } Ver *t = p; p = q; q = t; }
    free(a);
}
typedef struct { const uint64_t *b; Capa *c; } Sal;
static void junta(void *v, int i, int hilo) {
    const Sal *s = v; Capa *c = s->c; (void)hilo; float *d = c->p + (size_t)i * (size_t)c->w * 4; const size_t W = (size_t)c->w * SS;
    for (int x = 0; x < c->w; x++, d += 4) { int n = 0, r = 0, g = 0, b = 0; for (int k = 0; k < SS * SS; k++) { const uint64_t q = s->b[((size_t)i * SS + (size_t)(k / SS)) * W + (size_t)x * SS + (size_t)(k % SS)]; if (!q) continue; n++; r += (int)(q >> 16 & 255); g += (int)(q >> 8 & 255); b += (int)(q & 255); }
        const float e = 1.f / (255 * SS * SS); d[0] = (float)r * e; d[1] = (float)g * e; d[2] = (float)b * e; d[3] = (float)n * (1.f / (SS * SS)); }
}
void capa_malla(Motor *M, const Pintura *p, Capa *c, int tipo) {
    fz_context *ctx = M->ctx; pdf_obj *o = p->obj, *q; (void)tipo; Obra O = {.m = p->m, .w = c->w * SS, .h = c->h * SS, .x0 = c->x0, .y0 = c->y0};
    const int bc = pdf_to_int(ctx, DA("BitsPerCoordinate")), bk = pdf_to_int(ctx, DA("BitsPerComponent")), col = pdf_to_int(ctx, DA("VerticesPerRow"));
    if ((bc != 8 && bc != 16 && bc != 32) || (bk != 8 && bk != 16) || col < 2 || col > 1 << 20 || !pdf_is_stream(ctx, o)) FALLA("malla que dibuja la reserva");
    q = DA("Decode"); if (pdf_array_len(ctx, q) != 10) FALLA("malla: Decode"); for (int i = 0; i < 10; i++) O.dec[i] = num_de(M, pdf_array_get(ctx, q, i));
    O.bc = bc / 8; O.bk = bk / 8; O.col = col; O.bv = 2 * O.bc + 3 * O.bk;
    size_t n; O.d = bytes_flujo(M, o, &n); O.filas = (int64_t)(n / ((size_t)col * (size_t)O.bv)); if (O.filas < 2 || (double)O.filas * col > 6e8) FALLA("malla sin filas");
    const size_t nb = (size_t)O.w * (size_t)O.h * 8; uint64_t *b = pide0(&M->M, nb); if (nb <= 1u << 20) memset(b, 0, nb); O.b = (_Atomic uint64_t *)b;
    cronica("reticula: %d x %d vértices", (int)O.filas, col);
    O.tandas = (int)((O.filas - 1 + PASO - 1) / PASO); reparte(O.tandas, tanda, &O); Sal s = {b, c}; reparte(c->h, junta, &s);
}
