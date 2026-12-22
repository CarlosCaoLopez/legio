// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Pinturas que no son un color liso: se dibujan antes, en una capa del tamaño de lo que van a cubrir.
#include "motor.h"
#include "funcion.h"

#define FALLA(t) falla(&M->M, t)
static pdf_obj *da(Motor *M, pdf_obj *d, const char *k) { return pdf_dict_gets(M->ctx, d, k); }
static Capa capa(Motor *M, const int c[4]) { Capa r = {c[0], c[1], c[2] - c[0], c[3] - c[1], NULL}; if ((int64_t)r.w * r.h > 400000000) FALLA("capa enorme"); r.p = pide0(&M->M, (size_t)r.w * (size_t)r.h * 16); return r; }

// ---- sombreados
typedef struct { const Funcion *f; Mat inv; Capa *c; int tipo, gris, ss, liso; double d[4], co[6]; int ext[2]; float lut[1025][3]; } Som;
static int axial(const Som *S, double x, double y, double *t) {
    const double dx = S->co[2] - S->co[0], dy = S->co[3] - S->co[1], q = dx * dx + dy * dy; if (!(q > 0)) return 0;
    double s = ((x - S->co[0]) * dx + (y - S->co[1]) * dy) / q;
    if (s < 0) { if (!S->ext[0]) return 0; s = 0; } else if (s > 1) { if (!S->ext[1]) return 0; s = 1; }
    *t = s; return 1;
}
static int radial(const Som *S, double x, double y, double *t) {   // el mayor s con radio >= 0 cuyo círculo pasa por el punto
    const double x0 = S->co[0], y0 = S->co[1], r0 = S->co[2], cx = S->co[3] - x0, cy = S->co[4] - y0, dr = S->co[5] - r0, px = x - x0, py = y - y0;
    const double a = cx * cx + cy * cy - dr * dr, b = px * cx + py * cy + r0 * dr, c = px * px + py * py - r0 * r0; double s[2]; int n = 0;
    if (fabs(a) < 1e-12) { if (b == 0) return 0; s[n++] = c / (2 * b); }
    else { const double q = b * b - a * c; if (q < 0) return 0; const double z = sqrt(q); s[0] = (b + z) / a; s[1] = (b - z) / a; if (s[0] < s[1]) { const double w = s[0]; s[0] = s[1]; s[1] = w; } n = 2; }
    for (int i = 0; i < n; i++) {
        if (r0 + s[i] * dr < 0) continue;
        if (s[i] < 0) { if (!S->ext[0]) continue; *t = 0; return 1; }
        if (s[i] > 1) { if (!S->ext[1]) continue; *t = 1; return 1; }
        *t = s[i]; return 1;
    }
    return 0;
}
static void fila_sombra(void *v, int i, int hilo) {
    const Som *S = v; Capa *c = S->c; const int w = c->w, ss = S->ss, n = w * ss * ss; (void)hilo; float *d = c->p + (size_t)i * (size_t)w * 4;
    if (S->tipo == 1) {
        double *x = calloc((size_t)n * 2 + 2, 8); float *s = malloc((size_t)n * 12 + 16); if (!x || !s) { free(x); free(s); return; } double *y = x + n;
        for (int k = 0; k < n; k++) aplica(&S->inv, c->x0 + k / (ss * ss) + (k % ss + 0.5) / ss, c->y0 + i + (k / ss % ss + 0.5) / ss, &x[k], &y[k]);
        evalua(S->f, n, x, y, s);
        const float q = 1.f / (float)(ss * ss); const int nc = S->gris ? 1 : 3;
        for (int k = 0; k < n; k++) if (x[k] >= S->d[0] && x[k] <= S->d[1] && y[k] >= S->d[2] && y[k] <= S->d[3]) { float *z = d + k / (ss * ss) * 4; for (int j = 0; j < 3; j++) z[j] += q * acota01(s[k * nc + (S->gris ? 0 : j)]); z[3] += q; }
        free(x); free(s); return;
    }
    if (S->liso) {                                        // sin bordes y con una función suave: el centro del píxel basta, y sin saltos
        const Mat a = S->inv; const double yy = c->y0 + i + 0.5, *q = S->co; const float (*lut)[3] = (const float (*)[3])S->lut;
        for (int k = 0; k < w; k++) {
            const double xx = c->x0 + k + 0.5, x = a.a * xx + a.c * yy + a.e, y = a.b * xx + a.d * yy + a.f; double t;
            if (S->tipo == 2) { const double ex = q[2] - q[0], ey = q[3] - q[1]; t = ((x - q[0]) * ex + (y - q[1]) * ey) / (ex * ex + ey * ey); } else t = (sqrt((x - q[0]) * (x - q[0]) + (y - q[1]) * (y - q[1])) - q[2]) / (q[5] - q[2]);
            const float *z = lut[entero(t * 1024 + 0.5, 0, 1024)]; d[4 * k] = z[0]; d[4 * k + 1] = z[1]; d[4 * k + 2] = z[2]; d[4 * k + 3] = 1;
        }
        return;
    }
    for (int k = 0; k < w; k++) for (int m = 0; m < 4; m++) {
        double x = 0, y = 0, t = 0; aplica(&S->inv, c->x0 + k + (m & 1 ? 0.75 : 0.25), c->y0 + i + (m & 2 ? 0.75 : 0.25), &x, &y);
        if (!(S->tipo == 2 ? axial(S, x, y, &t) : radial(S, x, y, &t))) continue;
        const float u = (float)t * 1024; const int j = imin((int)u, 1023); const float f = u - (float)j;
        for (int z = 0; z < 3; z++) d[4 * k + z] += 0.25f * (S->lut[j][z] + f * (S->lut[j + 1][z] - S->lut[j][z]));
        d[4 * k + 3] += 0.25f;
    }
}
static void sombra(Motor *M, Pintura *p) {
    fz_context *ctx = M->ctx; pdf_obj *o = p->obj; Som *S = pide0(&M->M, sizeof *S); pdf_obj *cs = da(M, o, "ColorSpace"), *q; Mat m = p->m;
    S->tipo = pdf_to_int(ctx, da(M, o, "ShadingType")); S->gris = pdf_name_eq(ctx, cs, PDF_NAME(DeviceGray)); S->c = &p->capa; S->ss = 1;
    if (!S->gris && !pdf_name_eq(ctx, cs, PDF_NAME(DeviceRGB))) FALLA("sombreado: espacio de color");
    if (da(M, o, "BBox")) FALLA("sombreado con caja");
    if (S->tipo == 5) { if (S->gris || da(M, o, "Function")) FALLA("malla que dibuja la reserva"); capa_malla(M, p, &p->capa, 5); return; }
    const int nc = S->gris ? 1 : 3; pdf_obj *fo = da(M, o, "Function"); if (pdf_is_array(ctx, fo)) FALLA("sombreado con varias funciones");
    if (S->tipo == 1) {
        const double t[4] = {0, 1, 0, 1}; memcpy(S->d, t, sizeof t); if ((q = da(M, o, "Domain"))) for (int i = 0; i < 4; i++) S->d[i] = num_de(M, pdf_array_get(ctx, q, i));
        m = por(matriz_de(M, da(M, o, "Matrix")), m); S->f = carga_funcion(M, fo, 2, nc);
        if (S->f->ops <= 400) S->ss = 4;                  // funciones cortas: 16 muestras; largas, la del centro
    } else if (S->tipo == 2 || S->tipo == 3) {
        const int k = S->tipo == 2 ? 4 : 6; q = da(M, o, "Coords"); if (pdf_array_len(ctx, q) != k) FALLA("sombreado: Coords"); for (int i = 0; i < k; i++) S->co[i] = num_de(M, pdf_array_get(ctx, q, i));
        double t0 = 0, t1 = 1; if ((q = da(M, o, "Domain"))) { t0 = num_de(M, pdf_array_get(ctx, q, 0)); t1 = num_de(M, pdf_array_get(ctx, q, 1)); }
        if ((q = da(M, o, "Extend"))) for (int i = 0; i < 2; i++) S->ext[i] = pdf_to_bool(ctx, pdf_array_get(ctx, q, i));
        S->f = carga_funcion(M, fo, 1, nc);
        for (int i = 0; i <= 1024; i++) { const double x = t0 + (t1 - t0) * i / 1024; float s[4]; evalua(S->f, 1, &x, NULL, s); for (int j = 0; j < 3; j++) S->lut[i][j] = acota01(s[S->gris ? 0 : j]); }
    } else FALLA("sombreado que dibuja la reserva");
    if (!inversa(m, &S->inv)) FALLA("sombreado: matriz sin inversa");
    S->liso = S->tipo != 1 && S->ext[0] && S->ext[1] && S->f->tipo == 2 && (S->tipo == 2 ? S->co[0] != S->co[2] || S->co[1] != S->co[3] : S->co[0] == S->co[3] && S->co[1] == S->co[4] && S->co[2] != S->co[5]);
    reparte(p->capa.h, fila_sombra, S);
}

