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

// ---- hebras: el eje de cada lado, sumado como largo por píxel. La tinta de un trazo de grosor w es w por ese largo, así que se
// puede sumar antes de saber w. Que caiga en el píxel del eje y no en el de al lado es lo que limita w: hebra_grosor().
Malla malla_nueva(int w, int h, void *(*pide_)(void *, size_t), void *de) {
    Malla M = {.w = w, .h = h, .tw = (w + TESELA - 1) / TESELA, .pide = pide_, .de = de}; M.t = pide_(de, (size_t)M.tw * (size_t)((h + TESELA - 1) / TESELA) * sizeof *M.t); M.mal = !M.t; return M;
}
int hebra_metrica(Mat m, Metrica *k) {
    Mat i; m.e = m.f = 0; if (!inversa(m, &i)) return 0;
    const double e = fabs(det(m)), l = dmax(hypot(m.a, m.b), hypot(m.c, m.d)); if (!(l * l <= 16 * e)) return 0;   // un píxel no recibe de un lado más de 8, y con 2^31 lados no se llega a 2^63 (Vuelo.cabe_c)
    *k = (Metrica){e * (i.a * i.a + i.b * i.b), 2 * e * (i.a * i.c + i.b * i.d), e * (i.c * i.c + i.d * i.d)}; return isfinite(k->a + k->b + k->c);
}
int hebra_grosor(Mat m, double w) { return w > 0 && w * dmax(hypot(m.a, m.b), hypot(m.c, m.d)) <= 1. / 128; }
EN_LINEA void gota(Malla *M, int x, int y, double v) {
    uint64_t **t = &M->t[(y / TESELA) * M->tw + x / TESELA]; if (RARO(!*t) && !(*t = M->pide(M->de, TESELA * TESELA * sizeof **t))) { M->mal = 1; return; }
    (*t)[(y % TESELA) * TESELA + x % TESELA] += (uint64_t)(int64_t)(v * HEBRA_UNO);
}
static void eje(Malla *M, Pt a, Pt b, double l, int fuera) {
    const double dx = b.x - a.x, dy = b.y - a.y, W = M->w, H = M->h; double t0 = 0, t1 = 1;
    if (fuera) {                                          // lo que cae en el lienzo
        const double p[4] = {-dx, dx, -dy, dy}, q[4] = {a.x, W - a.x, a.y, H - a.y};
        for (int k = 0; k < 4; k++) { if (p[k] == 0) { if (q[k] < 0) return; } else if (p[k] < 0) t0 = dmax(t0, q[k] / p[k]); else t1 = dmin(t1, q[k] / p[k]); }
        if (!(t0 < t1)) return;
    }
    int x = imin(imax((int)(a.x + dx * t0), 0), M->w - 1), y = imin(imax((int)(a.y + dy * t0), 0), M->h - 1);
    if (!fuera && (int)b.x == x && (int)b.y == y) { gota(M, x, y, l); return; }
    const int sx = dx > 0 ? 1 : -1, sy = dy > 0 ? 1 : -1; const double ix = dx != 0 ? 1 / dx : 0, iy = dy != 0 ? 1 / dy : 0;
    double tx = dx != 0 ? (x + (dx > 0) - a.x) * ix : 2, ty = dy != 0 ? (y + (dy > 0) - a.y) * iy : 2;
    while (x >= 0 && y >= 0 && x < M->w && y < M->h) {
        const double t = dmin(dmin(tx, ty), t1); if (t > t0) { gota(M, x, y, (t - t0) * l); t0 = t; }
        if (t >= t1) return;
        if (tx <= ty) { x += sx; tx = (x + (dx > 0) - a.x) * ix; } else { y += sy; ty = (y + (dy > 0) - a.y) * iy; }
    }
}
// Un lado que va justo por la raya entre dos píxeles pinta mitad y mitad: un dibujo en cuadrícula puede tener muchos en la misma, y el error se sumaría.
EN_LINEA int en_raya(double a, double b) { return fabs(a - b) < 1e-6 && fabs(a - rint(a)) < 1e-6; }
static void raya(Malla *M, Pt a, Pt b, double l, int vertical) {
    for (int k = -1; k <= 1; k += 2) { Pt p = a, q = b; if (vertical) p.x = q.x = rint(a.x) + k * 0.5; else p.y = q.y = rint(a.y) + k * 0.5; eje(M, p, q, l / 2, 1); }
}
int hebra_pon(Malla *M, const Pt *q, size_t n, const Metrica *k) {
    double x0 = q[0].x, x1 = x0, y0 = q[0].y, y1 = y0, s = 0;
    for (size_t i = 0; i < n; i++) { x0 = dmin(x0, q[i].x); x1 = dmax(x1, q[i].x); y0 = dmin(y0, q[i].y); y1 = dmax(y1, q[i].y); s += q[i].x + q[i].y; }
    if (!(s - s == 0 && x0 > -1e9 && y0 > -1e9 && x1 < 1e9 && y1 < 1e9) || (x0 == x1 && y0 == y1)) return 0;
    if (x1 < 0 || y1 < 0 || x0 > M->w || y0 > M->h) return 1;
    M->lados += n; const int fuera = x0 < 0 || y0 < 0 || x1 >= M->w || y1 >= M->h;
    for (size_t i = 0; i < n; i++) {
        const Pt a = q[i], b = q[i + 1 < n ? i + 1 : 0]; const double dx = b.x - a.x, dy = b.y - a.y, l2 = k->a * dx * dx + k->b * dx * dy + k->c * dy * dy;
        if (!(l2 > 0)) continue;
        if (RARO(en_raya(a.x, b.x) || en_raya(a.y, b.y))) raya(M, a, b, sqrt(l2), en_raya(a.x, b.x)); else eje(M, a, b, sqrt(l2), fuera);
    }
    return 1;
}

