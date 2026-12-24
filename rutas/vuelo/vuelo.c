// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `vuelo`: lo que ocupa casi todo el texto de una página enorme se convierte en dibujo en el mismo hilo que lo infla y lo lee, y sus órdenes
// se tiran. En su sitio queda una orden que dice qué se hizo y con qué matriz: quien interpreta comprueba que la matriz era esa. Si no lo era, la
// página se vuelve a leer entera sin esto. Todo lo que no se reconoce se queda como estaba.
//
// Motas: rellenos de un subcamino que caben en 2x2 píxeles, con su color puesto en el mismo segmento.
#include "vuelo.h"

EN_LINEA double positivo(double a, double b, double dy) {   // integral de max(0, d) en un lado de altura dy donde d va de a a b
    if (a >= 0 && b >= 0) return (a + b) * 0.5 * dy;
    if (a <= 0 && b <= 0) return 0;
    const double p = a > b ? a : b, n = a > b ? b : a; return p * p / (p - n) * 0.5 * dy;
}
EN_LINEA void suma_lado(double s[4], double X, double Y, double xa, double ya, double xb, double yb) {   // X, Y: las rayas entre los cuatro píxeles
    for (;;) {
        const int f = ya >= Y && yb >= Y; double xc = xb, yc = yb;
        if ((ya < Y && yb > Y) || (ya > Y && yb < Y)) { yc = Y; xc = xa + (xb - xa) * ((Y - ya) / (yb - ya)); }
        const int g = f || (ya >= Y && yc >= Y); const double dy = yc - ya;
        s[2 * g] += positivo(X - xa, X - xc, dy); s[2 * g + 1] += (X + 1 - (xa + xc) * 0.5) * dy;
        if (yc == yb) return;
        xa = xc; ya = yc;
    }
}
enum { VERT = 48 };
int mota_de(const uint8_t *c, size_t nc, const Pt *p, int w, int h, Mota *o) {
    if (nc < 3 || nc > 24 || c[0] != 'm') return 0;       // un solo `m`: los demás no pasan del bucle
    if (c[nc - 1] == 'h') nc--;
    Pt q[VERT + 1]; int n = 1, rectos = 0; q[0] = p[0]; const Pt *a = p, *t = p + 1;
    for (size_t i = 1; i < nc; i++) {
        if (c[i] == 'l') { if (n >= VERT) return 0; rectos++; q[n++] = *t; a = t++; continue; }
        if (c[i] != 'c') return 0;
        const Pt b = t[0], e = t[1], d = t[2]; const double ux = a->x - 2 * b.x + e.x, uy = a->y - 2 * b.y + e.y, vx = b.x - 2 * e.x + d.x, vy = b.y - 2 * e.y + d.y;
        const double k2 = dmax(ux * ux + uy * uy, vx * vx + vy * vy); if (!(k2 < 16)) return 0;
        int k = 1; while ((double)k * k * k * k * (0.0016) < k2) k++;   // los mismos pasos que curva(): k >= sqrt(0,75 d / 0,03)
        if (n + k > VERT) return 0;
        for (int j = 1; j < k; j++) { const double T = (double)j / k, u = 1 - T, A = u * u * u, B = 3 * u * u * T, C = 3 * u * T * T, D = T * T * T; q[n++] = (Pt){A * a->x + B * b.x + C * e.x + D * d.x, A * a->y + B * b.y + C * e.y + D * d.y}; }
        q[n++] = d; a = t + 2; t += 3;
    }
    if (!rectos) return 0;                                // solo curvas: puede ser un círculo, que tiene su camino
    while (n > 1 && q[n - 1].x == q[0].x && q[n - 1].y == q[0].y) n--;
    if (n < 3) return 0;
    q[n] = q[0]; double x0 = q[0].x, x1 = x0, y0 = q[0].y, y1 = y0, sx = 0, sy = 0; int torcido = 0;
    for (int i = 0; i < n; i++) { x0 = dmin(x0, q[i].x); x1 = dmax(x1, q[i].x); y0 = dmin(y0, q[i].y); y1 = dmax(y1, q[i].y); sx += q[i].x; sy += q[i].y; torcido |= fabs(q[i + 1].x - q[i].x) > 1e-6 && fabs(q[i + 1].y - q[i].y) > 1e-6; }
    if (!torcido || !(x0 >= 0 && y0 >= 0 && x1 <= w && y1 <= h) || !isfinite(sx + sy)) return 0;   // un rectángulo recto tiene su camino
    const int x = (int)x0, y = (int)y0; if (x1 > x + 2 || y1 > y + 2) return 0;
    // En estrella desde su centro y con una sola vuelta: ningún punto queda rodeado dos veces, así que las áreas con signo son la cobertura.
    const double cx = sx / n, cy = sy / n; int mas = 0, menos = 0, sube = 0, baja = 0;
    for (int i = 0; i < n; i++) {
        const double ax = q[i].x - cx, ay = q[i].y - cy, bx = q[i + 1].x - cx, by = q[i + 1].y - cy, k = ax * by - bx * ay;
        if (k > 0) mas = 1; else if (k < 0) menos = 1; else if (ax != bx || ay != by) return 0;
        sube += ay < 0 && by >= 0; baja += ay >= 0 && by < 0;
    }
    if (mas == menos || sube != 1 || baja != 1) return 0;
    double s[4] = {0}; const double sg = mas ? -1 : 1;
    for (int i = 0; i < n; i++) suma_lado(s, x + 1, y + 1, q[i].x, q[i].y, q[i + 1].x, q[i + 1].y);
    o->x = (int16_t)x; o->y = (int16_t)y; o->w = (uint8_t)(x + 1 < w ? 2 : 1); o->h = (uint8_t)(y + 1 < h ? 2 : 1); o->pad = 0;
    for (int f = 0; f < 2; f++) for (int k = 0; k < 2; k++) {
        const float v = (float)(sg * (k ? s[2 * f + 1] - s[2 * f] : s[2 * f])); o->c[2 * f + k] = v < 2e-5f ? 0 : v > 1 - 2e-5f ? 1 : v;   // como redondo() en pinta.c
    }
    return 1;
}