// ---- texturas: un dibujo guardado a tamaño potencia de dos, con sus reducciones, que luego se muestrea
typedef struct { const float *p; int n; } Mip;            // n×n, RGBA premultiplicado
static void reduce(float *d, const float *s, int n) { for (int y = 0; y < n / 2; y++) for (int x = 0; x < n / 2; x++) for (int k = 0; k < 4; k++) { const float *q = s + (2 * y * n + 2 * x) * 4 + k; d[(y * (n / 2) + x) * 4 + k] = 0.25f * (q[0] + q[4] + q[4 * n] + q[4 * n + 4]); } }
static float *con_mips(Motor *M, int n) { size_t t = 0; for (int k = n; k; k /= 2) t += (size_t)k * (size_t)k; return pide0(&M->M, t * 16); }
static void haz_mips(float *p, int n) { for (; n > 1; n /= 2) { float *q = p + (size_t)n * (size_t)n * 4; reduce(q, p, n); p = q; } }
static Mip elige(const float *p, int n, double lado) { while (n > 1 && n / 2 >= lado) { p += (size_t)n * (size_t)n * 4; n /= 2; } return (Mip){p, n}; }
typedef struct { Mip t; Mat inv; Capa *c; int ss, repite; double x0, y0, x1, y1, paso[2]; } Mue;   // inv: de píxel a coordenadas 0..1 de la textura
typedef float V4 __attribute__((vector_size(16), aligned(4)));
static void fila_mue(void *v, int i, int hilo) {
    const Mue *S = v; Capa *c = S->c; const int n = S->t.n, ss = S->ss; (void)hilo; float *d = c->p + (size_t)i * (size_t)c->w * 4; const float q = 1.f / (float)(ss * ss);
    for (int x = 0; x < c->w; x++, d += 4) for (int k = 0; k < ss * ss; k++) {
        double u, w; aplica(&S->inv, c->x0 + x + (k % ss + 0.5) / ss, c->y0 + i + (k / ss + 0.5) / ss, &u, &w);
        if (S->repite) { u -= floor(u); w -= floor(w); } else if (!(u > -0.5 && u < 1.5 && w > -0.5 && w < 1.5)) continue;
        const float a = (float)(u * n - 0.5), b = (float)(w * n - 0.5), fa = floorf(a), fb = floorf(b), ga = a - fa, gb = b - fb; const int ia = (int)fa, ib = (int)fb;
        if (ia >= 0 && ib >= 0 && ia + 1 < n && ib + 1 < n) {   // lo normal: los cuatro texeles están dentro
            const float *s = S->t.p + ((size_t)ib * (size_t)n + (size_t)ia) * 4; const V4 *r0 = (const V4 *)(const void *)s, *r1 = (const V4 *)(const void *)(s + (size_t)n * 4); V4 *z = (V4 *)(void *)d;
            *z += (r0[0] * (1 - ga) + r0[1] * ga) * (q * (1 - gb)) + (r1[0] * (1 - ga) + r1[1] * ga) * (q * gb); continue;
        }
        for (int j = 0; j < 4; j++) {
            int X = ia + (j & 1), Y = ib + (j >> 1); const float g = q * (j & 1 ? ga : 1 - ga) * (j >> 1 ? gb : 1 - gb);
            if (S->repite) { X = ((X % n) + n) % n; Y = ((Y % n) + n) % n; } else if (X < 0 || Y < 0 || X >= n || Y >= n) continue;
            const float *s = S->t.p + ((size_t)Y * (size_t)n + (size_t)X) * 4; for (int z = 0; z < 4; z++) d[z] += g * s[z];
        }
    }
}

