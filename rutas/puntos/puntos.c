// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `puntos`: rachas de trazos de longitud cero con remate redondo, del mismo grosor y color opaco. Cada punto enciende
// muestras en una máscara de 64 por píxel. Un solo color: el orden entre hilos da igual (Orden.mismo_color).
#include "../../motor/motor.h"

enum { LADO = 8, RMAX = 8 };
typedef struct { int q, m; uint64_t *t; } Tabla;          // q posiciones por píxel en cada eje; m píxeles de lado por sello
typedef struct { const float *p; uint32_t n; } Trozo1;
typedef struct { int x0, y0, x1, y1; char sitio[LINEA_CACHE - 16]; } Marca;
typedef struct { _Atomic uint64_t *b; int w, h; Mat m; Tabla t; const Trozo1 *tr; Marca *k; const Geo *g; float *cob; int x0, y0, cw; } Obra;

static void muestra(int j, double *x, double *y) { const int a = j % 8, b = j / 8; *x = (a + (b + .5) / 8) / 8; *y = (b + ((a * 5 % 8) + .5) / 8) / 8; }
static void sella(void *v, int i, int hilo) {
    Obra *o = v; const Trozo1 *t = &o->tr[i]; const int q = o->t.q, m = o->t.m, w = o->w, h = o->h; const uint64_t *tb = o->t.t; Marca *k = &o->k[hilo];
    const double a = o->m.a * q, b = o->m.b * q, c = o->m.c * q, d = o->m.d * q, e = (o->m.e - m / 2 + 0.) * q + 0., f = (o->m.f - m / 2) * q;
    int mx0 = k->x0, my0 = k->y0, mx1 = k->x1, my1 = k->y1;
    for (uint32_t j = 0; j < t->n; j++) {
        const double x = t->p[2 * j], y = t->p[2 * j + 1], u = a * x + c * y + e, z = b * x + d * y + f;
        if (!(u > -1e8 && u < 1e8 && z > -1e8 && z < 1e8)) continue;
        const int iu = (int)floor(u), iz = (int)floor(z), px = iu >= 0 ? iu / q : -((-iu + q - 1) / q), py = iz >= 0 ? iz / q : -((-iz + q - 1) / q);   // esquina del sello
        if (px <= -m || py <= -m || px >= w || py >= h) continue;
        const uint64_t *s = tb + ((size_t)(iz - py * q) * (size_t)q + (size_t)(iu - px * q)) * (size_t)(m * m);
        for (int r = imax(0, -py); r < m && py + r < h; r++) for (int l = imax(0, -px); l < m && px + l < w; l++) {
            const uint64_t bits = s[r * m + l]; if (!bits) continue;
            _Atomic uint64_t *p = &o->b[(size_t)(py + r) * (size_t)w + (size_t)(px + l)];
            if (bits & ~atomic_load_explicit(p, memory_order_relaxed)) atomic_fetch_or_explicit(p, bits, memory_order_relaxed);
        }
        mx0 = imin(mx0, px); my0 = imin(my0, py); mx1 = imax(mx1, px + m); my1 = imax(my1, py + m);
    }
    k->x0 = mx0; k->y0 = my0; k->x1 = mx1; k->y1 = my1;
}
static void recoge(void *v, int i, int hilo) {
    Obra *o = v; (void)hilo; float *d = o->cob + (size_t)i * (size_t)o->cw; const uint64_t *s = (const uint64_t *)(const void *)o->b + (size_t)(o->y0 + i) * (size_t)o->w + (size_t)o->x0;
    for (int x = 0; x < o->cw; x++) d[x] = (float)__builtin_popcountll(s[x]) * (1.f / 64);
}
// Puntos demasiado grandes para un sello: la unión de sus discos, como polígonos.
static void discos(Motor *M, Lista *L, Geo *g) {
    const Racha *r = g->v; size_t n = 0; for (size_t i = 0; i < g->n; i++) n += r[i].n;
    if (n > 200000) falla(&M->M, "demasiados puntos grandes");
    const int k = entero(ceil(M_PI / acos(1 - 0.03 / g->r)), 16, 400); Seg *s = pide(&M->M, n * (size_t)k * sizeof *s + 64); size_t ns = 0; float y0 = 1e30f, y1 = -1e30f, x0 = 1e30f, x1 = -1e30f;
    for (size_t i = 0; i < g->n; i++) for (size_t j = 0; j < r[i].n; j++) {
        double x, y; aplica(g->pm, r[i].p[2 * j], r[i].p[2 * j + 1], &x, &y); if (x < -g->r || y < -g->r || x > L->w + g->r || y > L->h + g->r) continue;
        for (int t = 0; t < k; t++) { const double a = 2 * M_PI * t / k, b = 2 * M_PI * ((t + 1) % k) / k; s[ns++] = (Seg){(float)(x + g->r * cos(a)), (float)(y + g->r * sin(a)), (float)(x + g->r * cos(b)), (float)(y + g->r * sin(b))}; }
        x0 = fmin2(x0, (float)(x - g->r)); x1 = fmax2(x1, (float)(x + g->r)); y0 = fmin2(y0, (float)(y - g->r)); y1 = fmax2(y1, (float)(y + g->r));
    }
    *g = (Geo){.tipo = G_NOCERO, .factor = 1, .n = ns, .v = s, .x0 = x0, .y0 = y0, .x1 = x1, .y1 = y1}; prepara_filas(M, g);
}
void ruta_puntos(Motor *M, Lista *L, Geo *g) {
    if (g->r > RMAX) { cronica("puntos: grandes, %zu rachas como discos", g->n); discos(M, L, g); return; }
    cronica("puntos: %zu rachas", g->n);
    Obra o = {.w = L->w, .h = L->h, .m = *g->pm, .g = g}; const double r = g->r; const int q = r <= 1 ? 32 : 16, m = 2 * (int)ceil(r + 1e-9) + 1 + 1;   // sello par: cabe el disco esté donde esté
    // Se pinta la misma tabla para todas las rachas del mismo radio.
    static int tq, tm; static double tr = -1; static uint64_t *tt;
    if (tr != r) {
        free(tt); tr = -1; tt = calloc((size_t)(q * q * m * m), 8); if (!tt) falla(&M->M, "sin memoria");
        for (int b = 0; b < q; b++) for (int a = 0; a < q; a++) { const double cx = m / 2 + (a + .5) / q, cy = m / 2 + (b + .5) / q; uint64_t *s = tt + ((size_t)b * (size_t)q + (size_t)a) * (size_t)(m * m);
            for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) for (int j = 0; j < 64; j++) { double u, v; muestra(j, &u, &v); u += x - cx; v += y - cy; if (u * u + v * v <= r * r) s[y * m + x] |= UINT64_C(1) << j; } }
        tr = r; tq = q; tm = m;
    }
    o.t = (Tabla){tq, tm, tt};
    const Racha *ra = g->v; size_t k = 0; for (size_t i = 0; i < g->n; i++) k += (ra[i].n + 65535) / 65536;
    Trozo1 *t = pide(&M->M, k * sizeof *t + 16); k = 0;
    for (size_t i = 0; i < g->n; i++) for (size_t j = 0; j < ra[i].n; j += 65536) t[k++] = (Trozo1){ra[i].p + 2 * j, (uint32_t)(ra[i].n - j < 65536 ? ra[i].n - j : 65536)};
    static struct { void *p; size_t n; } bm; const size_t nb = (size_t)L->w * (size_t)L->h * 8;   // limpio entre usos
    if (bm.n < nb) { free(bm.p); bm.p = calloc(nb, 1); bm.n = bm.p ? nb : 0; if (!bm.p) falla(&M->M, "sin memoria"); }
    o.b = bm.p; o.tr = t; o.k = pide(&M->M, (size_t)hilos_cuantos() * sizeof(Marca)); for (int i = 0; i < hilos_cuantos(); i++) o.k[i] = (Marca){.x0 = INT32_MAX, .y0 = INT32_MAX};
    reparte((int)k, sella, &o);
    int x0 = INT32_MAX, y0 = INT32_MAX, x1 = 0, y1 = 0; for (int i = 0; i < hilos_cuantos(); i++) { x0 = imin(x0, o.k[i].x0); y0 = imin(y0, o.k[i].y0); x1 = imax(x1, o.k[i].x1); y1 = imax(y1, o.k[i].y1); }
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, L->w); y1 = imin(y1, L->h);
    if (x0 >= x1 || y0 >= y1) { *g = (Geo){.tipo = G_CAJAS, .n = 1, .factor = 1}; return; }
    o.x0 = x0; o.y0 = y0; o.cw = x1 - x0; o.cob = pide(&M->M, (size_t)o.cw * (size_t)(y1 - y0) * 4); reparte(y1 - y0, recoge, &o);
    for (int y = y0; y < y1; y++) memset((char *)bm.p + ((size_t)y * (size_t)L->w + (size_t)x0) * 8, 0, (size_t)(x1 - x0) * 8);
    *g = (Geo){.tipo = G_COB, .factor = 1, .n = 1, .cob = o.cob, .cw = o.cw, .x0 = (float)x0, .y0 = (float)y0, .x1 = (float)x1, .y1 = (float)y1};
}
