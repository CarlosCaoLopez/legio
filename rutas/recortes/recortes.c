// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `recortes`: muchos recortes seguidos, círculos o contornos de rectas (cóncavos también), con la página pintada de un color opaco
// entre uno y otro. El color de una muestra es el último pintado antes del primer recorte que la deja fuera (Orden.recorta_ok).
// Para no mirar todos los recortes en cada píxel se va de teselas grandes a pequeñas, y cada una hereda de la suya solo los que la cruzan:
//  - los grupos de 16 y de 256 tienen un círculo que cabe en todos: si la tesela cabe en él, no se miran (Disco.tesela_ok);
//  - si todos los lados están más lejos del centro que la media diagonal, la tesela está entera dentro o entera fuera, y lo dice el
//    centro (Vueltas.entera_ok); si hay uno solo cerca, ahí el recorte es un semiplano (Vueltas.tesela_ok).
#include "../../motor/motor.h"

enum { A = 16, MINIMO = 64, LADOS = 64, NIVELES = 3 };
static const size_t CAPAS = (size_t)1 << 30;
enum { CIRCULO, PLANO, ESQUINA, DENTRO, FUERA };          // las tres primeras, lo que se guarda de un recorte que cruza la tesela
static const int LADO[NIVELES] = {32, 8, 4};
static const float MEDIA = 0.7072f, HOLGURA = 0.01f, LEJOS = 16384;   // LEJOS: hasta ahí, el redondeo del float cabe en la holgura
typedef struct { float *x, *y, *r; int n; } Circulos;
typedef struct { float *a, *b, *c; int32_t *i, *t; int n, cap; } Cruzan;   // círculo: centro y radio; semiplano: dentro si a x + b y < c
typedef struct { _Alignas(LINEA_CACHE) Cruzan l[NIVELES]; } Taller;
typedef struct { int32_t id, n; } Eslabon;                // el recorte y sus lados; 0 si es un círculo
typedef struct {
    Circulos c, g1, g2; float *R, *vx, *vy; uint32_t *de; uint8_t *par;   // c: el círculo que cabe en cada recorte; R: el que lo contiene; de: sus vértices, el primero repetido hasta completar 8 lados
    float (*color)[4]; float SX[64], SY[64]; Capa *cp; Taller *t; atomic_int mal;   // color[i]: lo que se ve de una muestra que muere en el recorte i (premultiplicado)
    const Lista *L; const Eslabon *cad;
} Obra;

static Circulos hueco(Motor *M, int n) { const size_t b = (size_t)(n + 64) * 4; return (Circulos){pide(&M->M, b), pide(&M->M, b), pide(&M->M, b), n}; }
static void agrupa(const Circulos *c, int a, int k, Circulos *g, int j) {   // un círculo que cabe en los k, con margen por el redondeo
    double x = 0, y = 0, r = 1e30;
    for (int i = a; i < a + k; i++) { x += c->x[i]; y += c->y[i]; }
    x /= k; y /= k;
    for (int i = a; i < a + k; i++) r = dmin(r, c->r[i] - hypot(c->x[i] - x, c->y[i] - y));
    g->x[j] = (float)x; g->y[j] = (float)y; g->r[j] = (float)(r - 2e-3);
}
EN_LINEA uint64_t bits(const uint8_t *b) {
    uint64_t m = 0; for (int k = 0; k < 8; k++) { uint64_t w; memcpy(&w, b + 8 * k, 8); m |= ((w * UINT64_C(0x0102040810204080)) >> 56) << (8 * k); }
    return m;
}
EN_LINEA uint32_t fuera32(const float *restrict u, float e) { uint32_t m = 0; for (int j = 0; j < 32; j++) m |= (uint32_t)(u[j] > e) << j; return m; }
EN_LINEA uint64_t fuera(const float *restrict u, float e) { return fuera32(u, e) | (uint64_t)fuera32(u + 32, e) << 32; }
EN_LINEA float lejos(float x, float y) { return sqrtf(x * x + y * y); }

