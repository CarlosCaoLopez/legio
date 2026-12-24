// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// De la lista de dibujos al lienzo, por bandas de filas. Dentro de una banda manda el orden de la lista; entre bandas no
// hay nada en común. Lo que queda debajo de algo opaco que llena la banda no se pinta (Oclusion.rapido_correcto).
#include "motor.h"

enum { ALTO = 32, SUB = 16, BQ = 16 };
#define LISO 0u
#define MIXTO UINT32_MAX
typedef struct { int x0, y0, x1, y1; } Zona;
typedef struct { float x; int d; } Cruce;
// Lo de cada hilo. acu: diferencias por fila; cob: cobertura de la pieza; niv: recortes abiertos, de fuera adentro.
typedef struct { int32_t id; int x0, x1, muertos; size_t par; int suma; } Nivel;
typedef struct { uint32_t i; float m, v[4]; } Borde;
typedef struct {
    float *acu, *cob, *bl; int w, alto, listo; Cruce *cr; size_t ccr;
    Nivel *niv; size_t nn, cn; Borde *par; size_t np, cp; float *sop; int32_t *mue;   // sop: 1 si los recortes abiertos dejan ver el píxel, 0 si no; mue: el nivel que lo apagó
    uint32_t *est; const Lista *L; float papel;           // de cada bloque de BQ píxeles de la banda: LISO, k + 1 (el color del dibujo k, sin mezclar) o MIXTO (está en bl). NULL si se pinta en una capa
    uint32_t *ix; size_t cix;                             // el índice de la banda, seguido
    float *sum, *tot, *res;                               // piezas seguidas del mismo color: suma, cobertura total y lo que dejan pasar
} Taller;

static Zona corta(Zona a, Zona b) { return (Zona){imax(a.x0, b.x0), imax(a.y0, b.y0), imin(a.x1, b.x1), imin(a.y1, b.y1)}; }
static int vacia(Zona z) { return z.x0 >= z.x1 || z.y0 >= z.y1; }
static Zona zona_de(const Geo *g, int w, int h) {
    if (g->tipo == G_TODO) return (Zona){0, 0, w, h};
    return (Zona){entero(floor(g->x0), 0, w), entero(floor(g->y0), 0, h), entero(ceil(g->x1), 0, w), entero(ceil(g->y1), 0, h)};
}
void prepara_filas(Motor *M, Geo *g) {                    // de qué fila a qué fila va cada grupo de 64 piezas
    if (g->n <= 256) return;
    const size_t k = (g->n + 63) / 64; float *f = pide(&M->M, k * 8);
    for (size_t i = 0; i < k; i++) {
        float a = 1e30f, b = -1e30f;
        for (size_t j = i * 64; j < g->n && j < i * 64 + 64; j++) {
            float y0, y1;
            if (g->tipo == G_CAJAS) { const Caja *c = cajas_de(g) + j; y0 = c->y0; y1 = c->y1; }
            else { const Seg *s = (const Seg *)g->v + j; y0 = fmin2(s->y0, s->y1); y1 = fmax2(s->y0, s->y1); }
            a = fmin2(a, y0); b = fmax2(b, y1);
        }
        f[2 * i] = a; f[2 * i + 1] = b;
    }
    g->filas = f;
}
#define POR_GRUPOS(g, i, fa, fb) for (size_t k_ = 0; k_ < ((g)->n + 63) / 64; k_++) \
    if ((g)->n > 256 && (g)->filas && ((g)->filas[2 * k_] >= (fb) || (g)->filas[2 * k_ + 1] <= (fa))) {} \
    else for (size_t i = k_ * 64, e_ = i + 64 < (g)->n ? i + 64 : (g)->n; i < e_; i++)