// ---- formularios que son grupos
static double coste(Motor *M, pdf_obj *o, int prof) {     // órdenes que se ejecutarían al dibujarlo entero, sin guardar nada
    const int num = pdf_to_num(M->ctx, o);
    for (size_t i = 0; num && i < M->costes.n; i++) if (M->costes.v[i].num == num) return M->costes.v[i].c;
    if (prof > 28) FALLA("formularios demasiado hondos");
    const Lexico *l = contenido_de(M, o); double c = (double)l->ops; pdf_obj *x = da(M, da(M, o, "Resources"), "XObject");
    for (int i = 0; x && i < l->ntr; i++) { const Tramo *T = &l->tr[i]; const double *v = T->num; for (size_t j = 0; j < T->no; j++) { const Orden r = T->o[j]; if (r.op == O_Do && r.txt) {
        char b[128]; size_t n = 0; const uint8_t *p = l->t + (size_t)v[0] + 1; while (n < 127 && !es_blanco(*p) && !es_delim(*p) && *p != '#') b[n++] = (char)*p++; b[n] = 0;
        pdf_obj *h = da(M, x, b); if (pdf_is_stream(M->ctx, h) && pdf_name_eq(M->ctx, pdf_dict_get(M->ctx, h, PDF_NAME(Subtype)), PDF_NAME(Form))) c += coste(M, h, prof + 1);
    } if (r.op != O_PUNTOS) v += r.n; } }
    if (c > 1e300) c = 1e300;
    if (num) { size_t i = M->costes.n; (void)EMPUJA(&M->M, M->costes); M->costes.v[i].num = num; M->costes.v[i].c = c; }
    return c;
}
static void caja4(Motor *M, pdf_obj *o, double r[4]) {
    if (pdf_array_len(M->ctx, o) != 4) FALLA("caja que falta");
    for (int i = 0; i < 4; i++) r[i] = num_de(M, pdf_array_get(M->ctx, o, i));
    if (r[0] > r[2]) { const double t = r[0]; r[0] = r[2]; r[2] = t; }
    if (r[1] > r[3]) { const double t = r[1]; r[1] = r[3]; r[3] = t; }
    if (!(r[2] > r[0]) || !(r[3] > r[1])) FALLA("caja vacía");
}
static void dibuja_forma(Motor *M, pdf_obj *o, pdf_obj *res, const void *gs, Mat m, int w, int h, float *p, int nivel) {
    if (++M->prof > 60) FALLA("demasiada profundidad");
    M->gasto += (double)w * h / 64; if (M->gasto > 4e8) FALLA("demasiado trabajo");
    Lista L = {.w = w, .h = h, .nivel = nivel}; double r[4]; int32_t clip = -1; caja4(M, da(M, o, "BBox"), r);
    recorta_caja(M, &L, &clip, m, r); interpreta(M, &L, contenido_de(M, o), res, m, gs, clip); pinta(M, &L, p); M->prof--;
}
static void grupo(Motor *M, Pintura *p) {
    const Mat m = p->m; double r[4]; caja4(M, da(M, p->obj, "BBox"), r);
    const double lx = hypot(m.a, m.b) * (r[2] - r[0]), ly = hypot(m.c, m.d) * (r[3] - r[1]), lado = dmax(lx, ly); const int num = pdf_to_num(M->ctx, p->obj);
    if ((M->rutas & R_TEXTURAS) && num && lado <= 300 && coste(M, p->obj, 0) > 3000) {
        // Muy repetido y pequeño: se guarda ya dibujado. En la página, con más de 3 texeles por píxel; dentro de otra textura, con uno
        // (el 0,99 es para que una de 256 justos no pase a 512 por el redondeo: muestrear dos veces emborrona. medidas/texturas.md).
        const double pide_ = lado * (p->nivel ? 0.99 : 3.4); int n = 64; while (n < pide_ && n < 2048) n *= 2;
        const float *t = NULL; const uint64_t clave = clave_gs(p->gs);
        for (size_t i = 0; i < M->texturas.n; i++) { const struct Textura *x = &M->texturas.v[i]; if (x->num == num && x->clave == clave && x->res == p->res && (x->lado == n || (x->lado > n && x->lado <= 4 * n))) { t = x->p; n = x->lado; break; } }
        const double t0 = ahora_s(); if (!t) {
            float *q = con_mips(M, n); const Mat a = {n / (r[2] - r[0]), 0, 0, n / (r[3] - r[1]), -r[0] * n / (r[2] - r[0]), -r[1] * n / (r[3] - r[1])};
            dibuja_forma(M, p->obj, p->res, p->gs, a, n, n, q, p->nivel + 1); haz_mips(q, n);
            cronica("textura de grupo %d: lado %.1f px, %d texeles, nivel %d, capa %d x %d: %.1f ms", num, lado, n, p->nivel, p->capa.w, p->capa.h, (ahora_s() - t0) * 1e3);
            const size_t i = M->texturas.n; (void)EMPUJA(&M->M, M->texturas); M->texturas.v[i] = (struct Textura){.num = num, .lado = n, .clave = clave, .res = p->res, .p = q}; t = q;
        }
        Mat inv; if (!inversa(por((Mat){r[2] - r[0], 0, 0, r[3] - r[1], r[0], r[1]}, m), &inv)) return;
        Mue S = {.t = elige(t, n, pide_), .inv = inv, .c = &p->capa, .ss = p->nivel ? 1 : 4}; reparte(p->capa.h, fila_mue, &S);
        return;
    }
    dibuja_forma(M, p->obj, p->res, p->gs, por(m, (Mat){1, 0, 0, 1, -p->capa.x0, -p->capa.y0}), p->capa.w, p->capa.h, p->capa.p, p->nivel);
}

