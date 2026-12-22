// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// La cuenta de agujas.c para LIN líneas por fila y COL columnas por píxel.
#define ALTO (NL / LIN)                                     // filas a la vez
static void NOMBRE(suma)(int16_t *df, const Entera *e, size_t n, float l, float W, int d) {
    float x[64];
    for (size_t k = 0; k < n; k += 64) {
        const size_t m = n - k < 64 ? n - k : 64; for (size_t j = 0; j < m; j++) { const float v = e[k + j].x + e[k + j].m * l; x[j] = v > 0 ? (v < W ? v : W) : 0; }
        for (size_t j = 0; j < m; j++) { const int c = (int)x[j]; df[c] = (int16_t)(df[c] + d); }
    }
}
// Por x, en casillas de 4 píxeles: los cruces seguidos caen cerca y la cuenta no sale de la caché.
static void NOMBRE(ordena)(Entera *e, Entera *t, size_t n, int w, uint32_t *c) {
    const int k = w / 4 + 2; memset(c, 0, (size_t)(k + 1) * 4); const float q = 1.f / (4 * COL);
    #undef CASILLA
    #define CASILLA(v) (entero((v).x * q, 0, k - 1))
    for (size_t i = 0; i < n; i++) c[CASILLA(e[i]) + 1]++;
    for (int i = 0; i < k; i++) c[i + 1] += c[i];
    for (size_t i = 0; i < n; i++) t[c[CASILLA(e[i])]++] = e[i];
    memcpy(e, t, n * sizeof *e);
}
static void NOMBRE(banda)(void *v, int i, int hilo) {
    Obra *o = v; Taller *T = &o->t[hilo]; const float W = (float)o->w * COL; const int g0 = i * GRUPO * ALTO, g1 = imin(o->h, g0 + GRUPO * ALTO); size_t nd = 0;
    for (size_t k = 0; k < o->n; k++) { const float a = fmin2(o->s[k].y0, o->s[k].y1), b = fmax2(o->s[k].y0, o->s[k].y1); T->de[nd] = (uint32_t)k; nd += (b > (float)(o->y0 + g0)) & (a < (float)(o->y0 + g1)) & (a < b); }
    for (int y0 = g0; y0 < g1; y0 += ALTO) {
        const int y1 = imin(o->h, y0 + ALTO), nl = (y1 - y0) * LIN; const float base = (float)(o->y0 + y0); size_t na = 0, ne[2] = {0};
        for (size_t j = 0; j < nd; j++) {
            const Seg *s = &o->s[T->de[j]]; float ax = s->x0, ay = s->y0, bx = s->x1, by = s->y1; int d = 1; if (ay > by) { float t = ax; ax = bx; bx = t; t = ay; ay = by; by = t; d = -1; }
            const float la = (ay - base) * LIN - .5f, lb = (by - base) * LIN - .5f; if (lb <= 0 || la > (float)(nl - 1)) continue;
            const double m = ((double)bx - ax) / ((double)by - ay); const float x = (float)((ax - o->x0 + (base + .5 / LIN - ay) * m) * COL), mm = (float)(m / LIN * COL);
            if (la <= 0 && lb >= (float)nl) { T->e[d < 0][ne[d < 0]++] = (Entera){x, mm}; continue; }
            const int a = la <= 0 ? 0 : (int)ceilf(la), b = lb >= (float)nl ? nl : (int)ceilf(lb); if (a < b) T->ar[na++] = (Arista){x, mm, (int16_t)a, (int16_t)b, d};
        }
        for (int z = 0; z < 2; z++) { if (ne[z] > TROZO) NOMBRE(ordena)(T->e[z], T->ord, ne[z], o->w, T->de + o->n); for (size_t k = 0; k < ne[z]; k += TROZO) for (int l = 0; l < nl; l++) NOMBRE(suma)(T->dif + (size_t)l * ((size_t)o->w * COL + 64), T->e[z] + k, ne[z] - k < TROZO ? ne[z] - k : TROZO, (float)l, W, z ? -1 : 1); }
        for (size_t k = 0; k < na; k++) for (int l = T->ar[k].a; l < T->ar[k].b; l++) { const float x = T->ar[k].x + T->ar[k].m * (float)l; int16_t *q = &T->dif[(size_t)l * ((size_t)o->w * COL + 64) + (size_t)(int)(x > 0 ? (x < W ? x : W) : 0)]; *q = (int16_t)(*q + T->ar[k].d); }
        for (int y = y0; y < y1; y++) memset(o->cob + (size_t)y * (size_t)o->w, 0, (size_t)o->w * 4);
        for (int l = 0; l < nl; l++) {
            float *c = o->cob + (size_t)(y0 + l / LIN) * (size_t)o->w; int vu = 0; int16_t *q = T->dif + (size_t)l * ((size_t)o->w * COL + 64);
            for (int x = 0; x < o->w; x++, q += COL) {
                uint64_t algo = 0; for (int k = 0; k < COL / 4; k++) { uint64_t r; memcpy(&r, q + 4 * k, 8); algo |= r; }
                if (!algo) { c[x] += vu ? 1.f / LIN : 0; continue; }
                int n = 0; for (int k = 0; k < COL; k++) { vu += q[k]; n += vu != 0; } memset(q, 0, COL * 2); c[x] += (float)n * (1.f / (COL * LIN));
            }
            q[0] = 0;                                     // lo que cae fuera por la derecha
        }
    }
}
#undef ALTO
#undef NOMBRE
#undef LIN
#undef COL
