// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `imagen`: 8 bits, RGB o gris, Flate con o sin predictor (predictor.c), ejes sin girar y reduciendo. Filtro de caja exacto que se suma según
// sale de inflar, desde cualquier hilo y en cualquier orden: la imagen descomprimida no se guarda nunca.
#include "../../motor/motor.h"
#include "../../motor/inflar.h"
#include "predictor.h"
#include <pthread.h>

#define FALLA(t) falla(&M->M, t)
typedef struct { int d; float a, b; int hasta; } Peso;    // columna de destino, peso en ella y en la siguiente; hasta: primer píxel que ya no cae entero en la misma
// Suma n bytes por color, de 24 en 24 (múltiplo de 1 y de 3) con casillas de 16 bits: 256 vueltas de 255 como mucho caben (Caja.suma16_ok).
EN_LINEA void suma_rgb(const uint8_t *b, size_t n, int nc, uint32_t ac[3]) {
    while (n >= 24) {
        uint16_t t[24] = {0}; const size_t v = n / 24 < 256 ? n / 24 : 256;
        for (size_t q = 0; q < v; q++, b += 24) for (int j = 0; j < 24; j++) t[j] = (uint16_t)(t[j] + b[j]);
        for (int j = 0; j < 24; j++) ac[j % nc] += t[j];
        n -= v * 24;
    }
    for (size_t j = 0; j < n; j++) ac[j % (size_t)nc] += b[j];
}
typedef struct { int nc, w, h; uint64_t fila; Peso *px, *py; int cw, ch; float **ac; pthread_mutex_t *ce; double *suma; float **tmp; } Obra;
// Una fila de origen (o un trozo): se reduce en horizontal a tmp y se suma, con su peso, a las filas de destino.
static void trozo(void *v, uint64_t pos, const uint8_t *b, size_t n, int hilo) {
    Obra *o = v; float *t = o->tmp[hilo]; const int nc = o->nc;
    while (n) {
        const uint64_t y = pos / o->fila; if (y >= (uint64_t)o->h) return;
        size_t c = (size_t)(pos % o->fila); const size_t k = n < o->fila - c ? n : (size_t)(o->fila - c); const Peso py = o->py[y];
        if (py.d > -2 && py.d < o->ch) {
            size_t i = 0; int x0 = (int)(c / (size_t)nc); const int xf = (int)((c + k - 1) / (size_t)nc), d0 = imax(0, o->px[x0].d < o->px[xf].d ? o->px[x0].d : o->px[xf].d), d1 = imin(o->cw - 1, imax(o->px[x0].d, o->px[xf].d) + 1);
            if (d0 <= d1) {
                memset(t + (d0 + 1) * nc, 0, (size_t)(d1 - d0 + 1) * (size_t)nc * 4);
                int s = (int)(c % (size_t)nc), x = x0;
                for (; i < k && s; i++) { const Peso p = o->px[x]; const float q = b[i]; if (p.d >= -1 && p.d < o->cw) { t[(p.d + 1) * nc + s] += q * p.a; t[(p.d + 2) * nc + s] += q * p.b; } if (++s == nc) { s = 0; x++; } }
                // suma entera por columna de destino mientras el píxel caiga entero en ella
                while (i + (size_t)nc <= k) {
                    const Peso p = o->px[x];
                    if (p.b == 0) {
                        const int quedan = (int)((k - i) / (size_t)nc), m = imin(imin(p.hasta - x, quedan), 60000);
                        if (p.d >= 0 && p.d < o->cw) { uint32_t ac[3] = {0}; if (nc == 3) suma_rgb(b + i, (size_t)m * 3, 3, ac); else suma_rgb(b + i, (size_t)m, 1, ac); for (int z = 0; z < nc; z++) t[(p.d + 1) * nc + z] += (float)ac[z] * p.a; }
                        i += (size_t)m * (size_t)nc; x += m; continue;
                    }
                    if (p.d >= -1 && p.d < o->cw) for (int z = 0; z < nc; z++) { const float q = b[i + (size_t)z]; t[(p.d + 1) * nc + z] += q * p.a; t[(p.d + 2) * nc + z] += q * p.b; }
                    i += (size_t)nc; x++;
                }
                for (s = 0; i < k; i++, s++) { const Peso p = o->px[x]; const float q = b[i]; if (p.d >= -1 && p.d < o->cw) { t[(p.d + 1) * nc + s] += q * p.a; t[(p.d + 2) * nc + s] += q * p.b; } }
                float *A = o->ac[hilo];
                for (int e = 0; e < 2; e++) { const int yd = py.d + e; const float w = e ? py.b : py.a; if (yd < 0 || yd >= o->ch || w == 0) continue; float *r = A + (size_t)yd * (size_t)o->cw * (size_t)nc; for (int j = d0 * nc; j < (d1 + 1) * nc; j++) r[j] += w * t[j + nc]; }
            }
            memset(t, 0, (size_t)nc * 4);
        }
        pos += k; b += k; n -= k;
    }
}
static Peso *pesos(Motor *M, int n, double e, double p, int m0) {   // el píxel i de origen cae en [e + i·p, e + (i+1)·p), con |p| <= 1
    Peso *r = pide(&M->M, (size_t)n * sizeof *r + 64);
    for (int i = 0; i < n; i++) {
        double a = e + i * p, b = e + (i + 1) * p; if (a > b) { const double t = a; a = b; b = t; }
        a -= m0; b -= m0; const double f = floor(a); if (!(f > -1e6 && f < 1e6)) { r[i] = (Peso){-9, 0, 0, 0}; continue; }
        r[i].d = (int)f; if (b <= f + 1 + 1e-9) { r[i].a = (float)(b - a); r[i].b = 0; } else { r[i].a = (float)(f + 1 - a); r[i].b = (float)(b - f - 1); }
    }
    for (int i = n - 1; i >= 0; i--) r[i].hasta = i + 1 < n && r[i].b == 0 && r[i + 1].b == 0 && r[i + 1].d == r[i].d ? r[i + 1].hasta : i + 1;
    return r;
}
static int64_t parametro(Motor *M, pdf_obj *d, const char *k, int64_t falta) {   // -1 si no es un entero
    pdf_obj *o = d ? pdf_dict_gets(M->ctx, d, k) : NULL; return !o ? falta : pdf_is_int(M->ctx, o) ? pdf_to_int64(M->ctx, o) : -1;
}
void capa_imagen(Motor *M, const Pintura *p, Capa *c) {
    fz_context *ctx = M->ctx; pdf_obj *o = p->obj, *q; Obra O = {0}; const uint8_t *z; size_t nz; const Mat m = p->m;
    #define DA(k) pdf_dict_gets(ctx, o, k)
    const int64_t w = pdf_to_int64(ctx, DA("Width")), h = pdf_to_int64(ctx, DA("Height")); q = DA("ColorSpace");
    O.nc = pdf_name_eq(ctx, q, PDF_NAME(DeviceRGB)) ? 3 : pdf_name_eq(ctx, q, PDF_NAME(DeviceGray)) ? 1 : 0;
    if (!O.nc || pdf_to_int(ctx, DA("BitsPerComponent")) != 8 || pdf_to_bool(ctx, DA("ImageMask")) || DA("SMask") || DA("Mask") || DA("Matte") || w < 1 || h < 1 || w > 1 << 20 || h > 1 << 20) FALLA("imagen que dibuja la reserva");
    if ((q = DA("Decode"))) for (int i = 0; i < 2 * O.nc; i++) if (num_de(M, pdf_array_get(ctx, q, i)) != (i & 1)) FALLA("imagen con Decode");
    const int gira = fabs(m.a) < 1e-9 * fabs(m.b); if (gira || fabs(m.b) > 1e-9 * fabs(m.a) || fabs(m.c) > 1e-9 * fabs(m.d)) FALLA("imagen girada");
    if (fabs(m.a) > (double)w || fabs(m.d) > (double)h) FALLA("imagen ampliada");
    pdf_obj *dp; if (!flujo_flate(M, o, &z, &nz, &dp)) FALLA("imagen con otro filtro");
    // Predictor: 1, ninguno; 2, TIFF; 10 a 15, PNG, y cuál lo dice cada fila. Lo demás, y las filas que no son las de la imagen, a la reserva.
    const int64_t pre = parametro(M, dp, "Predictor", 1), png = pre >= 10;
    if (pre != 1 && pre != 2 && (pre < 10 || pre > 15)) FALLA("imagen con un predictor que no existe");
    if (pre != 1 && (parametro(M, dp, "Colors", 1) != O.nc || parametro(M, dp, "BitsPerComponent", 8) != 8 || parametro(M, dp, "Columns", 1) != w)) FALLA("imagen con un predictor de otras filas");
    O.w = (int)w; O.h = (int)h; O.fila = (uint64_t)w * (uint64_t)O.nc; O.cw = c->w; O.ch = c->h;
    O.px = pesos(M, O.w, m.e, m.a / (double)w, c->x0); O.py = pesos(M, O.h, m.f + m.d, -m.d / (double)h, c->y0);   // la fila 0 está arriba: y = 1
    const int nh = hilos_cuantos(); const size_t na = (size_t)O.cw * (size_t)O.ch * (size_t)O.nc * 4 + 64; O.ac = pide(&M->M, (size_t)nh * 8); O.tmp = pide(&M->M, (size_t)nh * 8);
    for (int i = 0; i < nh; i++) { O.ac[i] = pide0(&M->M, na); O.tmp[i] = pide0(&M->M, (size_t)(O.cw + 4) * (size_t)O.nc * 4); }
    const uint64_t pide_n = (O.fila + (uint64_t)png) * (uint64_t)h; int64_t n;
    const size_t largo = nz / INFLAR_TROZO / 64 >= (size_t)nh ? 2 * INFLAR_TROZO : INFLAR_TROZO;   // con muchos trozos por hilo sobra reparto, y cada uno cuesta un arranque
    if (pre == 1) n = inflar_a(z, nz, trozo, &O, pide_n + 4096, largo);
    else {
        Filas *F = filas_crea(nh, O.nc, O.fila, (uint64_t)h, (int)png, trozo, &O); if (!F) FALLA("no hay memoria");
        n = inflar_a_tramos(z, nz, filas_llega, filas_acaba, F, pide_n + 4096, largo);
        if (!filas_suelta(F)) FALLA("imagen con un filtro de fila que no existe");
    }
    if (n < 0 || (uint64_t)n < pide_n) FALLA("imagen que no se infla entera");
    cronica("imagen: %d x %d sin guardar%s", O.w, O.h, pre == 1 ? "" : ", con predictor");
    double x0 = m.e, x1 = m.e + m.a, y0 = m.f, y1 = m.f + m.d; if (x0 > x1) { const double t = x0; x0 = x1; x1 = t; } if (y0 > y1) { const double t = y0; y0 = y1; y1 = t; }
    for (int y = 0; y < c->h; y++) for (int x = 0; x < c->w; x++) {
        float s[3] = {0}, *d = c->p + ((size_t)y * (size_t)c->w + (size_t)x) * 4; for (int i = 0; i < nh; i++) { const float *a = O.ac[i] + ((size_t)y * (size_t)c->w + (size_t)x) * (size_t)O.nc; for (int k = 0; k < O.nc; k++) s[k] += a[k]; }
        const double ax = dmin(x1, c->x0 + x + 1) - dmax(x0, c->x0 + x), ay = dmin(y1, c->y0 + y + 1) - dmax(y0, c->y0 + y); if (!(ax > 0) || !(ay > 0)) continue;
        const float al = (float)(ax * ay); for (int k = 0; k < 3; k++) d[k] = fmin2(s[O.nc == 3 ? k : 0] * (1.f / 255), al); d[3] = al;
    }
}