// ---- patrones de mosaico
static void celdas(Motor *M, Lista *L, pdf_obj *o, pdf_obj *res, Mat a, const double r[4], const double q[4], double dx, double dy, int justa) {
    const Lexico *l = contenido_de(M, o);
    for (double j = q[2]; j <= q[3]; j++) for (double i = q[0]; i <= q[1]; i++) {
        const Mat t = por((Mat){1, 0, 0, 1, i * dx, j * dy}, a); double u0 = 1e300, v0 = 1e300, u1 = -1e300, v1 = -1e300; int32_t clip = -1;
        for (int k = 0; k < 4; k++) { double x, y; aplica(&t, r[k & 1 ? 2 : 0], r[k & 2 ? 3 : 1], &x, &y); u0 = dmin(u0, x); v0 = dmin(v0, y); u1 = dmax(u1, x); v1 = dmax(v1, y); }
        if (u1 <= 0 || v1 <= 0 || u0 >= L->w || v0 >= L->h) continue;
        if (M->gasto > 4e8) FALLA("demasiado trabajo");
        recorta_caja(M, L, &clip, t, r); Celda C = {.m = t, .r = {r[0], r[1], r[2], r[3]}}; const Celda *antes = L->celda; L->celda = NULL;
        if (justa && inversa(t, &C.inv)) { L->celda = &C; if (clip >= 0) L->c.v[clip].suma = 1; }
        interpreta(M, L, l, res, t, NULL, clip); L->celda = antes;
    }
}
static int patron_(Motor *M, Pintura *p, Lista *aqui);
int patron_aqui(Motor *M, Lista *L, int32_t pint) { Pintura p = L->p.v[pint]; p.capa = (Capa){0, 0, L->w, L->h, NULL}; return patron_(M, &p, L); }
static void patron(Motor *M, Pintura *p) { patron_(M, p, NULL); }
static int patron_(Motor *M, Pintura *p, Lista *aqui) {
    pdf_obj *o = p->obj, *res = da(M, o, "Resources"); double r[4]; caja4(M, da(M, o, "BBox"), r); Mat m = p->m, inv; const int num = pdf_to_num(M->ctx, o);
    const double dx = fabs(num_de(M, da(M, o, "XStep"))), dy = fabs(num_de(M, da(M, o, "YStep"))); if (!(dx > 0) || !(dy > 0) || !inversa(m, &inv)) FALLA("patrón degenerado");
    const double lx = hypot(m.a, m.b) * dx, ly = hypot(m.c, m.d) * dy; Capa *c = &p->capa; const double e = 1e-9;
    double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
    for (int k = 0; k < 4; k++) { double x, y; aplica(&inv, c->x0 + (k & 1 ? c->w : 0), c->y0 + (k & 2 ? c->h : 0), &x, &y); x0 = dmin(x0, x); y0 = dmin(y0, y); x1 = dmax(x1, x); y1 = dmax(y1, y); }
    const double i0 = floor((x0 - r[2]) / dx + e) + (x0 - r[2] >= 0 ? 0 : 0), i1 = ceil((x1 - r[0]) / dx - e), j0 = floor((y0 - r[3]) / dy + e), j1 = ceil((y1 - r[1]) / dy - e), cuantas = (i1 - i0 + 1) * (j1 - j0 + 1);
    const int justa = fabs(r[2] - r[0] - dx) < 1e-6 * dx && fabs(r[3] - r[1] - dy) < 1e-6 * dy;
    if (!(justa && (M->rutas & R_TEXTURAS) && num && dmax(lx, ly) < 40)) {
        // Celdas grandes: cada una, sus órdenes en su sitio.
        // Aquí mismo no se pueden sumar los bordes de las celdas sin huecos: solo si el lienzo cae entero dentro de una.
        if (aqui) { if (!(cuantas <= 64) || (justa && (floor((x0 - r[0]) / dx - 1e-6) != floor((x1 - r[0]) / dx + 1e-6) || floor((y0 - r[1]) / dy - 1e-6) != floor((y1 - r[1]) / dy + 1e-6)))) return 0;
            celdas(M, aqui, o, res, m, r, (double[4]){i0, i1, j0, j1}, dx, dy, justa); return 1; }
        if (++M->prof > 60) FALLA("demasiada profundidad");
        if (!(cuantas <= 40000)) FALLA("demasiadas celdas de patrón");
        Lista L = {.w = c->w, .h = c->h, .nivel = p->nivel}; celdas(M, &L, o, res, por(m, (Mat){1, 0, 0, 1, -c->x0, -c->y0}), r, (double[4]){i0, i1, j0, j1}, dx, dy, justa);
        cronica("patrón %d: celda %.1f x %.1f px, %.0f celdas, capa %d x %d, %zu dibujos", num, lx, ly, cuantas, c->w, c->h, L.d.n);
        pinta(M, &L, c->p); M->prof--;
        return 1;
    }
    if (aqui) return 0;
    if (++M->prof > 60) FALLA("demasiada profundidad");
    // Celdas pequeñas: una sola, guardada con cuatro texeles o más por píxel, y se repite. De abajo arriba en los patrones anidados.
    const double pide_ = dmax(lx, ly) * (p->nivel ? 2 : 4); int n = 16; while (n < pide_) n *= 2;
    const float *t = NULL; for (size_t i = 0; i < M->texturas.n; i++) if (M->texturas.v[i].num == num && M->texturas.v[i].lado == n && !M->texturas.v[i].res) { t = M->texturas.v[i].p; break; }
    if (!t) {
        float *q = con_mips(M, n); const size_t i = M->texturas.n; (void)EMPUJA(&M->M, M->texturas); M->texturas.v[i] = (struct Textura){.num = num, .lado = n, .p = q};   // apuntada antes: un ciclo da vacío, no infinito
        const Mat a = {n / dx, 0, 0, n / dy, -r[0] * n / dx, -r[1] * n / dy}; Lista L = {.w = n, .h = n, .nivel = p->nivel + 1};
        interpreta(M, &L, contenido_de(M, o), res, a, NULL, -1); pinta(M, &L, q); haz_mips(q, n); t = q;
    }
    Mat iv; if (!inversa(por((Mat){dx, 0, 0, dy, r[0], r[1]}, m), &iv)) FALLA("patrón degenerado");
    Mue S = {.t = elige(t, n, pide_), .inv = iv, .c = c, .ss = p->nivel ? 2 : 4, .repite = 1}; reparte(c->h, fila_mue, &S);
    M->prof--; return 1;
}