// ---- el cocinero de cada hilo: va detrás del lector y encoge lo que acaba de sacar
enum { ORDENES = 24, PUNTOS = 64, PILA = 32 };
enum { NO_HAY, SIRVE, NO_SIRVE };                         // el path a medias
typedef struct { int n; float c[3]; } Color;              // el de relleno. n: componentes (1 gris, 3 rgb); 0, no se sabe
typedef struct {
    _Alignas(LINEA_CACHE) Mat m, pm[PILA]; Color k, pk[PILA]; int np_, perdido;   // m: la matriz supuesta; perdido: más `q` de los que caben
    size_t lo, ln;                                        // hasta aquí está mirado y encogido
    int path; uint8_t c[ORDENES]; Pt p[PUNTOS]; size_t nc, np, po, pn;   // po, pn: dónde empieza en el tramo
    int racha; size_t ro, rn, rm;                         // racha: detrás del último O_MOTAS solo hay órdenes de color de relleno. ro, rn: justo detrás de él; rm: su primer número
} Cocinero;
struct Vuelo { Mat m; int w, h; Cocinero *k; };

static Color espacio(const Tramo *r, const double *v) {   // el operando de `cs`
    const uint8_t *p = r->texto + (size_t)v[0], *f = r->texto + (size_t)v[1]; while (f > p && es_blanco(f[-1])) f--;
    return (Color){f - p == 10 && !memcmp(p, "/DeviceRGB", 10) ? 3 : f - p == 11 && !memcmp(p, "/DeviceGray", 11) ? 1 : 0, {0, 0, 0}};
}
static void cuece(void *ctx, Tramo *r, int nuevo, int hilo) {
    const Vuelo *V = ctx; Cocinero *C = &V->k[hilo];
    if (nuevo) { C->lo = C->ln = 0; C->racha = 0; if (C->path) C->path = NO_SIRVE; }
    if (nuevo > 1) { C->m = V->m; C->np_ = C->perdido = 0; C->k.n = 0; C->path = NO_SIRVE; }   // no se sabe qué había a medias
    const size_t fin = r->no; Orden *const o = r->o; double *const num = r->num; size_t io = C->lo, in = C->ln, so = io, sn = in;
    int path = C->path; size_t nc = C->nc, np = C->np; Mat m = C->m; Pt a = np ? C->p[np - 1] : (Pt){0, 0};
    #define PT(d, u, v_) aplica(&m, (u), (v_), &(d).x, &(d).y)
    #define SI(b) if (RARO(!(b))) { path = NO_SIRVE; break; }
    for (; io < fin; io++) {
        const Orden x = o[io]; const double *v = num + in; const size_t nv = x.op == O_PUNTOS ? 0 : x.n;
        if (x.op != O_NADA && x.op <= O_re) {
            if (path == NO_HAY) { path = SIRVE; nc = np = 0; C->po = so; C->pn = sn; }
            if (path == SIRVE) {
                Pt *const q = C->p + np;
                if (nc >= ORDENES || np + 4 > PUNTOS || x.txt || (!nc && x.op != O_m)) path = NO_SIRVE;
                else switch (x.op) {
                case O_m: SI(nv == 2 && !nc) PT(q[0], v[0], v[1]); np++; C->c[nc++] = 'm'; a = q[0]; break;
                case O_l: SI(nv == 2) PT(q[0], v[0], v[1]); np++; C->c[nc++] = 'l'; a = q[0]; break;
                case O_c: SI(nv == 6) PT(q[0], v[0], v[1]); PT(q[1], v[2], v[3]); PT(q[2], v[4], v[5]); np += 3; C->c[nc++] = 'c'; a = q[2]; break;
                case O_v: SI(nv == 4) q[0] = a; PT(q[1], v[0], v[1]); PT(q[2], v[2], v[3]); np += 3; C->c[nc++] = 'c'; a = q[2]; break;
                case O_y: SI(nv == 4) PT(q[0], v[0], v[1]); PT(q[1], v[2], v[3]); q[2] = q[1]; np += 3; C->c[nc++] = 'c'; a = q[2]; break;
                case O_h: SI(!nv && C->c[nc - 1] != 'h') C->c[nc++] = 'h'; break;   // si detrás sigue el path, mota_de() dirá que no
                default: path = NO_SIRVE;                 // la caja de un `re` tiene su camino
                }
            }
        } else if (x.op == O_f || x.op == O_fx) {
            // Sin racha hacen falta 11 números de los que ya se han leído para apuntar la orden y el color; con ella, tres.
            Mota *q = path == SIRVE && !nv && C->k.n && !C->perdido && (C->racha || in - C->pn >= 11) ? sitio_mota(r) : NULL; path = NO_HAY;
            if (q && mota_de(C->c, nc, C->p, V->w, V->h, q)) {
                memcpy(q->rgb, C->k.c, 12); r->nmo++;
                if (C->racha) { so = C->ro; sn = C->rn; num[C->rm + 1]++; }
                else {
                    so = C->po; sn = C->rm = C->pn; num[sn] = (double)(r->nmo - 1); num[sn + 1] = 1; memcpy(num + sn + 2, &m, sizeof m);
                    sn += 8; o[so++] = (Orden){O_MOTAS, 0, 8}; C->racha = 1; C->ro = so; C->rn = sn;
                }
                // Las órdenes de color de entre medias ya no hacen falta: queda el que hay ahora.
                for (int k = 0; k < C->k.n; k++) num[sn++] = C->k.c[k];
                o[so++] = (Orden){C->k.n == 3 ? O_rg : O_g, 0, (uint32_t)C->k.n}; continue;
            }
            C->racha = 0;
        } else {
            if (path == SIRVE) path = NO_SIRVE;           // algo en medio de un path
            switch (x.op) {
            case O_rg: C->k = x.txt || nv != 3 ? (Color){0} : (Color){3, {acota01((float)v[0]), acota01((float)v[1]), acota01((float)v[2])}}; break;
            case O_g: C->k = x.txt || nv != 1 ? (Color){0} : (Color){1, {acota01((float)v[0]), acota01((float)v[0]), acota01((float)v[0])}}; break;
            case O_cs: C->k = x.txt ? espacio(r, v) : (Color){0}; break;
            case O_sc: case O_scn: if (x.txt || (int)nv != C->k.n) C->k.n = 0; else for (int k = 0; k < 3; k++) C->k.c[k] = acota01((float)v[nv == 1 ? 0 : k]); break;
            case O_q: C->racha = 0; if (C->np_ == PILA) C->perdido = 1; else { C->pm[C->np_] = m; C->pk[C->np_++] = C->k; } break;
            case O_Q: C->racha = 0; if (C->np_) { m = C->pm[--C->np_]; C->k = C->pk[C->np_]; } else { m = V->m; C->k.n = 0; } break;
            case O_cm: C->racha = 0; if (x.txt || nv != 6) C->perdido = 1; else m = por((Mat){v[0], v[1], v[2], v[3], v[4], v[5]}, m); break;
            case O_n: case O_S: case O_s: case O_B: case O_Bx: case O_b: case O_bx: case O_PUNTOS: path = NO_HAY; C->racha = 0; break;
            default: C->racha = 0;
            }
        }
        if (so != io) { o[so] = x; memmove(num + sn, v, nv * sizeof *num); }
        so++; sn += nv; in += nv;
    }
    C->path = path; C->nc = nc; C->np = np; C->m = m; r->no = C->lo = so; r->nn = C->ln = sn;
}