// Suma a `d` (diferencias) el tramo [a, b) de una fila, con sus extremos a medias. x relativas a la zona, 0..w.
EN_LINEA void tramo(float *d, int w, float a, float b, float v) {
    a = a > 0 ? a : 0; b = b < (float)w ? b : (float)w;
    if (!(b > a)) return;
    const int i = (int)a, j = (int)b; const float fa = a - (float)i, fb = b - (float)j;
    d[i] += v * (1 - fa); d[i + 1] += v * fa; d[j] -= v * (1 - fb); d[j + 1] -= v * fb;
}
// Área con signo a la derecha de un segmento, exacta, en las diferencias de cada fila.
static void area(float *acu, int paso, Zona z, const Seg *s) {
    float x0 = s->x0 - (float)z.x0, y0 = s->y0 - (float)z.y0, x1 = s->x1 - (float)z.x0, y1 = s->y1 - (float)z.y0, sg = 1;
    if (y0 == y1) return;
    if (y0 > y1) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; sg = -1; }
    const float h = (float)(z.y1 - z.y0), w = (float)(z.x1 - z.x0);
    if (y1 <= 0 || y0 >= h) return;
    const float m = (x1 - x0) / (y1 - y0);
    if (y0 < 0) { x0 -= y0 * m; y0 = 0; }
    if (y1 > h) { x1 = x0 + (h - y0) * m; y1 = h; }
    float x = x0;
    for (int y = (int)y0; y < z.y1 - z.y0 && (float)y < y1; y++) {
        const float ya = fmax2(y0, (float)y), yb = fmin2(y1, (float)(y + 1)), dy = yb - ya; float *d = acu + (size_t)y * (size_t)paso;
        const float xn = (float)(y + 1) >= y1 ? x1 : x0 + (yb - y0) * m; float a = fmin2(x, xn), b = fmax2(x, xn); x = xn;
        if (a >= w) continue;
        if (b <= 0) { d[0] += sg * dy; continue; }
        const float inv = b > a ? dy / (b - a) : 0; float resto = dy;
        if (a < 0) { const float t = -a * inv; d[0] += sg * t; resto -= t; a = 0; }
        if (b > w) { resto -= (b - w) * inv; b = w; }
        const int i = (int)a, j = imin((int)b, (int)w - 1);
        if (i >= j) { const float q = resto * (1 - ((a + b) * 0.5f - (float)i)); d[i] += sg * q; d[i + 1] += sg * (resto - q); continue; }
        float ac = 0, xa = a;                             // la parte de cada columna y lo que deja a la siguiente
        for (int c = i; c <= j; c++) {
            const float xb = c == j ? b : (float)(c + 1), t = (xb - xa) * inv, q = t * (1 - ((xa + xb) * 0.5f - (float)c));
            d[c] += sg * (q + ac); ac = t - q; xa = xb;
        }
        d[j + 1] += sg * ac;
    }
}
static int por_x(const void *a, const void *b) { const float x = ((const Cruce *)a)->x, y = ((const Cruce *)b)->x; return (x > y) - (x < y); }
static void ordena(Cruce *c, size_t n) {
    if (n > 48) { qsort(c, n, sizeof *c, por_x); return; }
    for (size_t i = 1; i < n; i++) { const Cruce t = c[i]; size_t j = i; for (; j && c[j - 1].x > t.x; j--) c[j] = c[j - 1]; c[j] = t; }
}
EN_LINEA float redondo(float v) { v = fabsf(v); return v < 2e-5f ? 0 : v > 1 - 2e-5f ? 1 : v; }   // sin los restos de sumar y restar
// Cobertura de la pieza en la zona, en cob (paso columnas por fila).
static void cubre(Taller *T, const Geo *g, Zona z, float *cob, int paso) {
    const int w = z.x1 - z.x0, h = z.y1 - z.y0, pa = w + 2; const float fa = (float)z.y0, fb = (float)z.y1;
    if (g->tipo == G_TODO) { for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) cob[y * paso + x] = g->factor; return; }
    if (g->tipo == G_COB) {
        for (int y = 0; y < h; y++) { const float *s = g->cob + (size_t)(z.y0 + y - (int)g->y0) * (size_t)g->cw + (z.x0 - (int)g->x0); for (int x = 0; x < w; x++) cob[y * paso + x] = s[x] * g->factor; }
        return;
    }
    if (g->tipo == G_MOTAS) { for (int y = 0; y < h; y++) memset(cob + (size_t)y * (size_t)paso, 0, (size_t)w * sizeof(float)); return; }   // las pinta banda(), una a una
    memset(T->acu, 0, (size_t)pa * (size_t)h * sizeof(float));
    if (g->tipo == G_CAJAS) {
        const Caja *c = cajas_de(g);
        POR_GRUPOS(g, i, fa, fb) {
            const float y0 = fmax2(c[i].y0, fa), y1 = fmin2(c[i].y1, fb); if (!(y1 > y0)) continue;
            const float a = c[i].x0 - (float)z.x0, b = c[i].x1 - (float)z.x0;
            for (int y = (int)y0; (float)y < y1; y++) tramo(T->acu + (size_t)(y - z.y0) * (size_t)pa, w, a, b, c[i].dens * (fmin2(y1, (float)(y + 1)) - fmax2(y0, (float)y)));
        }
    } else if (g->tipo == G_CIRCULO) {
        for (int y = 0; y < h; y++) for (int k = 0; k < SUB; k++) {
            const double dy = z.y0 + y + (k + 0.5) / SUB - g->cy, q = g->r * g->r - dy * dy;
            if (q > 0) { const double dx = sqrt(q), c = g->cx - z.x0; tramo(T->acu + (size_t)y * (size_t)pa, w, (float)(c - dx), (float)(c + dx), 1.f / SUB); }
        }
    } else {
        const Seg *s = g->v;
        POR_GRUPOS(g, i, fa, fb) area(T->acu, pa, z, &s[i]);
        if (g->tipo != G_AREA) {
            // Con vueltas 0 y 1 (o 0 y -1) en toda la fila, el área con signo es la respuesta exacta. Si no, 16 líneas por fila.
            size_t *n = (size_t[ALTO * SUB + 1]){0}, tot = 0;
            for (int pasada = 0; pasada < 2; pasada++) {
                POR_GRUPOS(g, i, fa, fb) {
                    Seg q = s[i]; int d = 1; if (q.y0 > q.y1) { q = (Seg){q.x1, q.y1, q.x0, q.y0}; d = -1; }
                    if (q.y1 <= fa || q.y0 >= fb || q.y0 == q.y1) continue;
                    const float a = (q.y0 - fa) * SUB - 0.5f, b = (q.y1 - fa) * SUB - 0.5f, m = (q.x1 - q.x0) / (q.y1 - q.y0);
                    const int ia = a < 0 ? 0 : (int)ceilf(a), ib = b > h * SUB ? h * SUB : (int)ceilf(b);
                    for (int l = ia; l < ib; l++) {
                        if (!pasada) { n[l + 1]++; continue; }
                        T->cr[n[l]++] = (Cruce){q.x0 + (fa + ((float)l + 0.5f) / SUB - q.y0) * m - (float)z.x0, d};
                    }
                }
                if (!pasada) {
                    for (int l = 0; l < h * SUB; l++) n[l + 1] += n[l];
                    tot = n[h * SUB];
                    if (tot > T->ccr) { free(T->cr); T->ccr = tot * 2 + 1024; T->cr = malloc(T->ccr * sizeof(Cruce)); if (!T->cr) { T->ccr = 0; return; } }
                }
            }
            for (int y = 0; y < h; y++) {                 // tras la segunda pasada, n[l] es el final de l
                int lo = 0, hi = 0; float *d = T->acu + (size_t)y * (size_t)pa; Cruce *c = T->cr;
                for (int k = 0; k < SUB; k++) {
                    const int l = y * SUB + k; const size_t a = l ? n[l - 1] : 0, b = n[l]; int v = 0;
                    ordena(c + a, b - a);
                    for (size_t i = a; i < b; i++) { v += c[i].d; lo = imin(lo, v); hi = imax(hi, v); }
                }
                if (hi - lo <= 1) continue;
                memset(d, 0, (size_t)pa * sizeof(float));
                for (int k = 0; k < SUB; k++) {
                    const int l = y * SUB + k; const size_t a = l ? n[l - 1] : 0, b = n[l]; int v = 0;
                    for (size_t i = a; i + 1 < b; i++) { v += c[i].d; if (g->tipo == G_PARIMPAR ? v & 1 : v) tramo(d, w, c[i].x, c[i + 1].x, 1.f / SUB); }
                }
            }
        }
    }
    for (int y = 0; y < h; y++) {
        const float *d = T->acu + (size_t)y * (size_t)pa; float *c = cob + (size_t)y * (size_t)paso, a = 0;
        for (int x = 0; x < w; x += BQ) {                 // casi todos los bloques no tienen ningún borde: un solo valor
            const int m = imin(w - x, BQ); float t = 0; for (int i = 0; i < m; i++) t += fabsf(d[x + i]);
            if (t == 0) { const float v = redondo(a) * g->factor; for (int i = 0; i < m; i++) c[x + i] = v; continue; }
            for (int i = 0; i < m; i++) { a += d[x + i]; c[x + i] = a; }
            for (int i = 0; i < m; i++) c[x + i] = redondo(c[x + i]) * g->factor;
        }
    }
}

// ---- bloques de una banda
EN_LINEA int por_fila(int w) { return (w + BQ - 1) / BQ; }
static void estrena1(Taller *T, uint32_t *e, int y, int q) {   // pasa un bloque a coma flotante, con lo que se veía en él
    const int x = q * BQ, m = imin(T->w - x, BQ); float *d = T->bl + ((size_t)y * (size_t)T->w + (size_t)x) * 4, c[4] = {T->papel, T->papel, T->papel, T->papel};
    if (*e != LISO) { memcpy(c, T->L->d.v[*e - 1].rgb, 12); c[3] = 1; }
    for (int i = 0; i < m; i++) memcpy(d + 4 * i, c, 16);
    *e = MIXTO;
}
static void estrena(Taller *T, int y, int x0, int x1) {
    if (!T->est || x0 >= x1) return;
    uint32_t *e = T->est + y * por_fila(T->w); for (int q = x0 / BQ; q <= (x1 - 1) / BQ; q++) if (e[q] != MIXTO) estrena1(T, &e[q], y, q);
}

