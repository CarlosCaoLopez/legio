// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `rondas`: rachas de (x, y) -> (y, x + y² + k) y (y, x + c·y + k) módulo p, compiladas a t' = t² + b·u + d.
// Teoremas: Rondas.normal_ok, mas_ok, cabe_en_float32. Aquí se comprueban sus hipótesis; si falta una, NULL y evalúa el camino general.
#include "../../motor/funcion.h"
#include "../../gen/enlace.h"

typedef struct { int64_t c[6]; int cruda; } Poli;         // 1, x, y, x², xy, y²; cruda: una entrada sin truncar (1 o 2)
typedef struct { int32_t c, k; } Ronda;                   // c = 0: cuadrática
typedef struct { float ent[6], sal[6]; int np; float *bd; } Tramo2;
struct Rondas { float p, inv; size_t fin; int nt; Tramo2 *t; };
size_t rondas_fin(const Rondas *r) { return r->fin; }

static int64_t invmod(int64_t a, int64_t p) { int64_t r = p, s = ((a % p) + p) % p, x = 0, y = 1; while (s) { const int64_t q = r / s, t = r - q * s, z = x - q * y; r = s; s = t; x = y; y = z; } return r == 1 ? ((x % p) + p) % p : 0; }
static float centro(int64_t v, int64_t p) { v = ((v % p) + p) % p; return (float)(v > p / 2 ? v - p : v); }

