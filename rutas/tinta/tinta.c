// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `tinta`: un trazo fino de muchísimos subcaminos, sin guardar sus lados. Cada pieza suma su área en una rejilla de enteros, la del hilo
// que la saca, y al final se suman las rejillas: con enteros, el reparto y el orden no cambian ni un bit (Tinta.reparto_ok).
#include "../../motor/motor.h"
#include "../vuelo/vuelo.h"

enum { MAX_PIEZAS = 1 << 30 };                            // con más, la suma podría no caber en 63 bits (Tinta.cabe_ok)
static const double UNO = 4294967296.0, LEJOS = 1e38;     // la unidad es 2^-32; más allá de LEJOS, un float ya sería infinito

EN_LINEA uint64_t fijo(double v) { return v > -2 && v < 2 ? (uint64_t)(int64_t)(v * UNO) : 0; }   // NaN -> 0
EN_LINEA uint64_t *fila(Plano *P, int y) {                // cada fila se pone a cero cuando hace falta
    uint64_t *f = P->d + (size_t)y * (size_t)(P->w + 2);
    if (RARO(!P->viva[y])) { memset(f, 0, (size_t)(P->w + 2) * sizeof *f); P->viva[y] = 1; }
    return f;
}
// Área a la derecha de un lado, en diferencias por fila. La misma cuenta que area() en pinta.c, en double y a la rejilla.
static void lado(Plano *P, double x0, double y0, double x1, double y1, double sg) {
    if (y0 == y1) return;
    if (y0 > y1) { double t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; sg = -sg; }
    const double h = P->h, w = P->w; if (y1 <= 0 || y0 >= h) return;
    const double m = (x1 - x0) / (y1 - y0);
    if (y0 < 0) { x0 -= y0 * m; y0 = 0; }
    if (y1 > h) { x1 = x0 + (h - y0) * m; y1 = h; }
    double x = x0;
    for (int y = (int)y0; y < P->h && y < y1; y++) {
        const double ya = dmax(y0, y), yb = dmin(y1, y + 1), dy = yb - ya, xn = y + 1 >= y1 ? x1 : x0 + (yb - y0) * m; double a = dmin(x, xn), b = dmax(x, xn); x = xn;
        if (!(a < w)) continue;
        uint64_t *d = fila(P, y);
        if (b <= 0) { d[0] += fijo(sg * dy); continue; }
        const double inv = b > a ? dy / (b - a) : 0; double resto = dy;
        if (a < 0) { const double t = -a * inv; d[0] += fijo(sg * t); resto -= t; a = 0; }
        if (b > w) { resto -= (b - w) * inv; b = w; }
        const int i = (int)a, j = imin((int)b, P->w - 1);
        if (i >= j) { const double q = resto * (1 - ((a + b) * 0.5 - i)); d[i] += fijo(sg * q); d[i + 1] += fijo(sg * (resto - q)); continue; }
        double ac = 0, xa = a;                            // la parte de cada columna y lo que deja a la siguiente
        for (int c = i; c <= j; c++) { const double xb = c == j ? b : c + 1, t = (xb - xa) * inv, q = t * (1 - ((xa + xb) * 0.5 - c)); d[c] += fijo(sg * (q + ac)); ac = t - q; xa = xb; }
        d[j + 1] += fijo(sg * ac);
    }
}
EN_LINEA void pon(Plano *P, const Pt *q, int n) {
    double x0 = q[0].x, x1 = x0, y0 = q[0].y, y1 = y0, s = 0;
    for (int i = 1; i < n; i++) { x0 = dmin(x0, q[i].x); x1 = dmax(x1, q[i].x); y0 = dmin(y0, q[i].y); y1 = dmax(y1, q[i].y); }
    for (int i = 0; i < n; i++) { const Pt a = q[i], b = q[i + 1 < n ? i + 1 : 0]; s += (a.x - q[0].x) * (b.y - q[0].y) - (b.x - q[0].x) * (a.y - q[0].y); }
    if (RARO(!(s - s == 0 && x0 > -LEJOS && y0 > -LEJOS && x1 < LEJOS && y1 < LEJOS) || ++P->n > MAX_PIEZAS)) { P->mal = 1; return; }   // un NaN en cualquier punto llega a s
    if (x1 <= 0 || y1 <= 0 || x0 >= P->w || y0 >= P->h) return;
    if (x0 >= 0 && y0 >= 0) {                             // entera en un píxel: solo cuenta su área
        const int x = (int)x0, y = (int)y0; if (x1 <= x + 1 && y1 <= y + 1) { const uint64_t a = fijo(fabs(s) * 0.5); uint64_t *d = fila(P, y); d[x] += a; d[x + 1] -= a; return; }
    }
    const double sg = s < 0 ? 1 : -1;                     // que la tinta sume siempre en positivo, como arriba: con s > 0, el lado izquierdo baja
    for (int i = 0; i < n; i++) { const Pt a = q[i], b = q[i + 1 < n ? i + 1 : 0]; lado(P, a.x, a.y, b.x, b.y, sg); }
}
void tinta_pieza(Plano *P, const Pt *q, int n) { pon(P, q, n); }
// Un rectángulo recto, por filas y sin pasar por sus lados. sg = -1 lo quita.
static void caja(Plano *P, double x0, double y0, double x1, double y1, double sg) {
    x0 = dmax(x0, 0); y0 = dmax(y0, 0); x1 = dmin(x1, P->w); y1 = dmin(y1, P->h); if (!(x1 > x0) || !(y1 > y0)) return;
    const int i = (int)x0, j = imin((int)x1, P->w - 1); const double fa = x0 - i, fb = x1 - j;
    for (int y = (int)y0; y < y1; y++) {
        const double v = sg * (dmin(y1, y + 1) - dmax(y0, y)); uint64_t *d = fila(P, y);
        if (i == j) { const uint64_t a = fijo(v * (x1 - x0)); d[i] += a; d[i + 1] -= a; continue; }
        const uint64_t t = fijo(v), a = fijo(v * (1 - fa)), b = fijo(v * (1 - fb)); d[i] += a; d[i + 1] += t - a; d[j] -= b; d[j + 1] -= t - b;
    }
}
void tinta_marco(Plano *P, const double R[4], double hx, double hy) {
    const double X0 = R[0] - hx, X1 = R[2] + hx, Y0 = R[1] - hy, Y1 = R[3] + hy, x0 = R[0] + hx, x1 = R[2] - hx, y0 = R[1] + hy, y1 = R[3] - hy;
    if (RARO(!(X0 > -LEJOS && Y0 > -LEJOS && X1 < LEJOS && Y1 < LEJOS) || (P->n += 2) > MAX_PIEZAS)) { P->mal = 1; return; }
    const int hueco = x0 < x1 && y0 < y1;
    if (X0 >= 0 && Y0 >= 0 && X1 < P->w && Y1 < P->h) {
        const int x = (int)X0, y = (int)Y0; if (X1 <= x + 1 && Y1 <= y + 1) { const uint64_t a = fijo((X1 - X0) * (Y1 - Y0) - (hueco ? (x1 - x0) * (y1 - y0) : 0)); uint64_t *d = fila(P, y); d[x] += a; d[x + 1] -= a; return; }
    }
    caja(P, X0, Y0, X1, Y1, 1); if (hueco) caja(P, x0, y0, x1, y1, -1);
}
int tinta_cerrado(Plano *P, const Pt *q, size_t n, Mat m, Mat inv, double hw) {
    int hay = 0;
    for (size_t i = 0; i < n; i++) {
        const Pt a = q[i], b = q[i + 1 < n ? i + 1 : 0]; const double dx = b.x - a.x, dy = b.y - a.y, ux = inv.a * dx + inv.c * dy, uy = inv.b * dx + inv.d * dy, l = sqrt(ux * ux + uy * uy);
        if (!(l > 0)) { if (l != l) P->mal = 1; continue; }
        const double k = hw / l, ox = (m.c * ux - m.a * uy) * k, oy = (m.d * ux - m.b * uy) * k; hay = 1;
        pon(P, (Pt[]){{a.x + ox, a.y + oy}, {b.x + ox, b.y + oy}, {b.x - ox, b.y - oy}, {a.x - ox, a.y - oy}}, 4);
    }
    return hay;
}
// Que lo guardado no pase de lo que ocuparían los lados (256 bytes por subcamino) ni la rejilla de cada hilo de 32 MB.
int tinta_cabe(const Lista *L, size_t subs) { const size_t a = (size_t)(L->w + 2) * (size_t)L->h; return subs >= 1u << 15 && a <= 1u << 22 && a <= 64 * subs; }
void tinta_empieza(Memoria *m, Plano *P, int w, int h) {
    if (!P->d || P->w != w || P->h != h) { P->w = w; P->h = h; P->d = pide(m, (size_t)(w + 2) * (size_t)h * sizeof *P->d); P->viva = pide(m, (size_t)h); }
    memset(P->viva, 0, (size_t)h); P->n = 0; P->mal = 0; P->ma = NULL;
}
typedef struct { const Plano *p; int n, y0, y1, w; float *cob; const Malla *const *ma; int nma; double g; uint64_t *suma; } Junta;
enum { FILAS = TESELA };
static void junta(void *v, int i, int hilo) {
    const Junta *J = v; const int tw = (J->w + FILAS - 1) / FILAS; const size_t th = (size_t)tw * FILAS * FILAS; uint64_t *H = NULL;
    for (int k = 0; k < J->nma; k++) for (int x = 0; x < tw; x++) {
        const uint64_t *t = J->ma[k]->t[i * tw + x]; if (!t) continue;
        if (!H) { H = J->suma + (size_t)hilo * th; memset(H, 0, th * sizeof *H); }
        for (int y = 0; y < FILAS; y++) { uint64_t *d = H + y * tw * FILAS + x * FILAS; for (int c = 0; c < FILAS; c++) d[c] += t[y * FILAS + c]; }
    }
    for (int y = imax(i * FILAS, J->y0), e = imin(i * FILAS + FILAS, J->y1); y < e; y++) {
        uint64_t *s = NULL; float *c = J->cob + (size_t)(y - J->y0) * (size_t)J->w; const size_t f = (size_t)y * (size_t)(J->w + 2);
        for (int k = 0; k < J->n; k++) { const Plano *p = &J->p[k]; if (!p->d || !p->viva[y]) continue; if (!s) { s = p->d + f; continue; } const uint64_t *o = p->d + f; for (int x = 0; x < J->w; x++) s[x] += o[x]; }
        if (H) {                                          // las dos sumas, exactas; el grosor se aplica aquí, una vez por píxel
            const uint64_t *z = H + (y - i * FILAS) * tw * FILAS; uint64_t a = 0;
            for (int x = 0; x < J->w; x++) { if (s) a += s[x]; const float t = (float)((double)(int64_t)a / UNO + (double)(int64_t)z[x] * J->g); c[x] = t < 2e-5f ? 0 : t > 1 - 2e-5f ? 1 : t; }
            continue;
        }
        if (!s) { memset(c, 0, (size_t)J->w * sizeof *c); continue; }
        uint64_t a = 0;
        for (int x = 0; x < J->w; x++) { a += s[x]; const float t = (float)((double)(int64_t)a / UNO); c[x] = t < 2e-5f ? 0 : t > 1 - 2e-5f ? 1 : t; }   // sin los restos, como redondo() en pinta.c
    }
}
int tinta_acaba(Memoria *m, const Plano *p, int n, const Malla *const *ma, int nma, double grosor, int w, int h, Geo *g) {
    Junta J = {.p = p, .n = n, .y0 = h, .w = w, .ma = ma, .nma = nma, .g = grosor / HEBRA_UNO, .suma = nma ? pide(m, (size_t)hilos_cuantos() * (size_t)((w + FILAS - 1) / FILAS) * FILAS * FILAS * sizeof(uint64_t)) : NULL}; size_t tot = 0, lados = 0; int mal = 0;
    for (int k = 0; k < n; k++) if (p[k].d) { mal |= p[k].mal; tot += p[k].n; for (int y = 0; y < h; y++) if (p[k].viva[y]) { J.y0 = imin(J.y0, y); J.y1 = imax(J.y1, y + 1); } }
    for (int k = 0; k < nma; k++) { mal |= ma[k]->mal; lados += ma[k]->lados; const int tw = ma[k]->tw; for (int t = 0; t < tw * ((h + FILAS - 1) / FILAS); t++) if (ma[k]->t[t]) { J.y0 = imin(J.y0, t / tw * FILAS); J.y1 = imax(J.y1, imin(h, t / tw * FILAS + FILAS)); } }
    if (mal || tot > MAX_PIEZAS || lados > (size_t)1 << 31) return -1;
    if (J.y0 >= J.y1) return 0;
    J.cob = pide(m, (size_t)(J.y1 - J.y0) * (size_t)w * sizeof(float)); reparte((h + FILAS - 1) / FILAS, junta, &J);
    *g = (Geo){.tipo = G_COB, .factor = 1, .n = 1, .cob = J.cob, .cw = w, .x0 = 0, .y0 = (float)J.y0, .x1 = (float)w, .y1 = (float)J.y1};
    cronica("tinta: %zu piezas, filas %d a %d", tot, J.y0, J.y1); return 1;
}