// ---- recortes de una banda
// Lo de dentro de un recorte es un grupo: se pinta con sí o no por píxel y, al salir, los del borde se mezclan una sola vez con lo que
// había al entrar. Multiplicar la cobertura en cada relleno dejaría ver el fondo tantas veces como piezas haya.
static int crece(void **p, size_t *cap, size_t n, size_t t) { if (n < *cap) return 1; const size_t c = *cap * 2 + 256; void *q = realloc(*p, c * t); if (!q) return 0; *p = q; *cap = c; return 1; }
static void sale(Taller *T, float *lz, Zona b) {
    const Nivel *n = &T->niv[--T->nn]; const int w = T->w, h = b.y1 - b.y0; const int32_t yo = (int32_t)T->nn + 1;
    for (size_t k = n->par; k < T->np; k++) { const Borde *q = &T->par[k]; const int bx = (int)(q->i % (uint32_t)w); estrena(T, (int)(q->i / (uint32_t)w), bx, bx + 1); float *d = lz + (size_t)q->i * 4; for (int j = 0; j < 4; j++) d[j] = q->v[j] + (n->suma ? d[j] : d[j] - q->v[j]) * q->m; }
    T->np = n->par;
    if (n->muertos) for (int y = 0; y < h; y++) { int32_t *m = T->mue + y * w; float *s = T->sop + y * w; for (int x = n->x0; x < n->x1; x++) { const int si = m[x] == yo; s[x] = si ? 1 : s[x]; m[x] = si ? 0 : m[x]; } }
}
static void listo(Taller *T) {                            // sin recortes abiertos: todo se ve
    const size_t n = (size_t)T->w * (size_t)T->alto; if (T->listo) return;
    for (size_t k = 0; k < n; k++) T->sop[k] = 1;
    memset(T->mue, 0, n * 4); T->listo = 1;
}
static void entra_en(Taller *T, float *lz, const Recorte *rc, int32_t id, Zona b) {
    const Geo *g = &rc->g;
    const int w = T->w, h = b.y1 - b.y0; int x0 = 0, x1 = w; if (T->nn) { x0 = T->niv[T->nn - 1].x0; x1 = T->niv[T->nn - 1].x1; }
    Nivel *n = &T->niv[T->nn++]; const int32_t yo = (int32_t)T->nn; *n = (Nivel){id, x0, x1, 0, T->np, rc->suma}; if (x0 >= x1 || g->tipo == G_TODO) return;
    if (g->tipo == G_CAJAS && g->n == 1) { const Caja *c = cajas_de(g); if (c->x0 <= (float)x0 && c->x1 >= (float)x1 && c->y0 <= (float)b.y0 && c->y1 >= (float)b.y1 && c->dens >= 1) return; }
    const Zona z = corta(zona_de(g, w, b.y1), (Zona){x0, b.y0, x1, b.y1}); if (vacia(z)) { n->x0 = n->x1 = 0; return; }
    listo(T); cubre(T, g, z, T->cob, w); n->x0 = z.x0; n->x1 = z.x1;
    for (int y = 0; y < h; y++) {
        int32_t *m = T->mue + y * w; float *s = T->sop + y * w; const int fuera = y + b.y0 < z.y0 || y + b.y0 >= z.y1; const float *c = T->cob + (y + b.y0 - z.y0) * w - z.x0;
        for (int x = z.x0; x < z.x1; x++) {
            const float a = fuera ? 0 : c[x]; if (a >= 0.999f || s[x] == 0) continue;
            if (a > 0.001f && crece((void **)&T->par, &T->cp, T->np, sizeof(Borde))) { estrena(T, y, x, x + 1); const uint32_t i = (uint32_t)(y * w + x); Borde *q = &T->par[T->np++]; q->i = i; q->m = a; memcpy(q->v, lz + (size_t)i * 4, 16); if (rc->suma) memset(lz + (size_t)i * 4, 0, 16); }
            else if (a < 0.5f) { s[x] = 0; m[x] = yo; n->muertos = 1; }
        }
    }
}
// Deja abiertos justo los recortes de `id`. Un recorte siempre va detrás de su padre en la lista, y con eso basta para ver quién sobra.
static const Nivel *entra(Taller *T, const Lista *L, float *lz, int32_t id, Zona b) {
    static const Nivel nada = {-1, 0, 0, 0, 0, 0}; int32_t p = id; size_t k = 0;
    while (T->nn && T->niv[T->nn - 1].id != p) { if (T->niv[T->nn - 1].id > p) sale(T, lz, b); else { p = L->c.v[p].padre; k++; } }
    if (!T->nn) for (; p >= 0; p = L->c.v[p].padre) k++;
    if (id < 0) return NULL;
    while (T->nn + k >= T->cn) if (!crece((void **)&T->niv, &T->cn, T->cn, sizeof(Nivel))) return &nada;
    p = id; for (size_t j = T->nn + k; j-- > T->nn; p = L->c.v[p].padre) T->niv[j].id = p;
    while (k--) { const int32_t q = T->niv[T->nn].id; entra_en(T, lz, &L->c.v[q], q, b); }
    return &T->niv[T->nn - 1];
}