// Lee rondas mientras lo que hay en la pila sean polinomios de las dos últimas variables. Devuelve cuántas y dónde acaba la última.
static size_t reconoce(Motor *M, const Ps *o, size_t n, const Funcion *f, Ronda **sal, int64_t *pr, size_t *fin) {
    enum { P = 16 }; Poli s[P]; int h = 2, cruda = 1; int64_t p = 0; VEC(Ronda) R = {0}; *fin = 0;
    for (int i = 0; i < 4; i++) if (!(f->dom[i] >= 0) || !(f->dom[i] <= 46340)) return 0;
    memset(s, 0, sizeof s); s[0].c[1] = 1; s[0].cruda = 1; s[1].c[2] = 1; s[1].cruda = 1;
    for (size_t i = 0; i < n; i++) {
        const int op = o[i].op; Poli a, b;
        #define NEC(k) if (h < (k)) goto ya
        #define LLANA(q) if ((q).cruda) goto ya
        switch (op) {
        case PS_NUM: if (h >= P || o[i].v != trunc(o[i].v) || fabs(o[i].v) > 1e8) goto ya; memset(&s[h], 0, sizeof(Poli)); s[h++].c[0] = (int64_t)o[i].v; break;
        case PS_dup: NEC(1); if (h >= P) goto ya; s[h] = s[h - 1]; h++; break;
        case PS_exch: NEC(2); a = s[h - 1]; s[h - 1] = s[h - 2]; s[h - 2] = a; break;
        case PS_cvi: case PS_truncate: NEC(1); s[h - 1].cruda = 0; break;      // las dos entradas son >= 0 y lo demás ya es entero
        case PS_neg: NEC(1); LLANA(s[h - 1]); for (int k = 0; k < 6; k++) s[h - 1].c[k] = -s[h - 1].c[k]; break;
        case PS_add: case PS_sub: NEC(2); LLANA(s[h - 1]); LLANA(s[h - 2]); for (int k = 0; k < 6; k++) { s[h - 2].c[k] += op == PS_add ? s[h - 1].c[k] : -s[h - 1].c[k]; if (llabs(s[h - 2].c[k]) > 1000000000) goto ya; } h--; break;
        case PS_mul:
            NEC(2); a = s[h - 2]; b = s[h - 1]; LLANA(a); LLANA(b); h--; memset(&s[h - 1], 0, sizeof(Poli));
            for (int k = 0; k < 6; k++) for (int j = 0; j < 6; j++) if (a.c[k] && b.c[j]) {
                static const int8_t T[6][6] = {{0, 1, 2, 3, 4, 5}, {1, 3, 4, -1, -1, -1}, {2, 4, 5, -1, -1, -1}, {3, -1, -1, -1, -1, -1}, {4, -1, -1, -1, -1, -1}, {5, -1, -1, -1, -1, -1}};
                if (T[k][j] < 0 || llabs(a.c[k]) > 46340 || llabs(b.c[j]) > 46340) goto ya;
                s[h - 1].c[T[k][j]] += a.c[k] * b.c[j];
            }
            break;
        case PS_copy: case PS_index: case PS_roll: {
            int64_t v[2]; const int na = op == PS_roll ? 2 : 1; NEC(na);
            for (int j = 0; j < na; j++) { const Poli *q = &s[h - na + j]; for (int k = 1; k < 6; k++) if (q->c[k]) goto ya; v[j] = q->c[0]; }
            h -= na;
            if (op == PS_index) { if (v[0] < 0 || v[0] >= h) goto ya; s[h] = s[h - 1 - v[0]]; h++; }
            else if (op == PS_copy) { if (v[0] < 0 || v[0] > h || h + v[0] > P) goto ya; for (int k = 0; k < v[0]; k++) s[h + k] = s[h - v[0] + k]; h += (int)v[0]; }
            else { if (v[0] < 0 || v[0] > h) goto ya; if (!v[0]) break; Poli t[P]; const int m = (int)v[0], j = (int)(((v[1] % m) + m) % m); memcpy(t, s + h - m, (size_t)m * sizeof *t); for (int k = 0; k < m; k++) s[h - m + (k + j) % m] = t[k]; }
            break;
        }
        case PS_mod: {
            NEC(3); if (h != 3) goto ya;
            const Poli *q = &s[2], *z = &s[1], *y = &s[0]; for (int k = 1; k < 6; k++) if (q->c[k]) goto ya;
            if (q->c[0] < 3 || q->c[0] > 5787 || !(q->c[0] & 1) || (p && q->c[0] != p)) goto ya;
            for (int k = 0; k < 6; k++) if (z->c[k] < 0 || y->c[k] != (k == 2)) goto ya;   // en PostScript el resto lleva el signo del dividendo
            if (z->cruda || y->cruda || z->c[1] != 1 || z->c[3] || z->c[4] || z->c[5] > 1 || (z->c[5] && z->c[2])) goto ya;
            // que no se salga de un entero de PostScript: |z| < 2^31 (las variables son <= 46340 en la primera ronda y < p después)
            const double cota = cruda ? 46340 : (double)q->c[0]; if ((double)z->c[0] + cota + (double)z->c[2] * cota + (double)z->c[5] * cota * cota >= 2147483647.0) goto ya;
            p = q->c[0]; const int64_t c = z->c[2] % p; if (!z->c[5] && !c) goto ya;
            EMPUJA(&M->M, R) = (Ronda){z->c[5] ? 0 : (int32_t)c, (int32_t)(z->c[0] % p)};
            h = 2; memset(s, 0, 2 * sizeof *s); s[0].c[1] = 1; s[1].c[2] = 1; cruda = R.n < 2; *fin = i + 1;
            break;
        }
        default: goto ya;
        }
    }
ya:
    *sal = R.v; *pr = p;
    return R.n;
}
Rondas *busca_rondas(Motor *M, const Ps *o, size_t n, const Funcion *f) {
    Ronda *r; int64_t p; size_t fin; const size_t nr = reconoce(M, o, n, f, &r, &p, &fin); if (nr < 64) return NULL;
    #define MO(v) ((((v) % p) + p) % p)
    Rondas *S = pide0(&M->M, sizeof *S); S->p = (float)p; S->inv = 1.f / (float)p; S->fin = fin; VEC(Tramo2) T = {0}; VEC(BloqueR) B = {0}; const int64_t medio = (p + 1) / 2;
    size_t i = 0, pasos = 0; int64_t A[6] = {1, 0, 0, 0, 1, 0};   // (x, a) = A·entrada: las lineales del principio
    for (; i < nr && r[i].c; i++) { const int64_t q[3] = {A[3], A[4], A[5]}; for (int k = 0; k < 3; k++) { A[3 + k] = MO(A[k] + r[i].c * q[k] + (k == 2 ? r[i].k : 0)); A[k] = q[k]; } }
    if (i == nr) return NULL;
    while (i < nr) {
        B.n = 0;
        for (;;) {                                        // un bloque por cuadrado (Rondas.solo_ok, mas_ok)
            BloqueR b = {r[i].k, 1, 0, 0, 1, 0, 0};
            for (i++; i < nr && r[i].c; i++) b = (BloqueR){b.k, b.n21, b.n22, MO(b.n11 + r[i].c * b.n21), MO(b.n12 + r[i].c * b.n22), b.w2, MO(b.w1 + r[i].c * b.w2 + r[i].k)};
            EMPUJA(&M->M, B) = b;
            if (i >= nr || !invmod(b.n22, p)) break;      // sin inverso no hay paso normal: aquí acaba el tramo
        }
        const BloqueR ult = B.v[B.n - 1]; B.v[B.n - 1] = (BloqueR){ult.k, 1, 0, 0, 1, 0, 0};
        Coord *c = pide(&M->M, (B.n + 1) * sizeof *c); float *bd = pide(&M->M, B.n * 8 + 64);
        c[0] = (Coord){1, 0, 1, 0, 0, 1, 0};
        for (size_t j = 0; j < B.n; j++) {
            const BloqueR b = B.v[j]; const int64_t ic = invmod(b.n22, p); Coord *q = &c[j], *q2 = &c[j + 1];
            q2->lam = MO(MO(q->lam * q->lam) * ic); q->mu = MO(MO(MO(b.n21 + b.n22 * q->al) * q->lam) * MO(medio * ic)); q2->mu = 0;
            q2->lamP = q->lam; q2->muP = q->mu; q2->al = MO(b.n12 * ic); q2->be = MO(b.n11 - q2->al * b.n21); q2->ga = MO(b.w1 - q2->al * b.w2);
        }
        for (size_t j = 0; j < B.n; j++) {
            const BloqueR b = B.v[j]; const Coord q = c[j], q2 = c[j + 1]; const int64_t il = invmod(q.lamP, p); if (!il) return NULL;
            const int64_t bb = MO(MO(q2.lam * MO(b.n22 * q.be)) * il), dd = MO(q2.lam * MO(b.n22 * MO(q.ga + b.k) + b.w2) + q2.mu - q.mu * q.mu - bb * q.muP);
            if (!enlace(p, q, b, q2, bb, dd)) { cronica("rondas: falla una igualdad"); return NULL; }
            bd[2 * j] = centro(bb, p); bd[2 * j + 1] = centro(dd, p);
        }
        Tramo2 t = {.np = (int)B.n, .bd = bd}; const Coord e = c[0], g = c[B.n]; const int64_t ia = invmod(g.lamP, p), iz = invmod(g.lam, p); if (!ia || !iz) return NULL;
        // entrada: u = lamP·x + muP (al principio x = aPrev), t = lam·a + mu. salida: (x', a') = N·(a, z) + w, con a = (u - muP)/lamP y z = (t - mu)/lam
        for (int k = 0; k < 3; k++) { t.ent[k] = centro(e.lamP * A[k] + (k == 2 ? e.muP : 0), p); t.ent[3 + k] = centro(e.lam * A[3 + k] + (k == 2 ? e.mu : 0), p); }
        for (int k = 0; k < 2; k++) { const int64_t na = MO((k ? ult.n21 : ult.n11) * ia), nz = MO((k ? ult.n22 : ult.n12) * iz); t.sal[3 * k] = centro(na, p); t.sal[3 * k + 1] = centro(nz, p); t.sal[3 * k + 2] = centro((k ? ult.w2 : ult.w1) - na * g.muP - nz * g.mu, p); }
        EMPUJA(&M->M, T) = t; pasos += B.n; memcpy(A, (int64_t[6]){1, 0, 0, 0, 1, 0}, sizeof A);
    }
    S->t = T.v; S->nt = (int)T.n;
    cronica("rondas: %zu módulo %d -> %zu pasos en %d tramos", nr, (int)p, pasos, S->nt);
    return S;
}