// ---- el contorno de un recorte
// Los lados horizontales no están en la geometría: se ponen (Vueltas.horizontal_ok). Si los demás no encajan así en una vuelta cerrada, 0.
static int contorno(const Geo *g, float *x, float *y) {
    int n = 0;
    if (g->tipo == G_CAJAS) {
        const Caja *c = cajas_de(g); if (g->n != 1 || c->dens < 1) return 0;
        const float X[4] = {c->x0, c->x1, c->x1, c->x0}, Y[4] = {c->y0, c->y0, c->y1, c->y1}; memcpy(x, X, 16); memcpy(y, Y, 16); n = 4;
    } else {
        if ((g->tipo != G_AREA && g->tipo != G_NOCERO && g->tipo != G_PARIMPAR) || !g->n || g->n > LADOS) return 0;
        const Seg *s = g->v; float ux = s->x0, uy = s->y0;
        for (size_t i = 0; i < g->n; i++) {
            if (s[i].x0 != ux || s[i].y0 != uy) { if (s[i].y0 != uy || n >= LADOS) return 0; x[n] = ux; y[n++] = uy; }
            if (n >= LADOS) return 0;
            x[n] = s[i].x0; y[n++] = s[i].y0; ux = s[i].x1; uy = s[i].y1;
        }
        if (ux != s->x0 || uy != s->y0) { if (uy != s->y0 || n >= LADOS) return 0; x[n] = ux; y[n++] = uy; }
    }
    for (int i = 0; i < n; i++) if (!(fabsf(x[i]) <= LEJOS && fabsf(y[i]) <= LEJOS)) return 0;
    return n;
}
// Cuántas vueltas da alrededor de (px, py). Del lado `k` ya se sabe de qué parte queda el punto (`parte`): está casi encima.
EN_LINEA int vueltas(const float *restrict x, const float *restrict y, int n, float px, float py, int k, float parte) {
    float g[LADOS]; int c[LADOS], v = 0;
    for (int j = 0; j < n; j++) { c[j] = (y[j] <= py) - (y[j + 1] <= py); g[j] = (x[j + 1] - x[j]) * (py - y[j]) - (y[j + 1] - y[j]) * (px - x[j]); }
    if (k >= 0) g[k] = parte;
    for (int j = 0; j < n; j++) v += (c[j] > 0) & (g[j] > 0);
    for (int j = 0; j < n; j++) v -= (c[j] < 0) & (g[j] < 0);
    return v;
}
EN_LINEA int dentro(const Obra *o, int i, int v) { return o->par[i] ? v & 1 : v != 0; }
EN_LINEA void a_lados(const float *restrict x, const float *restrict y, int n, float px, float py, float *restrict d) {   // distancias al cuadrado
    for (int j = 0; j < n; j++) {
        const float ux = x[j + 1] - x[j], uy = y[j + 1] - y[j], qx = px - x[j], qy = py - y[j], l = ux * ux + uy * uy;
        float t = (ux * qx + uy * qy) / (l > 0 ? l : 1); t = t > 0 ? t : 0; t = t < 1 ? t : 1;
        const float ex = qx - t * ux, ey = qy - t * uy; d[j] = ex * ex + ey * ey;
    }
}
// El contorno `i` en el disco de radio h alrededor de (px, py). Si sale PLANO, `s` es el semiplano de dentro.
static int clasifica(const Obra *o, int i, float px, float py, float h, float s[3]) {
    const float *x = o->vx + o->de[i], *y = o->vy + o->de[i]; const int n = (int)(o->de[i + 1] - o->de[i]) - 1; float d[LADOS]; const float tope = (h + HOLGURA) * (h + HOLGURA);
    a_lados(x, y, n, px, py, d);
    int cerca = 0; for (int j = 0; j < n; j++) cerca += d[j] < tope;
    if (cerca > 1) return ESQUINA;
    if (!cerca) return dentro(o, i, vueltas(x, y, n, px, py, -1, 0)) ? DENTRO : FUERA;
    int k = 0; while (!(d[k] < tope)) k++;
    const float ux = x[k + 1] - x[k], uy = y[k + 1] - y[k], l = 1 / lejos(ux, uy), nx = -uy * l, ny = ux * l, e = nx * (px - x[k]) + ny * (py - y[k]), parte = e >= 0 ? 1.f : -1.f;
    const int aqui = dentro(o, i, vueltas(x, y, n, px, py, k, parte)); if (fabsf(e) >= h) return aqui ? DENTRO : FUERA;
    const int alli = dentro(o, i, vueltas(x, y, n, px - parte * h * nx, py - parte * h * ny, k, -parte)); if (aqui == alli) return aqui ? DENTRO : FUERA;
    const float g = aqui ? parte : -parte; s[0] = -g * nx; s[1] = -g * ny; s[2] = -g * (nx * x[k] + ny * y[k]); return PLANO;
}
static uint64_t muestras(const Obra *o, int i, float px, float py) {   // las que deja fuera, una a una
    const float *x = o->vx + o->de[i], *y = o->vy + o->de[i]; const int n = (int)(o->de[i + 1] - o->de[i]) - 1; int v[64] = {0}; uint8_t b[64];
    for (int j = 0; j < n; j++) {
        const float ax = x[j] - px, ay = y[j] - py, by = y[j + 1] - py, ux = x[j + 1] - x[j], uy = y[j + 1] - y[j];
        for (int z = 0; z < 64; z++) { const float g = ux * (o->SY[z] - ay) - uy * (o->SX[z] - ax); const int c = (ay <= o->SY[z]) - (by <= o->SY[z]); v[z] += ((c > 0) & (g > 0)) - ((c < 0) & (g < 0)); }
    }
    if (o->par[i]) for (int z = 0; z < 64; z++) b[z] = !(v[z] & 1); else for (int z = 0; z < 64; z++) b[z] = v[z] == 0;
    return bits(b);
}