// ---- mezcla: ISO 32000-1, 11.3
static float funde1(int m, float b, float s) {
    switch (m) {
    case M_MULTIPLY: return b * s;
    case M_SCREEN: return b + s - b * s;
    case M_OVERLAY: return b <= 0.5f ? 2 * b * s : 1 - 2 * (1 - b) * (1 - s);
    case M_DARKEN: return fmin2(b, s);
    case M_LIGHTEN: return fmax2(b, s);
    case M_DODGE: return b <= 0 ? 0 : s >= 1 ? 1 : fmin2(1, b / (1 - s));
    case M_BURN: return b >= 1 ? 1 : s <= 0 ? 0 : 1 - fmin2(1, (1 - b) / s);
    case M_HARD: return s <= 0.5f ? 2 * b * s : 1 - 2 * (1 - b) * (1 - s);
    case M_SOFT: { if (s <= 0.5f) return b - (1 - 2 * s) * b * (1 - b); const float d = b <= 0.25f ? ((16 * b - 12) * b + 4) * b : sqrtf(b); return b + (2 * s - 1) * (d - b); }
    case M_DIFFERENCE: return fabsf(b - s);
    case M_EXCLUSION: return b + s - 2 * b * s;
    }
    return s;
}
// Los modos de G en G píxeles y sin saltos dentro: lo vectoriza el compilador. d y s, premultiplicados; a, la opacidad de la forma.
enum { G = 16 };
#define CADA for (int i = 0; i < G; i++)
typedef struct { float r[G], g[G], b[G]; } Tres;
EN_LINEA void lum_de(const Tres *c, float *l) { CADA l[i] = 0.3f * c->r[i] + 0.59f * c->g[i] + 0.11f * c->b[i]; }
EN_LINEA void pon_lum_g(const Tres *c, const float *l, Tres *r) {
    float o[G]; lum_de(c, o);
    CADA {
        const float d = l[i] - o[i], x = c->r[i] + d, y = c->g[i] + d, z = c->b[i] + d, L = l[i], n = fmin2(x, fmin2(y, z)), m = fmax2(x, fmax2(y, z));
        const float e = n < 0 ? L / (L - n) : 1, f = m > 1 ? (1 - L) / (m - L) : 1, k = e * f;   // con n < 0 y m > 1 a la vez se aplican las dos, como en serie
        r->r[i] = acota01(L + (x - L) * k); r->g[i] = acota01(L + (y - L) * k); r->b[i] = acota01(L + (z - L) * k);
    }
}
EN_LINEA void pon_sat_g(const Tres *c, const Tres *de, Tres *r) {
    CADA {
        const float n = fmin2(c->r[i], fmin2(c->g[i], c->b[i])), x = fmax2(c->r[i], fmax2(c->g[i], c->b[i])), s = fmax2(de->r[i], fmax2(de->g[i], de->b[i])) - fmin2(de->r[i], fmin2(de->g[i], de->b[i])), k = x > n ? s / (x - n) : 0;
        r->r[i] = (c->r[i] - n) * k; r->g[i] = (c->g[i] - n) * k; r->b[i] = (c->b[i] - n) * k;
    }
}
static void mezcla_modo(float *restrict d, const float *restrict cob, int n, const float *rgb, const float *restrict capa, float alfa, int modo) {
    for (int x = 0; x < n; x += G) {
        const int m = n - x < G ? n - x : G; float a[G], ab[G]; Tres s, b, f; float al = 0;
        CADA a[i] = 0;
        for (int i = 0; i < m; i++) { a[i] = cob[x + i] * alfa * (capa ? capa[4 * (x + i) + 3] : 1); al = fmax2(al, a[i]); }
        if (!(al > 0)) continue;
        if (capa) { CADA { const int j = x + (i < m ? i : 0); const float ca = capa[4 * j + 3], q = ca > 0 ? 1 / ca : 0; s.r[i] = acota01(capa[4 * j] * q); s.g[i] = acota01(capa[4 * j + 1] * q); s.b[i] = acota01(capa[4 * j + 2] * q); } }
        else CADA { s.r[i] = rgb[0]; s.g[i] = rgb[1]; s.b[i] = rgb[2]; }
        CADA { const int j = x + (i < m ? i : 0); const float t = d[4 * j + 3], q = t > 0 ? 1 / t : 0; ab[i] = t; b.r[i] = acota01(d[4 * j] * q); b.g[i] = acota01(d[4 * j + 1] * q); b.b[i] = acota01(d[4 * j + 2] * q); }
        float l[G]; Tres t;
        #define CANAL(e) CADA { { const float B = b.r[i], S = s.r[i]; f.r[i] = (e); } { const float B = b.g[i], S = s.g[i]; f.g[i] = (e); } { const float B = b.b[i], S = s.b[i]; f.b[i] = (e); } } break
        switch (modo) {
        case M_MULTIPLY: CANAL(B * S);
        case M_SCREEN: CANAL(B + S - B * S);
        case M_DIFFERENCE: CANAL(fabsf(B - S));
        case M_EXCLUSION: CANAL(B + S - 2 * B * S);
        case M_DARKEN: CANAL(fmin2(B, S));
        case M_LIGHTEN: CANAL(fmax2(B, S));
        case M_OVERLAY: CANAL(B <= 0.5f ? 2 * B * S : 1 - 2 * (1 - B) * (1 - S));
        case M_HARD: CANAL(S <= 0.5f ? 2 * B * S : 1 - 2 * (1 - B) * (1 - S));
        case M_HUE: pon_sat_g(&s, &b, &t); lum_de(&b, l); pon_lum_g(&t, l, &f); break;
        case M_SATURATION: pon_sat_g(&b, &s, &t); lum_de(&b, l); pon_lum_g(&t, l, &f); break;
        case M_COLOR: lum_de(&b, l); pon_lum_g(&s, l, &f); break;
        case M_LUMINOSITY: lum_de(&s, l); pon_lum_g(&b, l, &f); break;
        default: for (int i = 0; i < G; i++) { f.r[i] = funde1(modo, b.r[i], s.r[i]); f.g[i] = funde1(modo, b.g[i], s.g[i]); f.b[i] = funde1(modo, b.b[i], s.b[i]); }
        }
        for (int i = 0; i < m; i++) {
            float *q = d + 4 * (x + i); const float u = a[i], v = u * (1 - ab[i]), w = u * ab[i];
            q[0] = (1 - u) * q[0] + v * s.r[i] + w * f.r[i]; q[1] = (1 - u) * q[1] + v * s.g[i] + w * f.g[i]; q[2] = (1 - u) * q[2] + v * s.b[i] + w * f.b[i]; q[3] = ab[i] + u - ab[i] * u;
        }
    }
}
static void mezcla(float *restrict d, const float *restrict cob, int n, const float *rgb, const float *restrict capa, float alfa, int modo) {
    if (modo) { mezcla_modo(d, cob, n, rgb, capa, alfa, modo); return; }
    if (!capa) {
        const float r = rgb[0], g = rgb[1], b = rgb[2];
        for (int x = 0; x < n; x++) { const float a = cob[x] * alfa, t = 1 - a; d[4 * x] = d[4 * x] * t + r * a; d[4 * x + 1] = d[4 * x + 1] * t + g * a; d[4 * x + 2] = d[4 * x + 2] * t + b * a; d[4 * x + 3] = d[4 * x + 3] * t + a; }
        return;
    }
    for (int x = 0; x < n; x++) { const float c = cob[x] * alfa, t = 1 - c * capa[4 * x + 3]; for (int k = 0; k < 4; k++) d[4 * x + k] = d[4 * x + k] * t + capa[4 * x + k] * c; }
}
// Color liso con mezcla normal en la fila y de la banda. Un bloque sin cobertura no se toca y uno cubierto del todo solo apunta su color.
static void mezcla_lisa(Taller *T, float *lz, int y, int x0, int n, const float *cob, const float *rgb, float alfa, uint32_t dib) {
    float *d = lz + ((ptrdiff_t)y * T->w + x0) * 4;
    if (!T->est) { mezcla(d, cob, n, rgb, NULL, alfa, 0); return; }
    uint32_t *e = T->est + y * por_fila(T->w); const int x1 = x0 + n;
    for (int q = x0 / BQ; q * BQ < x1; q++) {
        const int a = imax(q * BQ, x0), b = imin(q * BQ + BQ, x1); const float *c = cob + (a - x0); float mn = 1, mx = 0;
        for (int i = 0; i < b - a; i++) { mn = fmin2(mn, c[i]); mx = fmax2(mx, c[i]); }
        if (mx <= 0) continue;
        if (mn >= 1 && alfa >= 1 && a == q * BQ && b == imin(q * BQ + BQ, T->w)) { e[q] = dib + 1; continue; }
        if (e[q] != MIXTO) estrena1(T, &e[q], y, q);
        mezcla(d + (a - x0) * 4, c, b - a, rgb, NULL, alfa, 0);
    }
}