enum { G = 64 };
#define TODOS for (int i = 0; i < G; i++)
EN_LINEA float reduce(float v, float P, float I) { return fmaf(-rintf(v * I), P, v); }   // exacto si |v| < 2^24 (Rondas.reduce_ok)
static void afin(const float *a, float *restrict x, float *restrict y, float P, float I) {
    TODOS { const float u = reduce(x[i], P, I), t = reduce(y[i], P, I); x[i] = reduce(fmaf(a[0], u, fmaf(a[1], t, a[2])), P, I); y[i] = reduce(fmaf(a[3], u, fmaf(a[4], t, a[5])), P, I); }
}
static void normal(const float *pr, int n, float *restrict u, float *restrict t, float P, float I) {
    for (int j = 0; j < n; j++) {
        const float b = pr[2 * j], d = pr[2 * j + 1]; float *restrict v = j & 1 ? t : u, *restrict w = j & 1 ? u : t;
        TODOS v[i] = reduce(fmaf(w[i], w[i], fmaf(b, v[i], d)), P, I);
    }
    if (n & 1) TODOS { const float v = u[i]; u[i] = t[i]; t[i] = v; }
}
void evalua_rondas(const Rondas *r, int n, const double *x, const double *y, double *sal) {
    float u[G] __attribute__((aligned(64))), t[G] __attribute__((aligned(64))); const int p = (int)r->p;
    for (int i0 = 0; i0 < n; i0 += G) {
        const int m = imin(G, n - i0);
        TODOS { const int j = i0 + imin(i, m - 1); u[i] = (float)trunc(x[j]); t[i] = (float)trunc(y[j]); }
        for (int k = 0; k < r->nt; k++) { const Tramo2 *q = &r->t[k]; afin(q->ent, u, t, r->p, r->inv); normal(q->bd, q->np, u, t, r->p, r->inv); afin(q->sal, u, t, r->p, r->inv); }
        for (int i = 0; i < m; i++) { sal[2 * (i0 + i)] = (((int)u[i] % p) + p) % p; sal[2 * (i0 + i) + 1] = (((int)t[i] % p) + p) % p; }
    }
}