// ---- de teselas grandes a pequeñas
static int apunta(Obra *o, Cruzan *l, int t, int i, float a, float b, float c) {
    if (l->n == l->cap) {
        const size_t k = (size_t)l->cap * 2 + 1024; void **v[5] = {(void **)&l->a, (void **)&l->b, (void **)&l->c, (void **)&l->i, (void **)&l->t};
        for (int j = 0; j < 5; j++) { void *p = realloc(*v[j], k * 4); if (!p) { atomic_store(&o->mal, 1); return 0; } *v[j] = p; }
        l->cap = (int)k;
    }
    const int n = l->n++; l->a[n] = a; l->b[n] = b; l->c[n] = c; l->i[n] = i; l->t[n] = t; return 1;
}
// 0 si ya no hace falta mirar más: la tesela entera queda fuera (o no hay memoria).
EN_LINEA int uno(Obra *o, Cruzan *l, int i, float px, float py, float h) {
    float s[3] = {0, 0, 0}; const int t = clasifica(o, i, px, py, h, s); if (t == DENTRO) return 1;
    if (t == FUERA) { apunta(o, l, PLANO, i, 0, 0, -1e9f); return 0; }
    return apunta(o, l, t, i, s[0], s[1], s[2]);
}
static void primera(Obra *o, Cruzan *l, float px, float py, float h) {
    const Circulos *c = &o->c; l->n = 0;
    for (int u = 0; u < o->g2.n; u++) {
        if (lejos(px - o->g2.x[u], py - o->g2.y[u]) + h <= o->g2.r[u]) continue;
        for (int w = u * A; w < (u + 1) * A && w < o->g1.n; w++) {
            if (lejos(px - o->g1.x[w], py - o->g1.y[w]) + h <= o->g1.r[w]) continue;
            for (int i = w * A; i < (w + 1) * A && i < c->n; i++) {
                const float d = lejos(px - c->x[i], py - c->y[i]); if (d + h <= c->r[i]) continue;
                if (d - h > o->R[i]) { apunta(o, l, PLANO, i, 0, 0, -1e9f); return; }
                if (o->cad[i].n) { if (!uno(o, l, i, px, py, h)) return; } else if (!apunta(o, l, CIRCULO, i, c->x[i], c->y[i], c->r[i])) return;
            }
        }
    }
}
EN_LINEA void margenes(const Cruzan *l, int s, int m, float px, float py, float *restrict e) {   // cuánto se mete el centro en cada recorte
    const float *restrict a = l->a + s, *restrict b = l->b + s, *restrict c = l->c + s; const int32_t *restrict t = l->t + s;
    for (int i = 0; i < m; i++) { const float dx = px - a[i], dy = py - b[i], p = c[i] - lejos(dx, dy), q = c[i] - (a[i] * px + b[i] * py); e[i] = t[i] == CIRCULO ? p : q; }
}
static void hereda_de(Obra *o, const Cruzan *l, Cruzan *r, float px, float py, float h) {
    r->n = 0; float e[32];
    for (int s = 0; s < l->n; s += 32) {
        const int m = imin(l->n - s, 32); margenes(l, s, m, px, py, e);
        for (int i = 0; i < m; i++) {
            const int k = s + i;
            if (l->t[k] == ESQUINA) { if (!uno(o, r, l->i[k], px, py, h)) return; continue; }
            if (e[i] >= h) continue;
            if (e[i] <= -h) { apunta(o, r, PLANO, l->i[k], 0, 0, -1e9f); return; }
            if (!apunta(o, r, l->t[k], l->i[k], l->a[k], l->b[k], l->c[k])) return;
        }
    }
}
static void pixel(const Obra *o, float px, float py, const Cruzan *l, float *sal) {
    uint64_t viva = ~UINT64_C(0); float q[4] = {0}, nx = 9, ny = 9, u[64], e[32], techo = 1e9f;   // techo: ninguna muestra viva tiene u mayor
    for (int s = 0; s < l->n && viva; s += 32) {
        const int m = imin(l->n - s, 32); margenes(l, s, m, px, py, e);
        for (int i = 0; i < m && viva; i++) {
            const int k = s + i, r = l->i[k]; int t = l->t[k]; float a = l->a[k], b = l->b[k], v = e[i]; uint64_t mueren = viva;
            if (t == ESQUINA) { float p[3]; t = clasifica(o, r, px, py, MEDIA, p); if (t == DENTRO) continue; if (t == FUERA) v = -MEDIA; else if (t == PLANO) { a = p[0]; b = p[1]; v = p[2] - (a * px + b * py); } }
            if (t == ESQUINA) mueren &= muestras(o, r, px, py);
            else {
                if (v >= MEDIA) continue;
                if (v > -MEDIA && t == CIRCULO && l->c[k] < 8) {    // tan pequeño, su borde no es una recta en el píxel
                    const float dx = px - a, dy = py - b, r2 = l->c[k] * l->c[k]; float d[64]; for (int z = 0; z < 64; z++) d[z] = (dx + o->SX[z]) * (dx + o->SX[z]) + (dy + o->SY[z]) * (dy + o->SY[z]);
                    mueren &= fuera(d, r2);
                } else if (v > -MEDIA) {
                    if (t == CIRCULO) { const float iv = 1 / (l->c[k] - v); a = (px - a) * iv; b = (py - b) * iv; }
                    if (fabsf(a - nx) + fabsf(b - ny) > 0.004f) { nx = a; ny = b; techo = 1e9f; for (int z = 0; z < 64; z++) u[z] = nx * o->SX[z] + ny * o->SY[z]; }
                    if (v >= techo) continue;             // con la misma normal ya se cortó más adentro
                    mueren &= fuera(u, v); techo = v;
                }
            }
            if (!mueren) continue;
            viva &= ~mueren; const float *c = o->color[r], w = (float)__builtin_popcountll(mueren); for (int z = 0; z < 4; z++) q[z] += w * c[z];
        }
    }
    const float w = (float)__builtin_popcountll(viva); for (int z = 0; z < 4; z++) sal[z] = (q[z] + w * o->color[o->c.n][z]) * (1 / 64.f);
}
static void baja(Obra *o, Taller *t, int nivel, int x0, int y0) {
    Capa *c = o->cp; const int lado = LADO[nivel], x1 = imin(x0 + lado, c->x0 + c->w), y1 = imin(y0 + lado, c->y0 + c->h);
    if (nivel == NIVELES - 1) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) pixel(o, (float)x + .5f, (float)y + .5f, &t->l[nivel], c->p + ((size_t)(y - c->y0) * (size_t)c->w + (size_t)(x - c->x0)) * 4); return; }
    const int k = LADO[nivel + 1]; const float m = (float)k * .5f;
    for (int y = y0; y < y1; y += k) for (int x = x0; x < x1; x += k) { hereda_de(o, &t->l[nivel], &t->l[nivel + 1], (float)x + m, (float)y + m, (float)k * MEDIA); baja(o, t, nivel + 1, x, y); }
}
static void tesela(void *v, int i, int hilo) {
    Obra *o = v; Taller *t = &o->t[hilo]; const int T = LADO[0], nx = (o->cp->w + T - 1) / T, x0 = o->cp->x0 + i % nx * T, y0 = o->cp->y0 + i / nx * T; if (atomic_load_explicit(&o->mal, memory_order_relaxed)) return;
    primera(o, &t->l[0], (float)x0 + (float)T * .5f, (float)y0 + (float)T * .5f, (float)T * MEDIA); baja(o, t, 0, x0, y0);
}