// ---- con qué se empieza
// Los trozos se leen sin saber qué hubo antes. Se supone la matriz que queda tras el principio del contenido; si ahí mismo ya cambia después de
// haber pintado, es que cada dibujo lleva la suya y no conviene.
Vuelo *vuelo_prepara(Motor *M, Mat m, int w, int h) {
    if (!(M->rutas & R_VUELO) || hilos_cuantos() == 1 || w > INT16_MAX || h > INT16_MAX) return NULL;
    Vuelo *V = pide0(&M->M, sizeof *V); *V = (Vuelo){m, w, h, NULL}; const size_t n = (size_t)hilos_cuantos() * sizeof(Cocinero);
    V->k = (Cocinero *)(((uintptr_t)pide0(&M->M, n + LINEA_CACHE) + LINEA_CACHE - 1) & ~(uintptr_t)(LINEA_CACHE - 1)); return V;
}
int vuelo_mira(Vuelo *V, const uint8_t *t, size_t n) {    // detrás de t[n], 32 blancos o ceros
    Lexico l; Mat m = V->m, pm[PILA]; int np = 0, pinta = 0, cambia = 0; lee_contenido(t, n, &l);   // acabará a medias: valen las órdenes que haya
    for (int i = 0; i < l.ntr; i++) {
        const double *v = l.tr[i].num;
        for (size_t k = 0; k < l.tr[i].no; k++) {
            const Orden x = l.tr[i].o[k];
            if (x.op == O_q) { if (np == PILA) { suelta_lexico(&l); return 0; } pm[np++] = m; }
            else if (x.op == O_Q) { if (np) m = pm[--np]; }
            else if (x.op == O_cm && !x.txt && x.n == 6) { m = por((Mat){v[0], v[1], v[2], v[3], v[4], v[5]}, m); cambia += pinta > 1; }
            else pinta += (x.op >= O_f && x.op <= O_bx) || x.op == O_Tj || x.op == O_TJ;
            if (x.op != O_PUNTOS) v += x.n;
        }
    }
    suelta_lexico(&l); V->m = m; return !cambia;
}
Cocina vuelo_cocina(Vuelo *V) { return (Cocina){cuece, V}; }
int vuelo_vale(const Vuelo *V, const Lista *L, Mat m, const double *v) { return V && V->w == L->w && V->h == L->h && !L->celda && !memcmp(v, &m, sizeof m); }