// ---- el cocinero de cada hilo: va detrás del lector y encoge lo que acaba de sacar
enum { ORDENES = 24, PUNTOS = 64, PILA = 32 };
enum { NO_HAY, SIRVE, NO_SIRVE };                         // el path, o el texto, a medias
typedef struct { int n; float c[3]; } Color;              // el de relleno. n: componentes (1 gris, 3 rgb); 0, no se sabe
typedef struct { Mat m; Color k; double w; Letra t; const Fuente *f; double cuerpo; } Estado;   // m y t, supuestos hasta que algo los cambie; w: grosor de trazo, -1 si no se sabe; f: NULL si no se sabe
typedef struct Cocinero {
    _Alignas(LINEA_CACHE) Estado e, pila[PILA]; int np_, perdido;   // perdido: más `q` de los que caben, o algo que no se entiende
    size_t lo, ln; int cola;                              // hasta aquí está mirado y encogido; cola: cuántas órdenes se dejaron sin mirar detrás
    int path, bt, ajeno; uint8_t c[ORDENES]; Pt p[PUNTOS]; size_t nc, np, po, pn;   // po, pn: dónde empieza en el tramo el path, o el BT
    // ajeno: no se ha visto ni un path en este segmento, así que `path` no se sabe. Un BT hace suponer que no lo había: quien ejecuta lo comprueba
    Mat tm, tlm; size_t mo0; uint8_t tf[64]; size_t ntf; Fuente const *uf; double uc;   // mo0: las motas que había antes de este BT; tf, uf, uc: el último Tf que se leyó
    size_t subs; int heb; Metrica mk; struct Vuelo *V; void *viv;   // subs: cerrados seguidos en este path; heb: su sitio en Tramo.he, AUN_NO o NUNCA
    int racha, tcol, tfon; size_t ro, rn; double fv[2];   // racha: detrás del último O_MOTAS solo hay lo que ro.. dice: color de relleno (tcol) y fuente (tfon, con sus operandos en fv)
} Cocinero;
enum { MINIMO = 1024, HEBRAS_TRAMO = 16, VERTICES = 14, RACHAS_TRAMO = 256 };
enum { TOPE_TESELAS = 512 << 20 };
enum { AUN_NO = -1, NUNCA = -2 };

struct Vuelo { Mat m, m0; Letra t; int w, h, nf; struct { char nom[64]; const Fuente *f; } fu[8]; Cocinero *k; _Atomic double vista; atomic_size_t gastado; };   // m, t: con qué se supone que empieza cada trozo; vista: el último grosor que ha visto cualquier hilo. Solo decide qué se intenta, no lo que sale; gastado: en teselas, entre todos

