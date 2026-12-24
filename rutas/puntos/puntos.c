// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `puntos`: rachas de trazos de longitud cero con remate redondo, del mismo grosor y color opaco. Cada punto enciende
// muestras en una máscara de 64 por píxel. Un solo color: el orden entre hilos da igual (Orden.mismo_color).
#include "../../motor/motor.h"

enum { RMAX = 8, MMAX = 2 * RMAX + 4, RADIOS = 32 };
typedef struct { int q, m; double r; const uint64_t *t; } Tabla;   // q posiciones por píxel en cada eje; m píxeles de lado por sello; t: NULL si cada sello se calcula al usarlo
typedef struct { const float *p; uint32_t n; } Trozo1;
typedef struct { int x0, y0, x1, y1; char sitio[LINEA_CACHE - 16]; } Marca;
typedef struct { _Atomic uint64_t *b; int w, h; Mat m; Tabla t; const Trozo1 *tr; Marca *k; const Geo *g; float *cob; int x0, y0, cw; } Obra;

static void muestra(int j, double *x, double *y) { const int a = j % 8, b = j / 8; *x = (a + (b + .5) / 8) / 8; *y = (b + ((a * 5 % 8) + .5) / 8) / 8; }
// El sello de un disco de radio r en la posición (a, b) de las q × q. Solo se miran una a una las muestras de los píxeles del borde.
static void sello(double r, int q, int m, int a, int b, uint64_t *s) {
    const double cx = m / 2 + (a + .5) / q, cy = m / 2 + (b + .5) / q, r2 = r * r;
    for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) {
        const double dx = x - cx, dy = y - cy, nx = dmax(dmax(dx, -dx - 1), 0), ny = dmax(dmax(dy, -dy - 1), 0), lx = dmax(-dx, dx + 1), ly = dmax(-dy, dy + 1); uint64_t w = 0;
        if (lx * lx + ly * ly < r2 - 1e-9) w = ~UINT64_C(0);
        else if (nx * nx + ny * ny <= r2 + 1e-9) for (int j = 0; j < 64; j++) { double u, v; muestra(j, &u, &v); u += dx; v += dy; w |= (uint64_t)(u * u + v * v <= r2) << j; }
        s[y * m + x] = w;
    }
}
static void sella(void *v, int i, int hilo) {
    Obra *o = v; const Trozo1 *t = &o->tr[i]; const int q = o->t.q, m = o->t.m, w = o->w, h = o->h; const uint64_t *tb = o->t.t; Marca *k = &o->k[hilo];
    const double a = o->m.a * q, b = o->m.b * q, c = o->m.c * q, d = o->m.d * q, e = (o->m.e - m / 2 + 0.) * q + 0., f = (o->m.f - m / 2) * q;
    uint64_t suelto[MMAX * MMAX];
    int mx0 = k->x0, my0 = k->y0, mx1 = k->x1, my1 = k->y1;
    for (uint32_t j = 0; j < t->n; j++) {
        const double x = t->p[2 * j], y = t->p[2 * j + 1], u = a * x + c * y + e, z = b * x + d * y + f;
        if (!(u > -1e8 && u < 1e8 && z > -1e8 && z < 1e8)) continue;
        const int iu = (int)floor(u), iz = (int)floor(z), px = iu >= 0 ? iu / q : -((-iu + q - 1) / q), py = iz >= 0 ? iz / q : -((-iz + q - 1) / q);   // esquina del sello
        if (px <= -m || py <= -m || px >= w || py >= h) continue;
        const uint64_t *s = suelto;
        if (tb) s = tb + ((size_t)(iz - py * q) * (size_t)q + (size_t)(iu - px * q)) * (size_t)(m * m); else sello(o->t.r, q, m, iu - px * q, iz - py * q, suelto);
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
    const Racha *ra = g->v; size_t k = 0, np = 0; for (size_t i = 0; i < g->n; i++) { k += (ra[i].n + 65535) / 65536; np += ra[i].n; }
    // Las tablas de los últimos radios. Una tabla son q × q sellos: hasta que un radio no lleva esos puntos, sale mejor calcular el sello de cada uno,
    // y así cambiar de radio en cada punto no cuesta una tabla cada vez. El dibujo es el mismo de las dos formas.
    static struct { double r; size_t vistos; uint64_t *t; } radios[RADIOS]; uint64_t h; memcpy(&h, &r, 8); h *= UINT64_C(0x9e3779b97f4a7c15);
    __typeof__(&radios[0]) R = &radios[h >> 59]; _Static_assert(RADIOS == 32, "los 5 bits de arriba");
    if (R->r != r) { free(R->t); R->t = NULL; R->r = r; R->vistos = 0; }
    R->vistos += np;
    if (!R->t && R->vistos >= (size_t)(q * q)) {
        R->t = malloc((size_t)(q * q * m * m) * 8); if (!R->t) falla(&M->M, "sin memoria");
        for (int b = 0; b < q; b++) for (int a = 0; a < q; a++) sello(r, q, m, a, b, R->t + ((size_t)b * (size_t)q + (size_t)a) * (size_t)(m * m));
    }
    o.t = (Tabla){q, m, r, R->t};
    Trozo1 uno, *t = k == 1 ? &uno : pide(&M->M, k * sizeof *t + 16); k = 0;
    for (size_t i = 0; i < g->n; i++) for (size_t j = 0; j < ra[i].n; j += 65536) t[k++] = (Trozo1){ra[i].p + 2 * j, (uint32_t)(ra[i].n - j < 65536 ? ra[i].n - j : 65536)};
    static struct { void *p; size_t n; } bm; const size_t nb = (size_t)L->w * (size_t)L->h * 8;   // limpio entre usos
    if (bm.n < nb) { free(bm.p); bm.p = calloc(nb, 1); bm.n = bm.p ? nb : 0; if (!bm.p) falla(&M->M, "sin memoria"); }
    o.b = bm.p; o.tr = t;
    static Marca *marcas; if (!marcas && !(marcas = malloc((size_t)hilos_cuantos() * sizeof *marcas))) falla(&M->M, "sin memoria");   // una vez: con un millón de rachas, por racha eran gigas
    o.k = marcas; for (int i = 0; i < hilos_cuantos(); i++) o.k[i] = (Marca){.x0 = INT32_MAX, .y0 = INT32_MAX};
    reparte((int)k, sella, &o);
    int x0 = INT32_MAX, y0 = INT32_MAX, x1 = 0, y1 = 0; for (int i = 0; i < hilos_cuantos(); i++) { x0 = imin(x0, o.k[i].x0); y0 = imin(y0, o.k[i].y0); x1 = imax(x1, o.k[i].x1); y1 = imax(y1, o.k[i].y1); }
    x0 = imax(x0, 0); y0 = imax(y0, 0); x1 = imin(x1, L->w); y1 = imin(y1, L->h);
    if (x0 >= x1 || y0 >= y1) { *g = (Geo){.tipo = G_CAJAS, .n = 1, .factor = 1}; return; }
    // Unos pocos puntos lejanos piden la cobertura de toda su caja: muchas rachas así no caben, y la reserva las dibuja punto a punto.
    const size_t nc = (size_t)(x1 - x0) * (size_t)(y1 - y0); L->cobs += nc * 4;
    void *const sucia = bm.p; const size_t ns = bm.n; bm.p = NULL; bm.n = 0;   // si algo falla a partir de aquí, la siguiente página estrena otra
    if (L->cobs > (size_t)4 << 30 && L->cobs / 16 > (size_t)L->w * (size_t)L->h) { free(sucia); falla(&M->M, "puntos muy repartidos"); }
    o.x0 = x0; o.y0 = y0; o.cw = x1 - x0; o.cob = pide(&M->M, nc * 4);
    if (nc < 4096) for (int i = 0; i < y1 - y0; i++) recoge(&o, i, 0); else reparte(y1 - y0, recoge, &o);   // despertar a los hilos cuesta más que unas filas cortas
    for (int y = y0; y < y1; y++) memset((char *)sucia + ((size_t)y * (size_t)L->w + (size_t)x0) * 8, 0, (size_t)(x1 - x0) * 8);
    bm.p = sucia; bm.n = ns;
    *g = (Geo){.tipo = G_COB, .factor = 1, .n = 1, .cob = o.cob, .cw = o.cw, .x0 = (float)x0, .y0 = (float)y0, .x1 = (float)x1, .y1 = (float)y1};
}