// ---- la cadena
enum { TANDA = 512 };
static void prepara(void *v, int k, int hilo) {           // el círculo de dentro y el de fuera de cada recorte
    Obra *o = v; (void)hilo;
    for (int i = k * TANDA; i < imin(o->c.n, k * TANDA + TANDA); i++) {
        const Geo *g = &o->L->c.v[o->cad[i].id].g; const int n = o->cad[i].n; o->par[i] = g->tipo == G_PARIMPAR;
        if (!n) { o->c.x[i] = (float)g->cx; o->c.y[i] = (float)g->cy; o->c.r[i] = o->R[i] = (float)g->r; continue; }
        float *x = o->vx + o->de[i], *y = o->vy + o->de[i], d[LADOS]; const int m = (int)(o->de[i + 1] - o->de[i]) - 1; double sx = 0, sy = 0; float r = 0, R = 0;
        contorno(g, x, y); for (int j = n; j <= m; j++) { x[j] = x[0]; y[j] = y[0]; }
        for (int j = 0; j < n; j++) { sx += x[j]; sy += y[j]; }
        const float cx = (float)(sx / n), cy = (float)(sy / n); for (int j = 0; j < n; j++) R = fmax2(R, lejos(x[j] - cx, y[j] - cy));
        a_lados(x, y, m, cx, cy, d); r = d[0]; for (int j = 1; j < m; j++) r = fmin2(r, d[j]);
        o->c.x[i] = cx; o->c.y[i] = cy; o->R[i] = R + HOLGURA; o->c.r[i] = dentro(o, i, vueltas(x, y, m, cx, cy, -1, 0)) ? sqrtf(r) - HOLGURA : -1e9f;   // el centro puede quedar fuera: entonces no hay círculo de dentro
    }
}
static int llena(const Lista *L, const Dib *d) {
    const Geo *g = geo_de(L, d); if (d->alfa < 1 || d->modo || d->pint >= 0 || d->masc >= 0 || g->factor < 1) return 0;
    if (g->tipo == G_TODO) return 1;
    const Caja *c = cajas_de(g); return g->tipo == G_CAJAS && g->n == 1 && c->x0 <= 0 && c->y0 <= 0 && c->x1 >= (float)L->w && c->y1 >= (float)L->h && c->dens >= 1;
}
static size_t una(Motor *M, Lista *L, size_t a, size_t b, const Eslabon *cad, int n) {
    Obra o = {.c = hueco(M, n), .g1 = hueco(M, (n + A - 1) / A), .g2 = hueco(M, (n + A * A - 1) / (A * A)), .L = L, .cad = cad}; o.color = pide0(&M->M, (size_t)(n + 1) * 16);
    o.R = pide(&M->M, (size_t)n * 4); o.par = pide(&M->M, (size_t)n); o.de = pide(&M->M, (size_t)(n + 1) * 4);
    uint32_t nv = 0; int rectas = 0; for (int i = 0; i < n; i++) { o.de[i] = nv; rectas += cad[i].n > 0; nv += cad[i].n ? (uint32_t)(cad[i].n + 7) / 8 * 8 + 1 : 0; }
    o.de[n] = nv; o.vx = pide(&M->M, ((size_t)nv + 16) * 4); o.vy = pide(&M->M, ((size_t)nv + 16) * 4); reparte((n + TANDA - 1) / TANDA, prepara, &o);
    size_t j = a; float v[4] = {0};                       // lo pintado antes del primer recorte de la cadena no entra aquí
    for (int i = 0; i < n; i++) { memcpy(o.color[i], v, 16); for (; j < b && L->d.v[j].clip == cad[i].id; j++) { memcpy(v, L->d.v[j].rgb, 12); v[3] = 1; } }
    memcpy(o.color[n], v, 16);
    for (int k = 0; k < 64; k++) { const int p = k % 8, q = k / 8; o.SX[k] = ((float)p + ((float)q + .5f) / 8) / 8 - .5f; o.SY[k] = ((float)q + ((float)(p * 5 % 8) + .5f) / 8) / 8 - .5f; }
    for (int i = 0; i < o.g1.n; i++) agrupa(&o.c, i * A, imin(n - i * A, A), &o.g1, i);
    for (int i = 0; i < o.g2.n; i++) agrupa(&o.c, i * A * A, imin(n - i * A * A, A * A), &o.g2, i);
    // Fuera del primer recorte no hay nada (Vueltas.lejos_ok): la capa no pasa de su caja.
    const float X = o.c.x[0], Y = o.c.y[0], R = o.R[0] + 1; const int x0 = entero(floorf(X - R), 0, L->w), y0 = entero(floorf(Y - R), 0, L->h), x1 = entero(ceilf(X + R), 0, L->w), y1 = entero(ceilf(Y + R), 0, L->h);
    Capa cp = {x0, y0, x1 - x0, y1 - y0, NULL}; const size_t nb = (size_t)cp.w * (size_t)cp.h * 16; cp.p = pide(&M->M, nb + 16); o.cp = &cp; const int nh = hilos_cuantos(), T = LADO[0];
    o.t = pide0(&M->M, (size_t)nh * sizeof *o.t + LINEA_CACHE); o.t = (Taller *)(((uintptr_t)o.t + LINEA_CACHE - 1) & ~(uintptr_t)(LINEA_CACHE - 1));
    reparte(((cp.w + T - 1) / T) * ((cp.h + T - 1) / T), tesela, &o);
    for (int h = 0; h < nh; h++) for (int k = 0; k < NIVELES; k++) { Cruzan *l = &o.t[h].l[k]; free(l->a); free(l->b); free(l->c); free(l->i); free(l->t); }
    if (atomic_load(&o.mal)) falla(&M->M, "sin memoria para los recortes");
    EMPUJA(&M->M, L->p) = (Pintura){.tipo = P_CAPA, .capa = cp}; EMPUJA(&M->M, L->g) = (Geo){.tipo = G_TODO, .factor = 1};
    L->d.v[a] = (Dib){.geo = (uint32_t)L->g.n - 1, .clip = L->c.v[cad[0].id].padre, .pint = (int32_t)L->p.n - 1, .masc = -1, .alfa = 1};
    EMPUJA(&M->M, L->g) = (Geo){.tipo = G_CAJAS, .n = 1, .factor = 1};
    for (size_t i = a + 1; i < b; i++) L->d.v[i] = (Dib){.geo = (uint32_t)L->g.n - 1, .clip = -1, .pint = -1, .masc = -1, .alfa = 1};
    cronica("recortes: %d seguidos (%d de rectas), %zu rellenos", n, rectas, b - a);
    return nb;
}
// ¿Sabe la ruta con este recorte? Sus lados en `n`, o 0 si es un círculo.
static int vale(const Recorte *r, int32_t *n) {
    const Geo *g = &r->g; float x[LADOS], y[LADOS]; *n = 0; if (r->suma || g->factor < 1) return 0;
    if (g->tipo == G_CIRCULO) return fabs(g->cx) <= LEJOS && fabs(g->cy) <= LEJOS && g->r <= LEJOS;
    return (*n = contorno(g, x, y)) > 0;
}
void ruta_recortes(Motor *M, Lista *L) {
    if (L->c.n < MINIMO || L->w > LEJOS || L->h > LEJOS) return;
    VEC(Eslabon) cad = {0}; int32_t n; size_t capas = 0;       // lo que ocupan: con miles de cadenas cortas sería más que el camino normal
    for (size_t a = 0; a < L->d.n && capas < CAPAS;) {
        const Dib *d = &L->d.v[a]; if (d->clip < 0 || !llena(L, d) || !vale(&L->c.v[d->clip], &n)) { a++; continue; }
        // La cadena crece mientras cada relleno use el recorte del anterior o uno que cuelgue de él. Un `q Q` sin nada dentro no deja rastro en la lista.
        size_t b = a + 1; cad.n = 0; EMPUJA(&M->M, cad) = (Eslabon){d->clip, n};
        for (; b < L->d.n && cad.n < 1u << 24 && llena(L, &L->d.v[b]); b++) {
            const int32_t antes = L->d.v[b - 1].clip, c = L->d.v[b].clip; if (c == antes) continue;
            Eslabon nuevos[16]; int k = 0; int32_t q = c; while (q >= 0 && q != antes && k < 16 && vale(&L->c.v[q], &n)) { nuevos[k++] = (Eslabon){q, n}; q = L->c.v[q].padre; }
            if (q != antes || !k) break;
            while (k) EMPUJA(&M->M, cad) = nuevos[--k];
        }
        if (cad.n >= MINIMO) capas += una(M, L, a, b, cad.v, (int)cad.n);
        a = b;
    }
}