static Color espacio(const Tramo *r, const double *v) {   // el operando de `cs`
    const uint8_t *p = r->texto + (size_t)v[0], *f = r->texto + (size_t)v[1]; while (f > p && es_blanco(f[-1])) f--;
    return (Color){f - p == 10 && !memcmp(p, "/DeviceRGB", 10) ? 3 : f - p == 11 && !memcmp(p, "/DeviceGray", 11) ? 1 : 0, {0, 0, 0}};
}
static int tipo_y_cuerpo(const Vuelo *V, Cocinero *C, const uint8_t *p, const uint8_t *f) {   // `/Nombre 12` de Tf. 0: no se conoce
    const size_t n = (size_t)(f - p); if (n && n == C->ntf && !memcmp(p, C->tf, n)) { C->e.f = C->uf; C->e.cuerpo = C->uc; return 1; }
    const uint8_t *q = p; double v; C->e.f = NULL; if (q >= f || *q++ != '/') return 0;
    while (q < f && !es_blanco(*q) && !es_delim(*q)) q++;
    for (int i = 0; i < V->nf; i++) if (strlen(V->fu[i].nom) == (size_t)(q - p - 1) && !memcmp(V->fu[i].nom, p + 1, (size_t)(q - p - 1))) {
        while (q < f && es_blanco(*q)) q++;
        if (!(q = lee_numero(q, f, &v))) return 0;
        while (q < f && es_blanco(*q)) q++;
        if (q != f) return 0;
        C->e.f = V->fu[i].f; C->e.cuerpo = v; if (n <= sizeof C->tf) { memcpy(C->tf, p, n); C->ntf = n; C->uf = C->e.f; C->uc = v; } return 1;
    }
    return 0;
}
// El operando de Tj o de TJ, a motas. Solo cadenas entre paréntesis sin nada que descifrar.
static int cadenas(const Vuelo *V, Cocinero *C, Tramo *r, const uint8_t *p, const uint8_t *f, int lista) {
    if (!C->e.f) return 0;
    #define BLANCOS while (p < f && es_blanco(*p)) p++
    BLANCOS; if (lista) { if (p >= f || *p++ != '[') return 0; }
    for (;;) {
        BLANCOS; if (p >= f) return !lista;
        if (*p == '(') {
            const uint8_t *q = ++p; while (q < f && *q != ')') { if (*q == '(' || *q == '\\') return 0; q++; }
            if (q >= f) return 0;
            Mota *o = sitio_mota(r); if (!o || letras_de(C->e.f, &C->e.t, C->e.cuerpo, &C->tm, &C->e.m, p, (size_t)(q - p), V->w, V->h, o) != 1) return 0;
            if (o->w) { memcpy(o->rgb, C->e.k.c, 12); o->pad = !C->e.k.n; r->nmo++; }
            p = q + 1; if (!lista) { BLANCOS; return p == f; }
        } else if (!lista) return 0;
        else if (*p == ']') return 1;
        else { double v; const uint8_t *q = lee_numero(p, f, &v); if (!q) return 0; p = q; C->tm = por((Mat){1, 0, 0, 1, -v / 1000 * C->e.cuerpo * C->e.t.tz, 0}, C->tm); }
    }
}
// Un subcamino cerrado entero, `re` o `m l … h`, con otro o el final del path detrás. Cuántas órdenes son, o 0.
EN_LINEA size_t cerrado(const Orden *o, size_t hay, const double *v, const Mat *m, Pt *q, size_t *pn, size_t *nums) {
    size_t n = 1, k = 1; const double *u = v;
    if (o[0].op == O_re) { if (o[0].txt || o[0].n != 4) return 0; for (int j = 0; j < 4; j++) aplica(m, v[0] + (j == 1 || j == 2 ? v[2] : 0), v[1] + (j > 1 ? v[3] : 0), &q[j].x, &q[j].y); n = 4; u += 4; }
    else {
        if (o[0].txt || o[0].n != 2) return 0;
        aplica(m, u[0], u[1], &q[0].x, &q[0].y); u += 2;
        for (; k < hay && n < VERTICES && o[k].op == O_l && o[k].n == 2 && !o[k].txt; k++, n++, u += 2) aplica(m, u[0], u[1], &q[n].x, &q[n].y);
        if (k >= hay || o[k].op != O_h || o[k].n) return 0;
        k++;
    }
    if (k >= hay || (o[k].op <= O_HEBRAS && o[k].op != O_m && o[k].op != O_re)) return 0;
    while (n > 1 && q[n - 1].x == q[0].x && q[n - 1].y == q[0].y) n--;
    *pn = n; *nums = (size_t)(u - v); return n > 1 ? k : 0;
}
static void *tesela(void *c, size_t n) { const Cocinero *C = c; return atomic_fetch_add_explicit(&C->V->gastado, n, memory_order_relaxed) + n > TOPE_TESELAS ? NULL : sitio_losa(C->viv, n); }   // NULL: la malla sale mal y la página se repite
static int empieza(Vuelo *V, Cocinero *C, Tramo *r, const Mat *m) {   // el sitio donde sumar las hebras de este path en este tramo
    const double w = C->e.w >= 0 ? C->e.w : atomic_load_explicit(&V->vista, memory_order_relaxed);
    if (!hebra_grosor(*m, w)) { C->subs = 0; return AUN_NO; }   // quizá otro hilo no ha llegado aún a su `w`: se vuelve a mirar más adelante
    if (C->perdido || (size_t)V->w * (size_t)V->h > 1u << 22 || !hebra_metrica(*m, &C->mk) || r->nhe == HEBRAS_TRAMO || (!r->he && !(r->he = sitio_losa(r->viv, HEBRAS_TRAMO * sizeof(Hebras))))) return NUNCA;
    Hebras *H = &r->he[r->nhe]; C->V = V; C->viv = r->viv; H->ma = malla_nueva(V->w, V->h, tesela, C); H->subs = 0; memcpy(H->m, m, sizeof *m); return H->ma.mal ? NUNCA : r->nhe++;
}
// Lo que va de (po, pn) hasta aquí ya son `mas` motas: en su sitio, la orden que las pinta y, detrás, el color y la fuente que quedan puestos.
// Cabe siempre: lo que se quita ocupa más. 0 si no hay sitio para otra racha.
static int cocido(Cocinero *C, Tramo *r, size_t mas, int texto, size_t io, size_t in, size_t *so, size_t *sn) {   // io, in: lo que ya se ha leído
    Orden *o = r->o; double *num = r->num; size_t a = C->racha ? C->ro : C->po, b = C->racha ? C->rn : C->pn; const Letra t = C->e.t; const int nuevo = !C->racha;
    const int col = !nuevo && C->tcol, fon = C->tfon && (texto || !nuevo);
    if (a + (size_t)(nuevo + col + fon) > io || b + (size_t)(nuevo + (col ? C->e.k.n : 0) + 2 * fon) > in) return 0;
    if (nuevo) {
        if (r->nra == RACHAS_TRAMO || (!r->ra && !(r->ra = sitio_losa(r->viv, RACHAS_TRAMO * sizeof(Rachas))))) return 0;
        Rachas *R = &r->ra[r->nra]; R->ini = r->nmo - mas; R->n = 0; memcpy(R->m, &C->e.m, sizeof R->m); R->hereda = !C->e.k.n; R->texto = 0;
        num[b++] = r->nra++; o[a++] = (Orden){O_MOTAS, 0, 1}; C->racha = 1; C->ro = a; C->rn = b; C->tcol = 0; C->tfon = fon;
    }
    Rachas *R = &r->ra[r->nra - 1]; R->n += mas; if (texto && !R->texto) { R->texto = 1; R->t = t; }
    if (col) { for (int k = 0; k < C->e.k.n; k++) num[b++] = C->e.k.c[k]; o[a++] = (Orden){C->e.k.n == 3 ? O_rg : O_g, 0, (uint32_t)C->e.k.n}; }
    if (fon) { num[b++] = C->fv[0]; num[b++] = C->fv[1]; o[a++] = (Orden){O_Tf, 1, 2}; }
    *so = a; *sn = b; return 1;
}
static void cuece(void *ctx, Tramo *r, int nuevo, int hilo) {
    Vuelo *V = ctx; Cocinero *C = &V->k[hilo]; Estado *E = &C->e;
    if (nuevo) { C->lo = C->ln = 0; C->racha = 0; if (C->path || C->cola) C->path = NO_SIRVE; C->cola = 0; if (C->bt) C->bt = NO_SIRVE; if (C->heb >= 0) C->heb = AUN_NO; }
    if (nuevo > 1) { *E = (Estado){.m = V->m, .t = V->t, .w = -1}; C->np_ = C->perdido = 0; C->path = C->bt = NO_SIRVE; C->ajeno = 1; C->subs = 0; C->heb = AUN_NO; }   // no se sabe qué había a medias
    if (nuevo > 2) { E->m = V->m0; E->t = (Letra){.tz = 1}; C->path = C->bt = NO_HAY; C->ajeno = 0; }   // el principio de todo
    // Un `m`, o `m l`, al final espera: si detrás viene una S, el lector puede cambiar los tres por un punto (punto_visto), y no han de haberse movido.
    const int cola = r->no > C->lo && r->o[r->no - 1].op == O_m ? 1 : r->no > C->lo + 1 && r->o[r->no - 1].op == O_l && r->o[r->no - 2].op == O_m ? 2 : 0;
    const size_t fin = r->no - (size_t)cola; Orden *const o = r->o; double *const num = r->num; size_t io = C->lo, in = C->ln, so = io, sn = in;
    int path = C->path; size_t nc = C->nc, np = C->np; Mat m = E->m; Pt a = np ? C->p[np - 1] : (Pt){0, 0};
    #define PT(d, u, v_) aplica(&m, (u), (v_), &(d).x, &(d).y)
    #define SI(b) if (RARO(!(b))) { path = NO_SIRVE; break; }
    for (; io < fin; io++) {
        const Orden x = o[io]; const double *v = num + in; const size_t nv = x.op == O_PUNTOS ? 0 : x.n;
        if (x.op != O_NADA && x.op <= O_bx) C->ajeno = 0;
        if (x.op != O_NADA && x.op <= O_re) {
            if (path == NO_SIRVE && (x.op == O_m || x.op == O_re)) {
                Pt q[VERTICES]; size_t n, nums; const size_t k = cerrado(o + io, r->no - io, v, &m, q, &n, &nums);
                if (k && ++C->subs > MINIMO && C->heb != NUNCA && (C->heb >= 0 || (C->heb = empieza(V, C, r, &m)) >= 0) && hebra_pon(&r->he[C->heb].ma, q, n, &C->mk)) {
                    if (!r->he[C->heb].subs++) { num[sn++] = C->heb; o[so++] = (Orden){O_HEBRAS, 0, 1}; }   // cabe: lo que se quita es más
                    io += k - 1; in += nums; continue;
                }
            }
            if (path == NO_HAY) { path = C->bt == SIRVE ? NO_SIRVE : SIRVE; nc = np = 0; if (path == SIRVE) { C->po = so; C->pn = sn; } }
            if (C->bt) C->bt = NO_SIRVE;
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
            Mota *q = path == SIRVE && !nv && !C->perdido ? sitio_mota(r) : NULL; path = NO_HAY; C->subs = 0; C->heb = AUN_NO;
            if (q && mota_de(C->c, nc, C->p, V->w, V->h, q)) {
                memcpy(q->rgb, E->k.c, 12); q->pad = !E->k.n; r->nmo++;
                if (cocido(C, r, 1, 0, io + 1, in + nv, &so, &sn)) { in += nv; continue; }
                r->nmo--;
            }
            C->racha = 0;
        } else {
            if (path == SIRVE) path = NO_SIRVE;           // algo en medio de un path
            C->subs = 0; C->heb = AUN_NO;
            const uint8_t *tx = x.txt ? r->texto + (size_t)v[0] : NULL, *tf = x.txt ? r->texto + (size_t)v[1] : NULL; while (tf > tx && es_blanco(tf[-1])) tf--;
            #define COLOR(e) { E->k = (e); if (!E->k.n) C->racha = 0; C->tcol = 1; if (C->bt == SIRVE) C->bt = NO_SIRVE; } break
            #define LETRA(campo, e) C->racha = 0; if (C->bt == SIRVE) C->bt = NO_SIRVE; if (x.txt || nv != 1) C->perdido = 1; else E->t.campo = (e); break
            switch (x.op) {
            case O_rg: COLOR(((x.txt || nv != 3 ? (Color){0} : (Color){3, {acota01((float)v[0]), acota01((float)v[1]), acota01((float)v[2])}})));
            case O_g: COLOR(((x.txt || nv != 1 ? (Color){0} : (Color){1, {acota01((float)v[0]), acota01((float)v[0]), acota01((float)v[0])}})));
            case O_cs: COLOR(x.txt ? espacio(r, v) : (Color){0});
            case O_sc: case O_scn: { Color k = E->k; if (x.txt || (int)nv != k.n) k.n = 0; else for (int j = 0; j < 3; j++) k.c[j] = acota01((float)v[nv == 1 ? 0 : j]); COLOR(k); }
            case O_BT: if (C->ajeno) { path = NO_HAY; C->ajeno = 0; } C->bt = path || C->bt == SIRVE || C->perdido ? NO_SIRVE : SIRVE; if (C->bt == SIRVE) { C->po = so; C->pn = sn; C->tm = C->tlm = IDENTIDAD; C->mo0 = r->nmo; if (!C->racha) C->tfon = 0; } else C->racha = 0; break;
            case O_Tf: if (!x.txt || !tipo_y_cuerpo(V, C, tx, tf)) { E->f = NULL; C->racha = 0; if (C->bt == SIRVE) C->bt = NO_SIRVE; } else { C->fv[0] = v[0]; C->fv[1] = v[1]; C->tfon = 1; } break;
            case O_Td: if (x.txt || nv != 2) C->bt = NO_SIRVE; else C->tm = C->tlm = por((Mat){1, 0, 0, 1, v[0], v[1]}, C->tlm); break;
            case O_Tm: if (x.txt || nv != 6) C->bt = NO_SIRVE; else C->tm = C->tlm = (Mat){v[0], v[1], v[2], v[3], v[4], v[5]}; break;
            case O_Tj: case O_TJ: if (C->bt == SIRVE && !(x.txt && cadenas(V, C, r, tx, tf, x.op == O_TJ))) C->bt = NO_SIRVE; break;
            case O_ET: {
                const int vale = C->bt == SIRVE; const size_t mas = r->nmo - C->mo0; C->bt = NO_HAY;
                if (vale && cocido(C, r, mas, 1, io + 1, in + nv, &so, &sn)) { in += nv; continue; }
                if (vale) r->nmo = C->mo0;
                C->racha = 0; break;
            }
            case O_Tc: LETRA(tc, v[0]);
            case O_Tw: LETRA(tw, v[0]);
            case O_Tz: LETRA(tz, v[0] / 100);
            case O_Ts: LETRA(ts, v[0]);
            case O_Tr: LETRA(tr, entero(v[0], 0, 7));
            case O_w: C->racha = 0; E->w = !x.txt && nv == 1 && v[0] >= 0 ? v[0] : -1; if (E->w >= 0) atomic_store_explicit(&V->vista, E->w, memory_order_relaxed); break;
            case O_q: C->racha = 0; E->m = m; if (C->np_ == PILA) C->perdido = 1; else C->pila[C->np_++] = *E; break;
            case O_Q: C->racha = 0; if (C->np_) *E = C->pila[--C->np_]; else *E = (Estado){.m = V->m, .t = V->t, .w = -1}; m = E->m; break;
            case O_cm: C->racha = 0; if (x.txt || nv != 6) C->perdido = 1; else m = por((Mat){v[0], v[1], v[2], v[3], v[4], v[5]}, m); E->m = m; break;
            case O_n: case O_S: case O_s: case O_B: case O_Bx: case O_b: case O_bx: case O_PUNTOS: path = NO_HAY; C->racha = 0; break;
            case O_Tqq: C->perdido = 1; C->racha = 0; break;   // pone Tw y Tc
            default: C->racha = 0;
            }
            if (x.op != O_BT && x.op != O_ET && x.op != O_Tf && x.op != O_Td && x.op != O_Tm && x.op != O_Tj && x.op != O_TJ && C->bt) C->bt = NO_SIRVE;
        }
        if (so != io || sn != in) { o[so] = x; memmove(num + sn, v, nv * sizeof *num); }
        so++; sn += nv; in += nv;
    }
    C->path = path; C->nc = nc; C->np = np; C->lo = so; C->ln = sn; C->cola = cola;
    if (so != io || sn != in) { memmove(o + so, o + io, (size_t)cola * sizeof *o); memmove(num + sn, num + in, (r->nn - in) * sizeof *num); }
    r->no = so + (size_t)cola; r->nn = sn + (r->nn - in);
}