// ---- bandas
typedef struct { Motor *M; Lista *L; float *lz; uint8_t *rgb; int papel; int nb, nt, alto; size_t por; uint32_t *n, *corte, *idx; size_t *ini; Taller *t; } Obra;
static int opaco(const Dib *d) { return d->alfa >= 1 && !d->modo && d->masc < 0 && d->pint < 0 && d->clip < 0; }
static void cuenta(void *v, int i, int hilo) {
    Obra *o = v; Lista *L = o->L; (void)hilo; uint32_t *n = o->n + (size_t)i * (size_t)o->nb, *c = o->corte + (size_t)i * (size_t)o->nb;
    for (size_t j = (size_t)i * o->por, e = j + o->por < L->d.n ? j + o->por : L->d.n; j < e; j++) {
        const Dib *d = &L->d.v[j]; const Geo *g = geo_de(L, d); const Zona z = zona_de(g, L->w, L->h); if (vacia(z)) continue;
        for (int b = z.y0 / o->alto; b <= (z.y1 - 1) / o->alto; b++) n[b]++;
        if (g->factor >= 1 && (g->tipo == G_TODO || (g->tipo == G_CAJAS && g->n == 1)) && opaco(d)) {
            float y0 = 0, y1 = (float)L->h;
            if (g->tipo == G_CAJAS) { const Caja *k = cajas_de(g); if (k->x0 > 0 || k->x1 < (float)L->w || k->dens < 1) continue; y0 = k->y0; y1 = k->y1; }
            for (int b = z.y0 / o->alto; b <= (z.y1 - 1) / o->alto; b++) if (y0 <= (float)(b * o->alto) && y1 >= (float)imin(L->h, b * o->alto + o->alto)) c[b] = (uint32_t)j + 1;
        }
    }
}
static void apunta(void *v, int i, int hilo) {
    Obra *o = v; Lista *L = o->L; (void)hilo; size_t *p = o->ini + (size_t)i * (size_t)o->nb;
    for (size_t j = (size_t)i * o->por, e = j + o->por < L->d.n ? j + o->por : L->d.n; j < e; j++) {
        const Zona z = zona_de(geo_de(L, &L->d.v[j]), L->w, L->h); if (vacia(z)) continue;
        for (int b = z.y0 / o->alto; b <= (z.y1 - 1) / o->alto; b++) o->idx[p[b]++] = (uint32_t)j;
    }
}
// Lo que de verdad se ve de un polígono pequeño en la zona: la caja de un giro grande toca el lienzo aunque el polígono no lo haga.
// `llena` sale 1 si la pieza tapa toda la zona sin que se vea ningún borde.
static Zona visible(const Geo *g, Zona z, int *llena) {
    *llena = g->tipo == G_TODO && g->factor >= 1; if (vacia(z)) return z;
    if (g->tipo == G_CAJAS && g->n == 1) { const Caja *c = cajas_de(g); *llena = g->factor >= 1 && c->dens >= 1 && c->x0 <= (float)z.x0 && c->y0 <= (float)z.y0 && c->x1 >= (float)z.x1 && c->y1 >= (float)z.y1; return z; }
    if ( g->n > 64 || (g->tipo != G_AREA && g->tipo != G_NOCERO && g->tipo != G_PARIMPAR)) return z;
    const float X0 = (float)z.x0, Y0 = (float)z.y0, X1 = (float)z.x1, Y1 = (float)z.y1; float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f; int vu[4] = {0}, pares[4] = {0};
    for (size_t i = 0; i < g->n; i++) {
        const Seg s = ((const Seg *)g->v)[i]; double a = 0, b = 1; const double dx = (double)s.x1 - s.x0, dy = (double)s.y1 - s.y0, p[4] = {-dx, dx, -dy, dy}, q[4] = {(double)s.x0 - X0, (double)X1 - s.x0, (double)s.y0 - Y0, (double)Y1 - s.y0}; int fuera = 0;
        for (int k = 0; k < 4; k++) { if (p[k] == 0) { if (q[k] < 0) fuera = 1; } else { const double t = q[k] / p[k]; if (p[k] < 0) a = dmax(a, t); else b = dmin(b, t); } }
        if (!fuera && a <= b) for (int k = 0; k < 2; k++) { const double t = k ? b : a; const float x = (float)(s.x0 + dx * t), y = (float)(s.y0 + dy * t); x0 = fmin2(x0, x); x1 = fmax2(x1, x); y0 = fmin2(y0, y); y1 = fmax2(y1, y); }
        for (int k = 0; k < 4; k++) { const double cx = k & 1 ? X1 : X0, cy = k & 2 ? Y1 : Y0; if ((s.y0 <= cy) != (s.y1 <= cy) && s.x0 + dx * (cy - s.y0) / dy < cx) { vu[k] += s.y1 > s.y0 ? 1 : -1; pares[k] ^= 1; } }
    }
    // Los lados horizontales no están en la lista: se notan porque el final de uno no es el principio del siguiente. Su fila también es borde.
    for (size_t i = 0; i < g->n; i++) {
        const Seg s = ((const Seg *)g->v)[i], t = ((const Seg *)g->v)[i + 1 < g->n ? i + 1 : 0]; if (s.x1 == t.x0 && s.y1 == t.y0) continue;
        for (int k = 0; k < 2; k++) { const float y = k ? t.y0 : s.y1; if (y >= Y0 && y <= Y1) { x0 = X0; x1 = X1; y0 = fmin2(y0, y); y1 = fmax2(y1, y); } }
    }
    for (int k = 0; k < 4; k++) if (g->tipo == G_PARIMPAR ? pares[k] : vu[k]) { *llena = x0 > x1 && g->factor >= 1; return z; }   // una esquina dentro: la zona entera
    if (x0 > x1) return (Zona){0, 0, 0, 0};
    return corta(z, (Zona){entero(floor(x0 - 1e-3), 0, z.x1), entero(floor(y0 - 1e-3), 0, z.y1), entero(ceil(x1 + 1e-3), 0, z.x1), entero(ceil(y1 + 1e-3), 0, z.y1)});
}
// Piezas seguidas del mismo color y con el mismo recorte. Mezclarlas de una en una deja ver el fondo en las juntas (a + b - ab); si en el
// píxel no suman más de 1, no se pisan y lo exacto es la suma. Si se pisan, lo mismo que mezclarlas en orden: 1 - prod(1 - a).
// Los dibujos de una banda, en orden; un G_MOTAS se va dando mota a mota.
typedef struct { const Dib *d; const Mota *m; const float *rgb; uint32_t i; } Pieza;   // m: NULL si es el dibujo entero
typedef struct { const Lista *L; const uint32_t *ix; size_t n, j, k; uint32_t desde; int y0, y1; } Fila;
EN_LINEA int saca(Fila *F, Pieza *p) {
    for (; F->j < F->n; F->j++) {
        const uint32_t i = F->ix[F->j]; if (i < F->desde) continue;
        const Dib *d = &F->L->d.v[i]; const Geo *g = geo_de(F->L, d); if (g->tipo != G_MOTAS) { *p = (Pieza){d, NULL, d->rgb, i}; F->j++; return 1; }
        const Mota *v = g->v; const float a = (float)F->y0, b = (float)F->y1; const int y0 = F->y0, y1 = F->y1;
        for (size_t k = F->k; k < g->n; k++) {
            if (!(k & 63) && g->filas) { while (k < g->n && (g->filas[k / 64 * 2] >= b || g->filas[k / 64 * 2 + 1] <= a)) k += 64; if (k >= g->n) break; }
            if (v[k].y >= y1 || v[k].y + v[k].h <= y0) continue;
            *p = (Pieza){d, &v[k], v[k].rgb, i}; F->k = k + 1; return 1;
        }
        F->k = 0;
    }
    return 0;
}
EN_LINEA int casan(const Pieza *p, const Pieza *q) { const Dib *a = p->d, *b = q->d; return !memcmp(p->rgb, q->rgb, 12) && (a == b || (b->pint < 0 && a->clip == b->clip && a->masc == b->masc)) && a->pint < 0 && !a->modo && !b->modo; }
static Zona zona_mota(const Mota *m) { return (Zona){m->x, m->y, m->x + m->w, m->y + m->h}; }
static void cubre_mota(const Mota *m, Zona z, float *cob, int paso) { for (int y = z.y0; y < z.y1; y++) for (int x = z.x0; x < z.x1; x++) cob[(y - z.y0) * paso + x - z.x0] = m->c[2 * (y - m->y) + x - m->x]; }
// Pinta juntas `u`, `*p`, que casa con ella, y las que sigan casando. Deja en *p la siguiente y devuelve si la hay.
static int juntas(const Obra *o, Taller *T, float *lz, Zona B, Fila *F, const Pieza *u, Pieza *p) {
    const Lista *L = o->L; const int w = L->w, h = B.y1 - B.y0; const Pieza p0 = *u, *k = &p0; const Dib *d0 = p0.d; int hay = 1; int y0 = B.y1, y1 = B.y0, x0 = w, x1 = 0; Zona Z = B;
    const Nivel *r = entra(T, L, lz, d0->clip, B); if (r) { Z.x0 = r->x0; Z.x1 = r->x1; }
    for (; hay && casan(&p0, k); hay = k == p ? saca(F, p) : 1, k = p) {
        const Dib *d = k->d; const Geo *g = geo_de(L, d); int ll; const Zona z = k->m ? corta(zona_mota(k->m), Z) : visible(g, corta(zona_de(g, w, L->h), Z), &ll); if (vacia(z)) continue;
        const float f = g->factor * d->alfa; if (k->m) cubre_mota(k->m, z, T->cob, w); else { Geo q = *g; q.factor = 1; cubre(T, &q, z, T->cob, w); }
        // se estrena lo que falte de la caja sucia
        const int nx0 = imin(x0, z.x0), nx1 = imax(x1, z.x1), ny0 = imin(y0, z.y0), ny1 = imax(y1, z.y1);
        for (int y = ny0; y < ny1; y++) { const int nueva = y < y0 || y >= y1; for (int m = 0; m < 2; m++) { const int a = m ? (nueva ? nx1 : x1) : nx0, b = m ? nx1 : (nueva ? nx1 : x0); float *S = T->sum + (y - B.y0) * w, *C = T->tot + (y - B.y0) * w, *P = T->res + (y - B.y0) * w; for (int x = a; x < b; x++) { S[x] = 0; C[x] = 0; P[x] = 1; } } }
        x0 = nx0; x1 = nx1; y0 = ny0; y1 = ny1;
        for (int y = z.y0; y < z.y1; y++) { const float *c = T->cob + (y - z.y0) * w; float *S = T->sum + (y - B.y0) * w + z.x0, *C = T->tot + (y - B.y0) * w + z.x0, *P = T->res + (y - B.y0) * w + z.x0; for (int x = 0; x < z.x1 - z.x0; x++) { const float a = c[x] * f; S[x] += a; C[x] += c[x]; P[x] *= 1 - a; } }
    }
    (void)h;
    for (int y = y0; y < y1; y++) {
        const float *S = T->sum + (y - B.y0) * w, *C = T->tot + (y - B.y0) * w, *P = T->res + (y - B.y0) * w; float *c = T->cob;
        for (int x = x0; x < x1; x++) c[x - x0] = C[x] <= 1.002f ? (S[x] < 1 ? S[x] : 1) : 1 - P[x];
        if (r && T->listo) { const float *q = T->sop + (y - B.y0) * w; for (int x = x0; x < x1; x++) c[x - x0] *= q[x]; }
        if (d0->masc >= 0) { const float *q = L->m.v[d0->masc].p; if (q) { q += (size_t)y * (size_t)w; for (int x = x0; x < x1; x++) c[x - x0] *= q[x]; } }
        if (x1 > x0) mezcla_lisa(T, lz, y - B.y0, x0, x1 - x0, c, p0.rgb, 1, p0.i);
    }
    return hay;
}
// Una mota suelta. Con color liso, mezcla normal y nada que la tape, sus cuatro píxeles directamente: la misma cuenta que mezcla().
static void pinta_mota(Taller *T, float *lz, Zona B, Zona z, const Pieza *p, const float *masc, int recorta) {
    const Mota *m = p->m; const Dib *d = p->d; const int w = T->w;
    z = corta(z, zona_mota(m)); if (vacia(z)) return;
    for (int y = z.y0; y < z.y1; y++) {
        float c[2]; const int f = y - B.y0, n = z.x1 - z.x0; for (int k = 0; k < n; k++) c[k] = m->c[2 * (y - m->y) + z.x0 + k - m->x];
        if (recorta) for (int k = 0; k < n; k++) c[k] *= T->sop[f * w + z.x0 + k];
        if (masc) for (int k = 0; k < n; k++) c[k] *= masc[(size_t)y * (size_t)w + (size_t)(z.x0 + k)];
        if (d->modo || !T->est) { estrena(T, f, z.x0, z.x1); mezcla(lz + ((ptrdiff_t)f * w + z.x0) * 4, c, n, m->rgb, NULL, d->alfa, d->modo); continue; }
        uint32_t *e = T->est + f * por_fila(w);
        for (int k = 0; k < n; k++) {
            const int x = z.x0 + k; if (!(c[k] > 0)) continue;
            if (RARO(e[x / BQ] != MIXTO)) estrena1(T, &e[x / BQ], f, x / BQ);
            float *q = lz + ((ptrdiff_t)f * w + x) * 4; const float a = c[k] * d->alfa, t = 1 - a; q[0] = q[0] * t + m->rgb[0] * a; q[1] = q[1] * t + m->rgb[1] * a; q[2] = q[2] * t + m->rgb[2] * a; q[3] = q[3] * t + a;
        }
    }
}
EN_LINEA uint8_t byte_de(float v) { return (uint8_t)(int)(acota01(v) * 255.f + 0.5f); }
static atomic_int sin_sitio;
static void banda(void *v, int b, int hilo) {
    Obra *o = v; Lista *L = o->L; Taller *T = &o->t[hilo]; const int w = L->w; const Zona B = {0, b * o->alto, w, imin(L->h, b * o->alto + o->alto)};
    float *lz = o->rgb ? T->bl : o->lz + (size_t)B.y0 * (size_t)w * 4;   // la página no se guarda entera en coma flotante: cada banda, en la suya
    if (o->rgb) { T->L = L; T->papel = o->papel ? 1 : 0; memset(T->est, 0, (size_t)(B.y1 - B.y0) * (size_t)por_fila(w) * sizeof *T->est); }
    uint32_t desde = 0;
    for (int i = 0; i < o->nt; i++) { const uint32_t c = o->corte[(size_t)i * (size_t)o->nb + (size_t)b]; if (c) desde = c - 1; }
    // El índice viene en un trozo por hilo: se junta, o las piezas del mismo color a los dos lados de un corte no se sumarían (juntas).
    size_t todos = 0; int llenos = 0; const uint32_t *idx = NULL;
    for (int i = 0; i < o->nt; i++) { const size_t q = (size_t)i * (size_t)o->nb + (size_t)b, n = o->n[q]; if (n) { idx = o->idx + (o->ini[q] - n); llenos++; todos += n; } }
    if (llenos > 1) {
        while (T->cix < todos) if (!crece((void **)&T->ix, &T->cix, T->cix, sizeof *T->ix)) { atomic_store(&sin_sitio, 1); return; }
        size_t k = 0; for (int i = 0; i < o->nt; i++) { const size_t q = (size_t)i * (size_t)o->nb + (size_t)b, n = o->n[q]; if (n) memcpy(T->ix + k, o->idx + (o->ini[q] - n), n * sizeof *T->ix); k += n; }
        idx = T->ix;
    }
    {
        Fila F = {L, idx, todos, 0, 0, desde, B.y0, B.y1}; Pieza p, sig; int hay = saca(&F, &p), haysig;
        for (; hay; p = sig, hay = haysig) {
            haysig = saca(&F, &sig);
            if (haysig && casan(&p, &sig)) { haysig = juntas(o, T, lz, B, &F, &p, &sig); continue; }
            const Dib *d = p.d;
            if (p.m) {
                const Nivel *r = entra(T, L, lz, d->clip, B); Zona z = B; if (r) { z.x0 = r->x0; z.x1 = r->x1; }
                pinta_mota(T, lz, B, z, &p, d->masc >= 0 ? L->m.v[d->masc].p : NULL, r && T->listo); continue;
            }
            const Geo *g = geo_de(L, d); Zona z = corta(zona_de(g, w, L->h), B);
            if (vacia(z)) continue;
            const Nivel *r = entra(T, L, lz, d->clip, B); if (r) { z.x0 = imax(z.x0, r->x0); z.x1 = imin(z.x1, r->x1); if (vacia(z)) continue; }
            int ll; z = visible(g, z, &ll); if (vacia(z)) continue;
            const Capa *cp = d->pint >= 0 ? &L->p.v[d->pint].capa : NULL;
            if (cp) { z = corta(z, (Zona){cp->x0, cp->y0, cp->x0 + cp->w, cp->y0 + cp->h}); if (vacia(z) || !cp->p) continue; }
            if (ll && !(r && T->listo) && T->est && d->alfa >= 1 && !d->modo && d->masc < 0 && d->pint < 0) {         // tapa toda la zona: no hace falta calcular su cobertura
                for (int x = 0; x < z.x1 - z.x0; x++) T->cob[x] = 1;
                for (int y = z.y0; y < z.y1; y++) mezcla_lisa(T, lz, y - B.y0, z.x0, z.x1 - z.x0, T->cob, d->rgb, 1, p.i);
                continue;
            }
            cubre(T, g, z, T->cob, w);
            for (int y = z.y0; y < z.y1; y++) {
                float *c = T->cob + (y - z.y0) * w; const int n1 = z.x1 - z.x0;
                if (r && T->listo) { const float *q = T->sop + (y - B.y0) * w + z.x0; for (int x = 0; x < n1; x++) c[x] *= q[x]; }
                if (d->masc >= 0) { const float *q = L->m.v[d->masc].p; if (q) { q += (size_t)y * (size_t)w + (size_t)z.x0; for (int x = 0; x < n1; x++) c[x] *= q[x]; } }
                if (!cp && !d->modo) { mezcla_lisa(T, lz, y - B.y0, z.x0, n1, c, d->rgb, d->alfa, p.i); continue; }
                estrena(T, y - B.y0, z.x0, z.x1);
                mezcla(lz + ((ptrdiff_t)(y - B.y0) * w + z.x0) * 4, c, n1, d->rgb, cp ? cp->p + ((size_t)(y - cp->y0) * (size_t)cp->w + (size_t)(z.x0 - cp->x0)) * 4 : NULL, d->alfa, d->modo);
            }
        }
    }
    while (T->nn) sale(T, lz, B);
    if (o->rgb) {
        const int nq = por_fila(w);
        for (int y = 0; y < B.y1 - B.y0; y++) {
            uint8_t *d = o->rgb + (size_t)(B.y0 + y) * (size_t)w * 3; const uint32_t *e = T->est + y * nq; const float *f = lz + (size_t)y * (size_t)w * 4;
            for (int q = 0, k; q < nq; q = k) {
                for (k = q + 1; k < nq && e[k] == e[q];) k++;
                const int a = q * BQ, b = imin(k * BQ, w);
                if (e[q] == MIXTO) for (int i = a; i < b; i++) { const float t = 1 - f[4 * i + 3]; for (int c = 0; c < 3; c++) d[3 * i + c] = byte_de(f[4 * i + c] + t); }
                else if (e[q] == LISO) memset(d + 3 * a, 255, (size_t)(b - a) * 3);
                else { const float *c = L->d.v[e[q] - 1].rgb; const uint8_t u[3] = {byte_de(c[0]), byte_de(c[1]), byte_de(c[2])}; for (int i = a; i < b; i++) memcpy(d + 3 * i, u, 3); }
            }
        }
    }
}
static Taller *talleres(Motor *M, int w, int alto, int pagina) {   // solo reparte sitio: cada hilo estrena lo suyo en listo()
    const int nh = hilos_cuantos(); Taller *t = pide0(&M->M, (size_t)nh * sizeof *t); const size_t f = ((size_t)(w + 2) * (size_t)alto * sizeof(float) + 63) & ~(size_t)63, e = pagina ? ((size_t)por_fila(w) * (size_t)alto * 4 + 63) & ~(size_t)63 : 0;
    for (int i = 0; i < nh; i++) {
        char *p = pide(&M->M, f * 11 + e); float **q[7] = {&t[i].acu, &t[i].cob, &t[i].sum, &t[i].tot, &t[i].res, &t[i].sop, (float **)&t[i].mue};
        t[i].w = w; t[i].alto = alto; for (int k = 0; k < 7; k++) *q[k] = (float *)(p + f * (size_t)k);
        t[i].bl = (float *)(p + f * 7); t[i].est = pagina ? (uint32_t *)(p + f * 11) : NULL;
    }
    return t;
}
static void suelta_taller(Taller *t) { free(t->cr); free(t->niv); free(t->par); free(t->ix); }
typedef struct { const Geo *g; int w, h, x0, y0, cw, ch; float *cob; Taller *t; } Aparte;
static void aparte(void *v, int i, int hilo) {
    Aparte *a = v; Taller *T = &a->t[hilo]; const Zona B = {a->x0, a->y0 + i * ALTO, a->x0 + a->cw, imin(a->y0 + a->ch, a->y0 + i * ALTO + ALTO)}, z = corta(zona_de(a->g, a->w, a->h), B);
    for (int y = B.y0; y < B.y1; y++) memset(a->cob + (size_t)(y - a->y0) * (size_t)a->cw, 0, (size_t)a->cw * sizeof(float));
    if (!vacia(z)) cubre(T, a->g, z, a->cob + (size_t)(z.y0 - a->y0) * (size_t)a->cw + (z.x0 - a->x0), a->cw);
}
void cobertura_aparte(Motor *M, const Geo *g, int w, int h, float *cob, int x0, int y0, int cw, int ch) {
    Aparte a = {g, w, h, x0, y0, cw, ch, cob, talleres(M, cw, ALTO, 0)}; reparte((ch + ALTO - 1) / ALTO, aparte, &a);
    for (int i = 0; i < hilos_cuantos(); i++) suelta_taller(&a.t[i]);
}
static Zona visible_con_recortes(const Lista *L, const Dib *d, int *llena) {
    Zona z = visible(geo_de(L, d), zona_de(geo_de(L, d), L->w, L->h), llena); int k = 0; *llena &= z.x0 == 0 && z.y0 == 0 && z.x1 == L->w && z.y1 == L->h;
    for (int32_t c = d->clip; c >= 0 && !vacia(z); c = L->c.v[c].padre) { int ll; if (++k > 16) { *llena = 0; break; } z = corta(z, visible(&L->c.v[c].g, zona_de(&L->c.v[c].g, L->w, L->h), &ll)); *llena &= ll; }
    *llena &= z.x0 == 0 && z.y0 == 0 && z.x1 == L->w && z.y1 == L->h;
    return z;
}
// Antes de preparar nada: fuera lo que no se ve; lo que tapa el lienzo entero sin borde a la vista se dice así, y con ello lo opaco borra
// todo lo anterior (Oclusion.salta_tapado). Un patrón de celdas grandes en ese caso no necesita capa: sus celdas se dibujan aquí mismo.
static void poda(Motor *M, Lista *L) {
    if (L->d.n > 20000) return;
    VEC(Dib) sal = {0}; VEC(struct { Dib *v; size_t i, n; }) pila = {0}; uint32_t todo = UINT32_MAX;
    EMPUJA(&M->M, pila).v = L->d.v; pila.v[0].i = 0; pila.v[0].n = L->d.n;
    while (pila.n) {
        const size_t t = pila.n - 1; if (pila.v[t].i == pila.v[t].n) { pila.n--; continue; }
        Dib d = pila.v[t].v[pila.v[t].i++]; int ll; const Zona z = geo_de(L, &d)->tipo == G_PUNTOS ? (Zona){0, 0, 1, 1} : visible_con_recortes(L, &d, &ll); if (geo_de(L, &d)->tipo == G_PUNTOS) ll = 0;
        if (vacia(z)) continue;
        if (ll) {
            if (todo == UINT32_MAX) { todo = (uint32_t)L->g.n; EMPUJA(&M->M, L->g) = (Geo){.tipo = G_TODO, .factor = 1}; }
            d.geo = todo; d.lista = 0; d.clip = -1;
            if (opaco(&d)) sal.n = 0;
            if (d.pint >= 0 && d.alfa >= 1 && !d.modo && d.masc < 0 && L->p.v[d.pint].tipo == P_PATRON && pila.n < 60) {
                const size_t n0 = L->d.n; if (patron_aqui(M, L, d.pint)) { const size_t k = L->d.n - n0; Dib *q = pide(&M->M, k * sizeof *q + 8); if (k) memcpy(q, L->d.v + n0, k * sizeof *q); L->d.n = n0; EMPUJA(&M->M, pila).v = q; pila.v[pila.n - 1].i = 0; pila.v[pila.n - 1].n = k; continue; }
            }
        }
        EMPUJA(&M->M, sal) = d;
    }
    L->d.v = sal.v; L->d.n = sal.n; L->d.cap = sal.cap;
}
static void pinta_en(Motor *M, Lista *L, float *lz, uint8_t *rgb, int papel) {
    if (!L->d.n && !rgb) return;
    if (M->rutas & R_RECORTES) ruta_recortes(M, L);
    poda(M, L);
    // lo que cada pintura tiene que cubrir
    int (*c)[4] = pide(&M->M, (L->p.n + 1) * sizeof *c);
    for (size_t i = 0; i < L->p.n; i++) { c[i][0] = L->w; c[i][1] = L->h; c[i][2] = c[i][3] = 0; }
    uint8_t *um = pide0(&M->M, L->m.n + 1);
    for (size_t i = 0; i < L->d.n; i++) {
        const Dib *d = &L->d.v[i]; Geo *g = geo_de(L, d);
        if (g->tipo == G_PUNTOS) ruta_puntos(M, L, g);
        else if (g->n > 200000 && (g->tipo == G_NOCERO) && (M->rutas & R_AGUJAS)) {
            const Zona z = zona_de(g, L->w, L->h); const int w = z.x1 - z.x0, h = z.y1 - z.y0; if (vacia(z)) continue;
            float *cob = pide(&M->M, (size_t)w * (size_t)h * sizeof(float));
            if (ruta_agujas(M, g, L->w, L->h, cob, z.x0, z.y0, w, h)) { g->tipo = G_COB; g->cob = cob; g->cw = w; g->x0 = (float)z.x0; g->y0 = (float)z.y0; g->x1 = (float)z.x1; g->y1 = (float)z.y1; }
        }
        if (d->masc >= 0) um[d->masc] = 1;
        if (d->pint >= 0) { int ll; const Zona z = visible_con_recortes(L, d, &ll); int *k = c[d->pint]; if (vacia(z)) continue; k[0] = imin(k[0], z.x0); k[1] = imin(k[1], z.y0); k[2] = imax(k[2], z.x1); k[3] = imax(k[3], z.y1); }
    }
    for (size_t i = 0; i < L->p.n; i++) if (c[i][0] < c[i][2] && c[i][1] < c[i][3]) prepara_pintura(M, L, &L->p.v[i], c[i]);
    for (size_t i = 0; i < L->m.n; i++) if (um[i]) prepara_mascara(M, L, &L->m.v[i]);
    int alto = ALTO; while (alto > 4 && (size_t)alto * (size_t)L->w * 16 > 200000) alto /= 2;   // que la banda quepa en la caché de su núcleo: medidas/bandas.md
    Obra o = {.M = M, .L = L, .lz = lz, .rgb = rgb, .papel = papel, .alto = alto, .nb = (L->h + alto - 1) / alto};
    o.nt = L->d.n < 20000 ? 1 : hilos_cuantos() * 4; o.por = (L->d.n + (size_t)o.nt - 1) / (size_t)o.nt;
    const size_t nn = (size_t)o.nt * (size_t)o.nb;
    o.n = pide0(&M->M, nn * 4); o.corte = pide0(&M->M, nn * 4); o.ini = pide(&M->M, nn * 8);
    reparte(o.nt, cuenta, &o);
    size_t tot = 0; for (int b = 0; b < o.nb; b++) for (int i = 0; i < o.nt; i++) { const size_t k = (size_t)i * (size_t)o.nb + (size_t)b; o.ini[k] = tot; tot += o.n[k]; }
    o.idx = pide(&M->M, tot * 4 + 4);
    reparte(o.nt, apunta, &o);
    o.t = talleres(M, L->w, alto, rgb != NULL);
    if (o.nb > 1 && L->trabajo + tot < 64 && L->w * L->h < 40000) for (int b = 0; b < o.nb; b++) banda(&o, b, 0); else reparte(o.nb, banda, &o);
    for (int i = 0; i < hilos_cuantos(); i++) suelta_taller(&o.t[i]);
    if (atomic_exchange(&sin_sitio, 0)) falla(&M->M, "sin memoria para el índice");
}
void pinta(Motor *M, Lista *L, float *lz) { pinta_en(M, L, lz, NULL, 0); }
void pinta_pagina(Motor *M, Lista *L, int papel, uint8_t *rgb) { pinta_en(M, L, NULL, rgb, papel); }