void prepara_pintura(Motor *M, Lista *L, Pintura *p, const int c[4]) {
    (void)L; if (p->tipo == P_CAPA || p->tipo == P_COLOR) return;
    p->capa = capa(M, c);
    if (p->tipo == P_SOMBRA) sombra(M, p); else if (p->tipo == P_IMAGEN) capa_imagen(M, p, &p->capa); else if (p->tipo == P_GRUPO) grupo(M, p); else patron(M, p);
}
void prepara_mascara(Motor *M, Lista *L, Mascara *m) {
    fz_context *ctx = M->ctx; pdf_obj *g = da(M, m->grupo, "Group"), *cs = da(M, g, "CS"); const size_t n = (size_t)L->w * (size_t)L->h;
    if (cs && !pdf_name_eq(ctx, cs, PDF_NAME(DeviceRGB)) && !pdf_name_eq(ctx, cs, PDF_NAME(DeviceGray))) FALLA("máscara: espacio de color");
    // La misma máscara, en el mismo sitio y del mismo tamaño, no se calcula dos veces.
    const int num = pdf_to_num(ctx, m->grupo);
    for (size_t i = 0; num && i < M->mascaras.n; i++) { const struct Hecha *q = &M->mascaras.v[i]; if (q->num == num && q->w == L->w && q->h == L->h && !memcmp(&q->m, &m->m, sizeof(Mat)) && !memcmp(q->fondo, m->fondo, 12)) { m->p = (float *)q->p; return; } }
    float *p = pide0(&M->M, n * 16); m->p = pide(&M->M, n * 4 + 4);
    dibuja_forma(M, m->grupo, da(M, m->grupo, "Resources"), NULL, por(matriz_de(M, da(M, m->grupo, "Matrix")), m->m), L->w, L->h, p, L->nivel);
    for (size_t i = 0; i < n; i++) { const float t = 1 - p[4 * i + 3]; m->p[i] = acota01(0.3f * (p[4 * i] + t * m->fondo[0]) + 0.59f * (p[4 * i + 1] + t * m->fondo[1]) + 0.11f * (p[4 * i + 2] + t * m->fondo[2])); }
    if (num) { const size_t i = M->mascaras.n; (void)EMPUJA(&M->M, M->mascaras); M->mascaras.v[i] = (struct Hecha){.num = num, .w = L->w, .h = L->h, .m = m->m, .fondo = {m->fondo[0], m->fondo[1], m->fondo[2]}, .p = m->p}; }
}