// ---- con qué se empieza
// Los trozos se leen sin saber qué hubo antes. Se supone la matriz que queda tras el principio del contenido; si ahí mismo ya cambia después de
// haber pintado, es que cada dibujo lleva la suya y no conviene.
Vuelo *vuelo_prepara(Motor *M, Mat m, int w, int h) {
    if (!(M->rutas & R_VUELO) || hilos_cuantos() == 1 || w > INT16_MAX || h > INT16_MAX) return NULL;
    Vuelo *V = pide0(&M->M, sizeof *V); V->m = V->m0 = m; V->t = (Letra){.tz = 1}; V->w = w; V->h = h; return V;
}
void vuelo_fuente(Vuelo *V, const char *nom, const Fuente *f) {   // las que se pueden usar desde los hilos: con sus glifos sacados
    if (V->nf < 8 && strlen(nom) < sizeof V->fu[0].nom && !strchr(nom, '#')) { strcpy(V->fu[V->nf].nom, nom); V->fu[V->nf++].f = f; }
}
int vuelo_mira(Vuelo *V, const uint8_t *t, size_t n) {    // detrás de t[n], 32 blancos o ceros
    Lexico l; Mat m = V->m, pm[PILA]; Letra lt = V->t, pt[PILA]; int np = 0, pinta = 0, cambia = 0; lee_contenido(t, n, &l);   // acabará a medias: valen las órdenes que haya
    for (int i = 0; i < l.ntr; i++) {
        const double *v = l.tr[i].num;
        for (size_t k = 0; k < l.tr[i].no; k++) {
            const Orden x = l.tr[i].o[k];
            if (x.op == O_q) { if (np == PILA) { suelta_lexico(&l); return 0; } pt[np] = lt; pm[np++] = m; }
            else if (x.op == O_Q) { if (np) { m = pm[--np]; lt = pt[np]; } }
            else if ((x.op == O_Tc || x.op == O_Tw || x.op == O_Tz || x.op == O_Ts || x.op == O_Tr) && !x.txt && x.n == 1) { if (x.op == O_Tc) lt.tc = *v; else if (x.op == O_Tw) lt.tw = *v; else if (x.op == O_Tz) lt.tz = *v / 100; else if (x.op == O_Ts) lt.ts = *v; else lt.tr = entero(*v, 0, 7); }
            else if (x.op == O_cm && !x.txt && x.n == 6) { m = por((Mat){v[0], v[1], v[2], v[3], v[4], v[5]}, m); cambia += pinta > 1; }
            else pinta += (x.op >= O_f && x.op <= O_bx) || x.op == O_Tj || x.op == O_TJ;
            if (x.op != O_PUNTOS) v += x.n;
        }
    }
    suelta_lexico(&l); V->m = m; V->t = lt; return !cambia;
}
Cocina vuelo_cocina(Motor *M, Vuelo *V) {                 // los cocineros, solo si hay algo que cocinar
    const size_t n = (size_t)hilos_cuantos() * sizeof(Cocinero);
    V->k = (Cocinero *)(((uintptr_t)pide0(&M->M, n + LINEA_CACHE) + LINEA_CACHE - 1) & ~(uintptr_t)(LINEA_CACHE - 1));
    return (Cocina){cuece, V};
}
int vuelo_vale(const Vuelo *V, const Lista *L, Mat m, const double *v) { return V && V->w == L->w && V->h == L->h && !L->celda && !memcmp(v, &m, sizeof m); }
