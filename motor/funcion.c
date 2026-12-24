// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
#include "funcion.h"
#include <stdio.h>

#define FALLA(t) falla(&M->M, t)
static const char *const NOM[] = {"", "{", "}", "abs", "add", "and", "atan", "bitshift", "ceiling", "copy", "cos", "cvi", "cvr", "div", "dup", "eq", "exch", "exp",
    "false", "floor", "ge", "gt", "idiv", "if", "ifelse", "index", "le", "ln", "log", "lt", "mod", "mul", "ne", "neg", "not", "or", "pop",
    "roll", "round", "sin", "sqrt", "sub", "true", "truncate", "xor"};

static Ps *lee_ps(Motor *M, const uint8_t *t, size_t n, size_t *np) {
    VEC(Ps) v = {0}; const uint8_t *p = t, *fin = t + n; int prof = 0;
    static uint8_t tabla[4096]; static int hecha;         // dispersión de los nombres: la primera letra, la última y el largo
    #define CLAVE(p, l) (((unsigned)(p)[0] * 31u + (unsigned)(p)[(l) - 1] * 7u + (unsigned)(p)[(l) / 2] * 131u + (unsigned)(l) * 257u) & 4095u)
    if (!hecha) { for (int i = 3; i < PS_FIN; i++) { unsigned k = CLAVE((const uint8_t *)NOM[i], strlen(NOM[i])); while (tabla[k]) k = (k + 1) & 4095u; tabla[k] = (uint8_t)i; } hecha = 1; }
    for (;;) {
        while (p < fin && es_blanco(*p)) p++;
        if (p >= fin) break;
        if (*p == '%') { while (p < fin && *p != '\n' && *p != '\r') p++; continue; }
        if (*p == '{') { prof++; p++; EMPUJA(&M->M, v) = (Ps){PS_ABRE, 0, 0}; continue; }
        if (*p == '}') { if (--prof < 0) FALLA("función: llave de más"); p++; EMPUJA(&M->M, v) = (Ps){PS_CIERRA, 0, 0}; if (!prof) break; continue; }
        if ((uint8_t)(*p - '0') < 10 || *p == '-' || *p == '+' || *p == '.') {
            double d; const uint8_t *q = lee_numero(p, fin, &d); if (!q) FALLA("función: número raro");
            const int ent = !memchr(p, '.', (size_t)(q - p));
            if (q < fin && (*q == 'e' || *q == 'E' || *q == '#')) FALLA("función: número raro");
            EMPUJA(&M->M, v) = (Ps){PS_NUM, (uint8_t)ent, d}; p = q; continue;
        }
        const uint8_t *q = p; while (q < fin && *q >= 'a' && *q <= 'z') q++;
        const size_t l = (size_t)(q - p); if (!l || l > 8) FALLA("función: palabra rara");
        unsigned k = CLAVE(p, l); while (tabla[k] && (strlen(NOM[tabla[k]]) != l || memcmp(NOM[tabla[k]], p, l))) k = (k + 1) & 4095u;
        if (!tabla[k]) FALLA("función: operador que no existe");
        EMPUJA(&M->M, v) = (Ps){tabla[k], 0, 0}; p = q;
    }
    if (prof || !v.n || v.v[0].op != PS_ABRE) FALLA("función: llaves sin cerrar");
    *np = v.n;
    return v.v;
}

// ---- un trozo: ejecución con símbolos sobre un grafo sin nodos repetidos
typedef struct { Motor *M; VEC(Nodo) n; int32_t *disp; size_t nd; VEC(int32_t) p; int prof; VEC(int32_t) neg, pend; } Simb;   // neg: el nodo ya cambiado de signo, más 1, o 0
static double calcula(int op, double a, double b, double c);
static uint64_t mezcla64(uint64_t h) { h ^= h >> 33; h *= UINT64_C(0xff51afd7ed558ccd); h ^= h >> 33; h *= UINT64_C(0xc4ceb9fe1a85ec53); return h ^ (h >> 33); }
static uint64_t huella(const Nodo *n) { uint64_t k; memcpy(&k, &n->k, 8); return mezcla64(mezcla64(mezcla64((uint64_t)n->op * 1000003u + (uint32_t)n->a) + (uint32_t)n->b) + (uint32_t)n->c + mezcla64(k)); }
static int32_t nodo(Simb *S, Nodo n) {
    Motor *M = S->M;
    if ((S->n.n + 1) * 2 > S->nd) {
        S->nd = S->nd ? S->nd * 2 : 256; S->disp = pide0(&M->M, S->nd * 4); if (S->nd * 4 <= 1u << 20) memset(S->disp, 0, S->nd * 4);
        for (size_t i = 0; i < S->n.n; i++) { size_t h = huella(&S->n.v[i]) & (S->nd - 1); while (S->disp[h]) h = (h + 1) & (S->nd - 1); S->disp[h] = (int32_t)i + 1; }
    }
    size_t h = huella(&n) & (S->nd - 1);
    for (; S->disp[h]; h = (h + 1) & (S->nd - 1)) { const Nodo *m = &S->n.v[S->disp[h] - 1]; if (m->op == n.op && m->a == n.a && m->b == n.b && m->c == n.c && !memcmp(&m->k, &n.k, 8)) return S->disp[h] - 1; }
    if (S->n.n > 50000000) FALLA("función larguísima");
    EMPUJA(&M->M, S->n) = n; S->disp[h] = (int32_t)S->n.n;
    return (int32_t)S->n.n - 1;
}
static int32_t kte(Simb *S, double v, int logico) { return nodo(S, (Nodo){.op = F_CONST, .logico = (uint8_t)logico, .a = -1, .b = -1, .c = logico, .k = v}); }
static int es_k(Simb *S, int32_t a) { return S->n.v[a].op == F_CONST; }
static int32_t hace(Simb *S, int op, int32_t a, int32_t b, int32_t c);
// El cambio de signo entra en cada sumando. Cada nodo se cambia una sola vez: en un grafo donde cada suma usa dos veces la anterior, los caminos son
// 2^n y los nodos, n. Con pila propia: la cadena de sumas puede ser tan larga como la función.
static int32_t niega(Simb *S, int32_t a0) {
    Motor *M = S->M; const size_t base = S->pend.n; EMPUJA(&M->M, S->pend) = a0;
    while (S->pend.n > base) {
        const int32_t x = S->pend.v[S->pend.n - 1], *hecho; int32_t r; while (S->neg.n < S->n.n) EMPUJA(&M->M, S->neg) = 0;
        hecho = S->neg.v; if (hecho[x]) { S->pend.n--; continue; }
        const Nodo n = S->n.v[x];
        if (n.op == F_CONST) r = kte(S, -n.k, 0);
        else if (n.op == F_NEG) r = n.a;
        else if (n.op == F_ADD) {
            if (!hecho[n.a]) { EMPUJA(&M->M, S->pend) = n.a; continue; }
            if (!hecho[n.b]) { EMPUJA(&M->M, S->pend) = n.b; continue; }
            r = hace(S, F_ADD, hecho[n.a] - 1, hecho[n.b] - 1, -1);
        } else r = nodo(S, (Nodo){.op = F_NEG, .a = x, .b = -1, .c = -1});
        S->neg.v[x] = r + 1; S->pend.n--;
    }
    return S->neg.v[a0] - 1;
}
// Reescrituras que no cambian ni un bit (salvo el signo de un cero): a-b = a+(-b), -(a+b) = -a + -b, x+x = 2x, y no(a<b) = b<=a.
static int32_t hace(Simb *S, int op, int32_t a, int32_t b, int32_t c) {
    const Nodo *N = S->n.v; int log = op == F_LT || op == F_LE || op == F_EQ || op == F_NOT || op == F_Y || op == F_O || op == F_XO;
    if (op == F_SEL) { if (b == c) return b; if (es_k(S, a)) return N[a].k != 0 ? b : c; log = N[b].logico; }
    else if (es_k(S, a) && (b < 0 || es_k(S, b))) return kte(S, calcula(op, N[a].k, b < 0 ? 0 : N[b].k, 0), log);
    if (op == F_NEG) return niega(S, a);
    if (op == F_NOT) {
        if (N[a].op == F_NOT) return N[a].a;
        if (N[a].op == F_LT) return hace(S, F_LE, N[a].b, N[a].a, -1);
        if (N[a].op == F_LE) return hace(S, F_LT, N[a].b, N[a].a, -1);
    }
    if (op == F_ADD && a == b) return hace(S, F_MUL, kte(S, 2, 0), a, -1);
    if ((op == F_ADD || op == F_MUL || op == F_EQ || op == F_Y || op == F_O || op == F_XO || op == F_IY || op == F_IO || op == F_IXO) && a > b) { const int32_t t = a; a = b; b = t; }
    return nodo(S, (Nodo){.op = (uint8_t)op, .logico = (uint8_t)log, .a = a, .b = b, .c = c});
}
static int32_t saca(Simb *S) { Motor *M = S->M; if (!S->p.n) FALLA("función: pila vacía"); return S->p.v[--S->p.n]; }
static int32_t saca_num(Simb *S) { const int32_t a = saca(S); Motor *M = S->M; if (S->n.v[a].logico) FALLA("función: tipos"); return a; }
static void mete(Simb *S, int32_t a) { Motor *M = S->M; if (S->p.n >= 100) FALLA("función: pila llena"); EMPUJA(&M->M, S->p) = a; }
static int saca_ent(Simb *S) { Motor *M = S->M; const int32_t a = saca_num(S); if (!es_k(S, a) || S->n.v[a].k != trunc(S->n.v[a].k) || fabs(S->n.v[a].k) > 1e6) FALLA("función: índice que no es una constante"); return (int)S->n.v[a].k; }
static size_t cierra(const Ps *p, size_t i, size_t n) { int d = 0; for (; i < n; i++) { if (p[i].op == PS_ABRE) d++; else if (p[i].op == PS_CIERRA && !--d) return i; } return n; }

static void simula(Simb *S, const Ps *p, size_t n) {
    Motor *M = S->M; int32_t a, b;
    if (++S->prof > 40) FALLA("función: demasiadas llaves");
    for (size_t i = 0; i < n; i++) switch (p[i].op) {
        case PS_NUM: mete(S, kte(S, p[i].v, 0)); break;
        case PS_true: mete(S, kte(S, 1, 1)); break;
        case PS_false: mete(S, kte(S, 0, 1)); break;
        case PS_ABRE: {
            const size_t c1 = cierra(p, i, n); size_t c2 = 0; if (c1 + 1 >= n) FALLA("función: bloque suelto");
            if (p[c1 + 1].op == PS_ABRE) { c2 = cierra(p, c1 + 1, n); if (c2 + 1 >= n || p[c2 + 1].op != PS_ifelse) FALLA("función: bloque suelto"); } else if (p[c1 + 1].op != PS_if) FALLA("función: bloque suelto");
            const int32_t c = saca(S); if (!S->n.v[c].logico) FALLA("función: condición que no es lógica");
            int32_t t[100], u[100]; const size_t k = S->p.n; memcpy(t, S->p.v, k * 4);
            simula(S, p + i + 1, c1 - i - 1); const size_t k1 = S->p.n; memcpy(u, S->p.v, k1 * 4);
            S->p.n = 0; for (size_t j = 0; j < k; j++) mete(S, t[j]);
            if (c2) simula(S, p + c1 + 2, c2 - c1 - 2);
            if (S->p.n != k1) FALLA("función: las ramas dejan pilas distintas");
            for (size_t j = 0; j < k1; j++) { if (S->n.v[u[j]].logico != S->n.v[S->p.v[j]].logico) FALLA("función: tipos"); S->p.v[j] = hace(S, F_SEL, c, u[j], S->p.v[j]); }
            i = (c2 ? c2 : c1) + 1; break;
        }
        #define UNO(X) a = saca_num(S); mete(S, hace(S, X, a, -1, -1)); break
        #define DOS(X) b = saca_num(S); a = saca_num(S); mete(S, hace(S, X, a, b, -1)); break
        case PS_abs: UNO(F_ABS);
        case PS_ceiling: UNO(F_TECHO);
        case PS_floor: UNO(F_SUELO);
        case PS_round: UNO(F_REDON);
        case PS_truncate: case PS_cvi: UNO(F_TRUNC);
        case PS_cvr: a = saca_num(S); mete(S, a); break;
        case PS_cos: UNO(F_COS);
        case PS_sin: UNO(F_SIN);
        case PS_sqrt: UNO(F_SQRT);
        case PS_ln: UNO(F_LN);
        case PS_log: UNO(F_LOG);
        case PS_neg: UNO(F_NEG);
        case PS_add: DOS(F_ADD);
        case PS_mul: DOS(F_MUL);
        case PS_sub: b = saca_num(S); a = saca_num(S); b = hace(S, F_NEG, b, -1, -1); mete(S, hace(S, F_ADD, a, b, -1)); break;
        case PS_div: DOS(F_DIV);
        case PS_idiv: DOS(F_IDIV);
        case PS_mod: DOS(F_MOD);
        case PS_atan: DOS(F_ATAN);
        case PS_exp: DOS(F_EXP);
        case PS_bitshift: DOS(F_DESP);
        case PS_lt: DOS(F_LT);
        case PS_le: DOS(F_LE);
        case PS_gt: b = saca_num(S); a = saca_num(S); mete(S, hace(S, F_LT, b, a, -1)); break;
        case PS_ge: b = saca_num(S); a = saca_num(S); mete(S, hace(S, F_LE, b, a, -1)); break;
        case PS_eq: case PS_ne: b = saca(S); a = saca(S); a = hace(S, F_EQ, a, b, -1); mete(S, p[i].op == PS_ne ? hace(S, F_NOT, a, -1, -1) : a); break;
        case PS_not: a = saca(S); mete(S, hace(S, S->n.v[a].logico ? F_NOT : F_INOT, a, -1, -1)); break;
        case PS_and: case PS_or: case PS_xor: {
            b = saca(S); a = saca(S); const int l = S->n.v[a].logico; if (l != S->n.v[b].logico) FALLA("función: tipos");
            mete(S, hace(S, p[i].op == PS_and ? (l ? F_Y : F_IY) : p[i].op == PS_or ? (l ? F_O : F_IO) : (l ? F_XO : F_IXO), a, b, -1)); break;
        }
        case PS_dup: a = saca(S); mete(S, a); mete(S, a); break;
        case PS_pop: saca(S); break;
        case PS_exch: b = saca(S); a = saca(S); mete(S, b); mete(S, a); break;
        case PS_copy: { const int k = saca_ent(S); if (k < 0 || (size_t)k > S->p.n) FALLA("función: copy"); const size_t h = S->p.n - (size_t)k; for (int j = 0; j < k; j++) mete(S, S->p.v[h + (size_t)j]); break; }
        case PS_index: { const int k = saca_ent(S); if (k < 0 || (size_t)k >= S->p.n) FALLA("función: index"); mete(S, S->p.v[S->p.n - 1 - (size_t)k]); break; }
        case PS_roll: {
            int j = saca_ent(S); const int k = saca_ent(S); if (k < 0 || (size_t)k > S->p.n) FALLA("función: roll");
            if (!k) break;
            j = ((j % k) + k) % k; int32_t t[100], *q = S->p.v + S->p.n - (size_t)k; memcpy(t, q, (size_t)k * 4); for (int m = 0; m < k; m++) q[(m + j) % k] = t[m];
            break;
        }
        default: FALLA("función: operador fuera de sitio");
    }
    S->prof--;
}

// Compila órdenes que parten de una pila de `nent` valores (los de `logica` son lógicos).
static Trozo *compila(Motor *M, const Ps *p, size_t n, int nent, const uint8_t *logica) {
    Simb S = {.M = M}; Trozo *t = pide0(&M->M, sizeof *t);
    for (int i = 0; i < nent; i++) mete(&S, nodo(&S, (Nodo){.op = F_ENT, .logico = logica[i], .a = i, .b = -1, .c = -1}));
    simula(&S, p, n);
    t->nent = nent; t->nsal = (int)S.p.n; t->logica = pide(&M->M, S.p.n + 1);
    // Se renumera por orden de uso desde las salidas: la forma normal no depende de en qué orden se escribió, solo de qué se calcula.
    const size_t N = S.n.n; int32_t *nu = pide(&M->M, N * 4 + 4); memset(nu, 255, N * 4); VEC(int32_t) pila = {0}; Nodo *f = pide(&M->M, N * sizeof *f + 64); size_t nf = 0;
    for (size_t s = 0; s < S.p.n; s++) {
        t->logica[s] = S.n.v[S.p.v[s]].logico; EMPUJA(&M->M, pila) = S.p.v[s];
        while (pila.n) {
            const int32_t x = pila.v[pila.n - 1]; Nodo m = S.n.v[x]; if (nu[x] >= 0) { pila.n--; continue; }
            const int hoja = m.op == F_ENT || m.op == F_CONST; int falta = 0;
            if (!hoja) { const int32_t h[3] = {m.c, m.b, m.a}; for (int j = 0; j < 3; j++) if (h[j] >= 0 && nu[h[j]] < 0) { EMPUJA(&M->M, pila) = h[j]; falta = 1; } }
            if (falta) continue;
            if (!hoja) { m.a = m.a < 0 ? -1 : nu[m.a]; m.b = m.b < 0 ? -1 : nu[m.b]; m.c = m.c < 0 ? -1 : nu[m.c]; }
            nu[x] = (int32_t)nf; f[nf++] = m; pila.n--;
        }
    }
    t->nn = nf; t->n = f; t->raiz = pide(&M->M, S.p.n * 4 + 4);
    for (size_t s = 0; s < S.p.n; s++) t->raiz[s] = nu[S.p.v[s]];
    // Registros: 0..nent-1 las entradas (de solo lectura), después los de trabajo, al final las constantes.
    int32_t *uso = pide(&M->M, nf * 4 + 4), *reg = pide(&M->M, nf * 4 + 4); VEC(int32_t) libre = {0}; const int base = imax(nent, t->nsal); int nr = base;
    for (size_t i = 0; i < nf; i++) { uso[i] = -1; if (f[i].op != F_ENT && f[i].op != F_CONST) { const int32_t h[3] = {f[i].a, f[i].b, f[i].c}; for (int j = 0; j < 3; j++) if (h[j] >= 0) uso[h[j]] = (int32_t)i; } }
    for (int s = 0; s < t->nsal; s++) uso[t->raiz[s]] = INT32_MAX;
    // Una salida se escribe ya en su casilla si, para cuando se calcula, nadie más va a leer la entrada que había en ella.
    int32_t *sitio = pide(&M->M, nf * 4 + 4), *ent = pide(&M->M, (size_t)base * 4 + 4); memset(sitio, 255, nf * 4); memset(ent, 255, (size_t)base * 4);
    for (size_t i = 0; i < nf; i++) if (f[i].op == F_ENT) ent[f[i].a] = (int32_t)i;
    for (int s = 0; s < t->nsal; s++) { const int32_t x = t->raiz[s]; if (f[x].op != F_ENT && f[x].op != F_CONST && sitio[x] < 0 && (ent[s] < 0 || uso[ent[s]] <= x)) sitio[x] = s; }
    size_t nk = 0; for (size_t i = 0; i < nf; i++) nk += f[i].op == F_CONST;
    t->k = pide(&M->M, nk * 8 + 8); t->ins = pide(&M->M, nf * sizeof(Ins) + 64);
    for (size_t i = 0; i < nf; i++) {
        if (f[i].op == F_ENT) { reg[i] = f[i].a; continue; }
        if (f[i].op == F_CONST) { reg[i] = -1 - (int32_t)t->nk; t->k[t->nk++] = f[i].k; continue; }
        const int32_t h[3] = {f[i].a, f[i].b, f[i].c};
        const int32_t d = sitio[i] >= 0 ? sitio[i] : libre.n ? libre.v[--libre.n] : nr++;
        for (int j = 0; j < 3; j++) if (h[j] >= 0 && uso[h[j]] == (int32_t)i && reg[h[j]] >= base && !(j && h[j] == h[0]) && !(j == 2 && h[2] == h[1])) EMPUJA(&M->M, libre) = reg[h[j]];
        reg[i] = d; t->ins[t->ni++] = (Ins){f[i].op, d, h[0] < 0 ? 0 : reg[h[0]], h[1] < 0 ? 0 : reg[h[1]], h[2] < 0 ? 0 : reg[h[2]]};
    }
    t->rk = nr; t->nreg = nr + (int)nk; t->sal = pide(&M->M, (size_t)t->nsal * 4 + 4);
    #define FIJA(r) if ((r) < 0) (r) = t->rk + (-1 - (r))
    for (size_t i = 0; i < t->ni; i++) { FIJA(t->ins[i].a); FIJA(t->ins[i].b); FIJA(t->ins[i].c); }
    for (int s = 0; s < t->nsal; s++) { t->sal[s] = reg[t->raiz[s]]; FIJA(t->sal[s]); }
    return t;
}
static uint64_t huella_de(const Trozo *t) {
    uint64_t h = mezcla64((uint64_t)t->nent * 1000003u + (uint64_t)t->nsal); for (int i = 0; i < t->nsal; i++) h = mezcla64(h + (uint32_t)t->raiz[i]);
    for (size_t i = 0; i < t->nn; i++) h = mezcla64(h + huella(&t->n[i]) + t->n[i].logico);
    return h;
}
// Los trozos ya vistos, por su huella: buscarlos uno a uno es cuadrático en cuanto hay muchos distintos.
typedef struct { uint32_t *v; size_t n, cap; } Indice;   // casillas: número + 1; el que busca compara
static void hueco_en(Motor *M, Indice *x, const uint64_t *h) {   // sitio para uno más; h[i]: la huella del número i
    if ((x->n + 1) * 2 <= x->cap) return;
    const size_t c = x->cap ? x->cap * 2 : 64; uint32_t *v = pide0(&M->M, c * 4);
    for (size_t i = 0; i < x->n; i++) { size_t j = h[i] & (c - 1); while (v[j]) j = (j + 1) & (c - 1); v[j] = (uint32_t)i + 1; }
    x->v = v; x->cap = c;
}
static int mismo(const Trozo *a, const Trozo *b) {
    if (a->nent != b->nent || a->nsal != b->nsal || a->nn != b->nn || memcmp(a->raiz, b->raiz, (size_t)a->nsal * 4)) return 0;
    for (size_t i = 0; i < a->nn; i++) { const Nodo *x = &a->n[i], *y = &b->n[i]; if (x->op != y->op || x->logico != y->logico || x->a != y->a || x->b != y->b || x->c != y->c || memcmp(&x->k, &y->k, 8)) return 0; }
    return 1;
}
// ¿La casilla s es un contador? Solo se suma una constante o se cambia por algo que no depende de ella, y nadie más la mira.
static int depende(const Trozo *t, int32_t x, int s, uint8_t *v) {   // v: 0 sin ver; en los dos bits de abajo, 1 no, 2 sí
    if (x < 0) return 0;
    if (v[x]) return (v[x] & 3) == 2;
    const Nodo *n = &t->n[x]; int r;
    if (n->op == F_ENT) r = n->a == s; else if (n->op == F_CONST) r = 0; else r = depende(t, n->a, s, v) | depende(t, n->b, s, v) | depende(t, n->c, s, v);
    v[x] = r ? 2 : 1; return r;
}
static int afin(const Trozo *t, int32_t x, int s, uint8_t *v);
static int afin_(const Trozo *t, int32_t x, int s, uint8_t *v) {
    const Nodo *n = &t->n[x];
    if (n->op == F_ENT) return 1;
    if (n->op == F_ADD) {
        #define ENTERA(x) (t->n[x].op == F_CONST && t->n[x].k == trunc(t->n[x].k) && fabs(t->n[x].k) < 1e6)
        return (ENTERA(n->a) && afin(t, n->b, s, v)) || (ENTERA(n->b) && afin(t, n->a, s, v));
    }
    if (n->op == F_SEL) return !depende(t, n->a, s, v) && afin(t, n->b, s, v) && afin(t, n->c, s, v);
    return 0;
}
static int afin(const Trozo *t, int32_t x, int s, uint8_t *v) {   // lo ya mirado, en los bits 4 (sí) y 8 (no): dos ramas que parten del mismo valor lo miran dos veces
    if (!depende(t, x, s, v)) return 1;
    if (!(v[x] & 12)) v[x] |= afin_(t, x, s, v) ? 4 : 8;
    return v[x] & 4;
}
static int contador(Motor *M, const Trozo *t, int s) {
    if (t->nn > 4000) return 0;
    uint8_t *v = pide0(&M->M, t->nn + 1);
    for (int i = 0; i < t->nsal; i++) if (i == s ? !afin(t, t->raiz[i], s, v) : depende(t, t->raiz[i], s, v)) return 0;
    return 1;
}
static void carga_ps(Motor *M, Funcion *f, pdf_obj *o) {
    fz_buffer *b = pdf_load_stream(M->ctx, o); unsigned char *t; EMPUJA(&M->M, M->bufs) = b; const size_t nt = fz_buffer_storage(M->ctx, b, &t);
    size_t n; const Ps *p = lee_ps(M, t, nt, &n); p++; n -= 2; f->ops = n;
    VEC(Trozo *) tr = {0}; VEC(int32_t) id = {0}; uint8_t log[100] = {0}; int prof = f->nent;
    if ((M->rutas & R_RONDAS) && f->nent == 2 && (f->rondas = busca_rondas(M, p, n, f))) { const size_t k = rondas_fin(f->rondas); p += k; n -= k; prof = 2; }
    // Se corta detrás de cada `if` de fuera. Trozos con las mismas órdenes se compilan una vez.
    size_t nif = 0; for (size_t i = 0, d = 0; i < n; i++) { if (p[i].op == PS_ABRE) d++; else if (p[i].op == PS_CIERRA) d--; else if (!d && (p[i].op == PS_if || p[i].op == PS_ifelse)) nif++; }
    const int cortar = nif >= 8 && (M->rutas & R_BUCLE); size_t ini = 0;
    VEC(struct { size_t i, n; int id, prof; }) visto = {0}; VEC(uint64_t) hv = {0}, ht = {0}; Indice xv = {0}, xt = {0};
    for (size_t i = 0, d = 0; i <= n; i++) {
        if (i < n) { if (p[i].op == PS_ABRE) d++; else if (p[i].op == PS_CIERRA) d--; if (!cortar || d || (p[i].op != PS_if && p[i].op != PS_ifelse)) continue; } else if (ini == n && tr.n) break;
        const size_t fin = i < n ? i + 1 : n; uint64_t h = (uint64_t)prof;
        for (size_t j = ini; j < fin; j++) { uint64_t k; memcpy(&k, &p[j].v, 8); h = mezcla64(h * 31 + p[j].op + k); }
        for (int j = 0; j < prof; j++) h = h * 3 + log[j];
        int este = -1; h = mezcla64(h); hueco_en(M, &xv, hv.v); size_t cv = h & (xv.cap - 1);
        for (; xv.v[cv] && este < 0; cv = (cv + 1) & (xv.cap - 1)) { const size_t j = xv.v[cv] - 1; if (hv.v[j] != h || visto.v[j].n != fin - ini || visto.v[j].prof != prof) continue;
            int ig = 1; for (size_t k = 0; k < fin - ini && ig; k++) { const Ps *a = &p[ini + k], *c = &p[visto.v[j].i + k]; ig = a->op == c->op && !memcmp(&a->v, &c->v, 8); }
            if (ig) este = visto.v[j].id;
        }
        if (este < 0) {
            Trozo *t1 = compila(M, p + ini, fin - ini, prof, log); const uint64_t g = huella_de(t1); hueco_en(M, &xt, ht.v); size_t ct = g & (xt.cap - 1);
            while (xt.v[ct] && !(ht.v[xt.v[ct] - 1] == g && mismo(tr.v[xt.v[ct] - 1], t1))) ct = (ct + 1) & (xt.cap - 1);
            if (xt.v[ct]) este = (int)xt.v[ct] - 1;
            else { este = (int)tr.n; EMPUJA(&M->M, tr) = t1; EMPUJA(&M->M, ht) = g; xt.v[ct] = (uint32_t)++xt.n; }
            size_t j = visto.n; (void)EMPUJA(&M->M, visto); visto.v[j].i = ini; visto.v[j].n = fin - ini; visto.v[j].id = este; visto.v[j].prof = prof;
            EMPUJA(&M->M, hv) = h; xv.v[cv] = (uint32_t)++xv.n;
        }
        EMPUJA(&M->M, id) = este; prof = tr.v[este]->nsal; memcpy(log, tr.v[este]->logica, (size_t)prof); ini = fin;
        if (i >= n) break;
    }
    if (prof < f->nsal) FALLA("función: faltan salidas");
    for (int i = prof - f->nsal; i < prof; i++) if (log[i]) FALLA("función: salida lógica");
    // Repeticiones con periodo de 1 a 4 trozos.
    f->t = pide(&M->M, id.n * sizeof *f->t + 8); f->nt = (int)id.n; for (size_t i = 0; i < id.n; i++) f->t[i] = tr.v[id.v[i]];
    VEC(Vuelta) v = {0};
    for (size_t i = 0; i < id.n;) {
        size_t mejor = 1, per = 1;
        for (size_t q = 1; q <= 4 && i + q <= id.n; q++) { size_t k = i + q; while (k < id.n && id.v[k] == id.v[k - q]) k++; const size_t r = (k - i) / q; if (r >= 4 && r * q > mejor * per) { mejor = r; per = q; } }
        Vuelta w = {.ini = (int)i, .per = (int)per, .veces = (int64_t)mejor}; const Trozo *a = f->t[i];
        if (mejor >= 4 && a->nent == f->t[i + per - 1]->nsal && a->nent <= 64) {
            for (int s = 0; s < a->nent; s++) { w.cont[s] = 1; for (size_t q = 0; q < per; q++) if (f->t[i + q]->nent != a->nent || !contador(M, f->t[i + q], s)) { w.cont[s] = 0; break; } w.hay_cont |= w.cont[s]; }
            f->bucles++;
        }
        EMPUJA(&M->M, v) = w; i += mejor * per;
    }
    f->v = v.v; f->nv = (int)v.n;
    for (int i = 0; i < f->nt; i++) { f->maxreg = imax(f->maxreg, f->t[i]->nreg); f->maxpila = imax(f->maxpila, imax(f->t[i]->nent, f->t[i]->nsal)); }
    // Si caben, cada trozo distinto tiene sus constantes en su sitio y se ponen una sola vez.
    size_t tk = 0; int obra = 0; for (size_t i = 0; i < tr.n; i++) { tk += tr.v[i]->nk; obra = imax(obra, tr.v[i]->rk); }
    if (tk <= 1024) {
        f->fijas = 1; f->nd = (int)tr.n; f->dis = tr.v; int32_t r = obra;
        for (size_t i = 0; i < tr.n; i++) {
            Trozo *t = tr.v[i]; const int32_t m = r - t->rk, k0 = t->rk;
            #define MUEVE(q) if ((q) >= k0) (q) += m
            for (size_t j = 0; j < t->ni; j++) { MUEVE(t->ins[j].a); MUEVE(t->ins[j].b); MUEVE(t->ins[j].c); }
            for (int j = 0; j < t->nsal; j++) MUEVE(t->sal[j]);
            t->rk = r; r += (int32_t)t->nk;
        }
        f->maxreg = imax(f->maxreg, r);
    }
    cronica("función: %zu órdenes, %d trozos (%zu distintos), %d tandas, %d repetidas%s", f->ops, f->nt, tr.n, f->nv, f->bucles, f->rondas ? ", con rondas" : "");
}

// ---- evaluación
static const double GR = M_PI / 180;
static double seno(double g) { g = fmod(g, 360); if (g == 0 || g == 180 || g == -180) return 0; if (g == 90 || g == -270) return 1; if (g == 270 || g == -90) return -1; return sin(g * GR); }
static double coseno(double g) { g = fabs(fmod(g, 360)); if (g == 0) return 1; if (g == 90 || g == 270) return 0; if (g == 180) return -1; return cos(g * GR); }
static double arco(double a, double b) { double g = atan2(a, b) / GR; return g < 0 ? g + 360 : g; }
static int32_t ent32(double v) { return v >= -2147483648.0 && v <= 2147483647.0 ? (int32_t)v : 0; }
static double desplaza(double a, double b) { const uint32_t u = (uint32_t)ent32(a); const int k = ent32(b); return (double)(int32_t)(k <= -32 || k >= 32 ? 0 : k >= 0 ? u << k : u >> -k); }
static double resto(double a, double b) { a = trunc(a); b = trunc(b); return b != 0 ? a - trunc(a / b) * b : 0; }
static double calcula(int op, double a, double b, double c) {
    switch (op) {
    case F_ADD: return a + b; case F_MUL: return a * b; case F_NEG: return -a; case F_DIV: return a / b; case F_IDIV: b = trunc(b); return b != 0 ? trunc(trunc(a) / b) : 0; case F_MOD: return resto(a, b);
    case F_LT: return a < b; case F_LE: return a <= b; case F_EQ: return a == b; case F_NOT: return a == 0; case F_Y: return a != 0 && b != 0; case F_O: return a != 0 || b != 0; case F_XO: return (a != 0) != (b != 0);
    case F_INOT: return ~ent32(a); case F_IY: return ent32(a) & ent32(b); case F_IO: return ent32(a) | ent32(b); case F_IXO: return ent32(a) ^ ent32(b); case F_DESP: return desplaza(a, b);
    case F_SEL: return a != 0 ? b : c; case F_ABS: return fabs(a); case F_SQRT: return sqrt(a); case F_SIN: return seno(a); case F_COS: return coseno(a); case F_ATAN: return arco(a, b);
    case F_EXP: return pow(a, b); case F_LN: return log(a); case F_LOG: return log10(a); case F_TRUNC: return trunc(a); case F_SUELO: return floor(a); case F_TECHO: return ceil(a); case F_REDON: return floor(a + 0.5);
    }
    return 0;
}
typedef double Lote[LOTE] __attribute__((aligned(64)));
// Seno en grados, sin saltos. La reducción g - 90k es exacta (|r| <= 45 y k pequeño: cabe en un doble); después, Taylor en [-pi/4, pi/4].
static inline double seno_v(double g, double mas) {
    const double k = floor(g * (1. / 90) + 0.5), r = __builtin_fma(-90, k, g) * GR, z = r * r, k1 = k + mas, q = k1 - 4 * floor(k1 * 0.25);
    #define F __builtin_fma
    const double s = F(z * r, F(z, F(z, F(z, F(z, F(z, F(z, F(z, 1. / 355687428096000, -1. / 1307674368000), 1. / 6227020800), -1. / 39916800), 1. / 362880), -1. / 5040), 1. / 120), -1. / 6), r);
    const double c = F(z, F(z, F(z, F(z, F(z, F(z, F(z, F(z, F(z, -1. / 6402373705728000, 1. / 20922789888000), -1. / 87178291200), 1. / 479001600), -1. / 3628800), 1. / 40320), -1. / 720), 1. / 24), -0.5), 1);
    #undef F
    const double v = q == 1 || q == 3 ? c : s; return q >= 2 ? -v : v;
}
// Ejecuta el trozo en su sitio: la pila son los registros 0, 1, 2… `m`, carriles vivos, redondeado a 8.
static void corre(const Trozo *t, Lote *r, int m) {
    m = (m + 7) & ~7;
    for (size_t i = 0; i < t->ni; i++) {
        const Ins s = t->ins[i]; double *d = __builtin_assume_aligned(r[s.d], 64); const double *a = __builtin_assume_aligned(r[s.a], 64), *b = __builtin_assume_aligned(r[s.b], 64), *c = __builtin_assume_aligned(r[s.c], 64);
        #ifdef __clang__
        #define SIN_CRUCES _Pragma("clang loop vectorize(assume_safety)")
        #else
        #define SIN_CRUCES _Pragma("GCC ivdep")
        #endif
        #define CADA(e) SIN_CRUCES for (int k = 0; k < (m & ~7); k++) d[k] = (e); break
        switch (s.op) {
        case F_ADD: CADA(a[k] + b[k]);
        case F_MUL: CADA(a[k] * b[k]);
        case F_NEG: CADA(-a[k]);
        case F_DIV: CADA(a[k] / b[k]);
        case F_LT: CADA(a[k] < b[k] ? 1. : 0.);
        case F_LE: CADA(a[k] <= b[k] ? 1. : 0.);
        case F_SEL: CADA(a[k] != 0 ? b[k] : c[k]);
        case F_ABS: CADA(fabs(a[k]));
        case F_SQRT: CADA(sqrt(a[k]));
        case F_TRUNC: CADA(trunc(a[k]));
        case F_SUELO: CADA(floor(a[k]));
        case F_MOD: CADA(resto(a[k], b[k]));
        case F_SIN: case F_COS: {
            int raro = 0; for (int k = 0; k < (m & ~7); k++) raro |= !(fabs(a[k]) < 1e12);
            if (raro) { for (int k = 0; k < m; k++) d[k] = s.op == F_SIN ? seno(a[k]) : coseno(a[k]); break; }
            const double mas = s.op == F_COS; CADA(seno_v(a[k], mas));
        }
        default: CADA(calcula(s.op, a[k], b[k], c[k]));
        }
    }
    int nc = 0, de[100];                                  // lo que no se ha podido escribir ya en su casilla
    for (int s = 0; s < t->nsal; s++) if (t->sal[s] != s) de[nc++] = s;
    if (nc == 1) memcpy(r[de[0]], r[t->sal[de[0]]], (size_t)m * 8);
    else if (nc) { Lote q[100]; for (int j = 0; j < nc; j++) memcpy(q[j], r[t->sal[de[j]]], (size_t)m * 8); for (int j = 0; j < nc; j++) memcpy(r[de[j]], q[j], (size_t)m * 8); }
}
static void pon_ktes(const Trozo *t, Lote *r) { for (size_t i = 0; i < t->nk; i++) for (int k = 0; k < LOTE; k++) r[(size_t)t->rk + i][k] = t->k[i]; }
static void una_vuelta(const Funcion *f, const Vuelta *w, Lote *r, int m) { for (int j = 0; j < w->per; j++) { const Trozo *t = f->t[w->ini + j]; if (!f->fijas) pon_ktes(t, r); corre(t, r, m); } }
// Una tanda repetida `veces` veces. El estado de un píxel es función del anterior: si vuelve a uno que ya tuvo, lo que queda se sabe.
// Se mira cada PASO vueltas; todo ciclo encontrado es múltiplo de PASO, así que a todos les falta al final el mismo pico, veces % PASO.
// Los contadores no entran en la comparación: avanzan lo mismo en cada ciclo, y con enteros la cuenta es exacta.
// Los carriles que acaban se rellenan con otros píxeles. P: pila de los n píxeles, una casilla detrás de otra.
static void tanda(const Funcion *f, const Vuelta *w, Lote *r, Lote *g, double *P, size_t N, int n) {
    enum { PASO = 16 };
    const int ne = f->t[w->ini]->nent, pico = (int)(w->veces % PASO); const int64_t lleno = w->veces - pico;
    Lote *c1 = g + ne, *ex = c1 + ne; int id[LOTE], fase[LOTE], m = 0, sig = 0; int64_t i[LOTE], gi[LOTE], prox[LOTE], lam[LOTE], hasta[LOTE]; uint64_t dis[LOTE];
    while (lleno) {
        for (; m < LOTE && sig < n; m++, sig++) { id[m] = sig; fase[m] = 0; i[m] = gi[m] = 0; prox[m] = PASO; hasta[m] = lleno; for (int s = 0; s < ne; s++) { r[s][m] = g[s][m] = P[(size_t)s * N + (size_t)sig]; ex[s][m] = 0; } }
        if (!m) break;
        for (int k = 0; k < PASO; k++) una_vuelta(f, w, r, m);
        memset(dis, 0, sizeof dis);
        for (int s = 0; s < ne; s++) if (!w->cont[s]) { const uint64_t *a = (const uint64_t *)(void *)r[s], *b = (const uint64_t *)(void *)g[s]; for (int k = 0; k < LOTE; k++) dis[k] |= a[k] ^ b[k]; }
        for (int k = m - 1; k >= 0; k--) {
            i[k] += PASO;
            if (fase[k] == 0 && !dis[k] && i[k] < lleno) {
                lam[k] = i[k] - gi[k]; fase[k] = 1; int quieto = 1; for (int s = 0; s < ne; s++) { c1[s][k] = r[s][k]; quieto &= !memcmp(&r[s][k], &g[s][k], 8); }
                if (quieto) hasta[k] = i[k]; else if (i[k] + lam[k] < lleno) hasta[k] = i[k] + lam[k]; else fase[k] = 3;
            } else if (fase[k] == 1 && i[k] == hasta[k]) {   // una vuelta más al ciclo: así avanzan los contadores
                const int64_t queda = lleno - i[k], v = queda / lam[k]; int bien = 1; fase[k] = 3;
                for (int s = 0; s < ne; s++) if (w->cont[s]) { const double a = c1[s][k], b = r[s][k], e = (b - a) * (double)v; bien &= a == b || (a == trunc(a) && fabs(a) < 1e15 && fabs(b) < 1e15 && fabs(e) < 1e15); }
                if (bien) { for (int s = 0; s < ne; s++) if (w->cont[s]) ex[s][k] = r[s][k] == c1[s][k] ? 0 : (r[s][k] - c1[s][k]) * (double)v; hasta[k] = i[k] + queda % lam[k]; } else hasta[k] = lleno;
            }
            if (i[k] >= hasta[k]) {
                for (int s = 0; s < ne; s++) P[(size_t)s * N + (size_t)id[k]] = ex[s][k] != 0 ? r[s][k] + ex[s][k] : r[s][k];
                if (sig < n) { id[k] = sig; fase[k] = 0; i[k] = gi[k] = 0; prox[k] = PASO; hasta[k] = lleno; for (int s = 0; s < ne; s++) { r[s][k] = g[s][k] = P[(size_t)s * N + (size_t)sig]; ex[s][k] = 0; } sig++; }
                else if (--m != k) { id[k] = id[m]; fase[k] = fase[m]; i[k] = i[m]; gi[k] = gi[m]; prox[k] = prox[m]; lam[k] = lam[m]; hasta[k] = hasta[m]; for (int s = 0; s < ne; s++) { r[s][k] = r[s][m]; g[s][k] = g[s][m]; c1[s][k] = c1[s][m]; ex[s][k] = ex[s][m]; } }
            } else if (!fase[k] && i[k] >= prox[k]) { gi[k] = i[k]; prox[k] = i[k] * 2; for (int s = 0; s < ne; s++) g[s][k] = r[s][k]; }
        }
    }
    if (pico) for (int a = 0; a < n; a += LOTE) {
        const int l = imin(LOTE, n - a); for (int s = 0; s < ne; s++) memcpy(r[s], P + (size_t)s * N + a, (size_t)l * 8);
        for (int k = l; k < ((l + 7) & ~7); k++) for (int s = 0; s < ne; s++) r[s][k] = r[s][0];
        for (int k = 0; k < pico; k++) una_vuelta(f, w, r, l);
        for (int s = 0; s < ne; s++) memcpy(P + (size_t)s * N + a, r[s], (size_t)l * 8);
    }
}
static void evalua_ps(const Funcion *f, int n, const double *x, const double *y, float *sal) {
    const size_t mp = (size_t)f->maxpila + 2, N = ((size_t)n + 7) & ~(size_t)7, tot = (size_t)f->maxreg + 2 + mp * 3; Lote *r = aligned_alloc(64, tot * sizeof(Lote)); double *P = malloc(mp * N * 8 + 8), *ron = f->rondas ? aligned_alloc(64, ((size_t)n + 64) * 16) : NULL;
    if (!r || !P || (f->rondas && !ron)) { memset(sal, 0, (size_t)n * (size_t)f->nsal * 4); free(r); free(P); free(ron); return; }
    memset(r, 0, tot * sizeof(Lote)); if (f->fijas) for (int i = 0; i < f->nd; i++) pon_ktes(f->dis[i], r);
    if (ron) { evalua_rondas(f->rondas, n, x, y, ron); for (int i = 0; i < n; i++) { P[i] = ron[2 * i]; P[N + (size_t)i] = ron[2 * i + 1]; } }
    else { memcpy(P, x, (size_t)n * 8); if (f->nent > 1) for (int i = 0; i < n; i++) P[N + (size_t)i] = y ? y[i] : 0; }
    for (int v = 0; v < f->nv;) {
        if (f->v[v].veces > 1) { tanda(f, &f->v[v], r, r + f->maxreg + 1, P, N, n); v++; continue; }
        int h = v; while (h < f->nv && f->v[h].veces == 1) h++;   // las sueltas seguidas, de un tirón por lote
        const int e = f->t[f->v[v].ini]->nent, z = f->t[f->v[h - 1].ini + f->v[h - 1].per - 1]->nsal;
        for (int a = 0; a < n; a += LOTE) {
            const int l = imin(LOTE, n - a); for (int s = 0; s < e; s++) memcpy(r[s], P + (size_t)s * N + a, (size_t)l * 8);
            for (int k = v; k < h; k++) una_vuelta(f, &f->v[k], r, l);
            for (int s = 0; s < z; s++) memcpy(P + (size_t)s * N + a, r[s], (size_t)l * 8);
        }
        v = h;
    }
    const int ult = f->t[f->nt - 1]->nsal - f->nsal;
    for (int s = 0; s < f->nsal; s++) { const double a = f->ran[2 * s], b = f->ran[2 * s + 1], *q = P + (size_t)(ult + s) * N; for (int i = 0; i < n; i++) { double z = q[i]; z = z > a ? (z < b ? z : b) : a; sal[(size_t)i * (size_t)f->nsal + (size_t)s] = (float)z; } }
    free(r); free(P); free(ron);
}
static void evalua1(const Funcion *f, double x, float *s) {
    x = dmin(dmax(x, f->dom[0]), f->dom[1]);
    if (f->tipo == 2) { const double t = f->N == 1 ? x : pow(x, f->N); for (int k = 0; k < f->nsal; k++) { double v = f->c0[k] + t * (f->c1[k] - f->c0[k]); if (f->hay_ran) v = dmin(dmax(v, f->ran[2 * k]), f->ran[2 * k + 1]); s[k] = (float)v; } return; }
    if (f->tipo == 3) {
        int i = 0; while (i < f->k - 1 && x >= f->lim[i + 1]) i++;
        const double a = f->lim[i], b = f->lim[i + 1], e0 = f->cod[2 * i], e1 = f->cod[2 * i + 1]; evalua1(f->sub[i], b > a ? e0 + (x - a) * (e1 - e0) / (b - a) : e0, s); return;
    }
    evalua_ps(f, 1, &x, NULL, s);
}
void evalua(const Funcion *f, int n, const double *x, const double *y, float *sal) {
    if (f->tipo == 4) {
        double *t = malloc((size_t)n * 16 + 16); if (!t) return;
        for (int i = 0; i < n; i++) { t[i] = dmin(dmax(x[i], f->dom[0]), f->dom[1]); if (f->nent > 1) t[n + i] = dmin(dmax(y[i], f->dom[2]), f->dom[3]); }
        evalua_ps(f, n, t, t + n, sal); free(t);
    } else for (int i = 0; i < n; i++) evalua1(f, x[i], sal + (size_t)i * (size_t)f->nsal);
}
static Funcion *carga(Motor *M, pdf_obj *o, int nent, int nsal, int prof) {
    fz_context *ctx = M->ctx; const int num = pdf_to_num(ctx, o);
    // Las que van escritas en su sitio no tienen número: se reconocen por el objeto, que sigue vivo. Si no, listas compartidas unas dentro de otras son k^8.
    // Solo las de dentro de otra: las de fuera se leen una vez por uso, y apuntarlas haría cuadrático buscar entre miles distintas.
    const int apunta = num || prof;
    for (size_t i = 0; apunta && i < M->funs.n; i++) if ((num ? M->funs.v[i].num == num : M->funs.v[i].o == o) && M->funs.v[i].f->nent == nent && M->funs.v[i].f->nsal == nsal) return M->funs.v[i].f;
    if (prof > 8 || !pdf_is_dict(ctx, o)) FALLA("función rara");
    Funcion *f = pide0(&M->M, sizeof *f); pdf_obj *d = pdf_dict_gets(ctx, o, "Domain"), *r = pdf_dict_gets(ctx, o, "Range"), *q;
    f->tipo = pdf_to_int(ctx, pdf_dict_gets(ctx, o, "FunctionType")); f->nent = nent; f->nsal = nsal;
    if (pdf_array_len(ctx, d) != 2 * nent) FALLA("función: dominio");
    for (int i = 0; i < 2 * nent; i++) f->dom[i] = num_de(M, pdf_array_get(ctx, d, i));
    if (r) { if (pdf_array_len(ctx, r) != 2 * nsal) FALLA("función: rango"); f->hay_ran = 1; for (int i = 0; i < 2 * nsal; i++) f->ran[i] = num_de(M, pdf_array_get(ctx, r, i)); }
    if (f->tipo == 2 && nent == 1) {
        f->N = num_de(M, pdf_dict_gets(ctx, o, "N")); for (int i = 0; i < nsal; i++) f->c1[i] = 1;
        if ((q = pdf_dict_gets(ctx, o, "C0"))) { if (pdf_array_len(ctx, q) != nsal) FALLA("función: C0"); for (int i = 0; i < nsal; i++) f->c0[i] = num_de(M, pdf_array_get(ctx, q, i)); } else if (nsal != 1) FALLA("función: C0");
        if ((q = pdf_dict_gets(ctx, o, "C1"))) { if (pdf_array_len(ctx, q) != nsal) FALLA("función: C1"); for (int i = 0; i < nsal; i++) f->c1[i] = num_de(M, pdf_array_get(ctx, q, i)); } else if (nsal != 1) FALLA("función: C1");
    } else if (f->tipo == 3 && nent == 1) {
        q = pdf_dict_gets(ctx, o, "Functions"); f->k = pdf_array_len(ctx, q); if (f->k < 1 || f->k > 4096) FALLA("función: tramos");
        f->sub = pide(&M->M, (size_t)f->k * 8); f->lim = pide(&M->M, (size_t)(f->k + 1) * 8); f->cod = pide(&M->M, (size_t)f->k * 16);
        for (int i = 0; i < f->k; i++) f->sub[i] = carga(M, pdf_array_get(ctx, q, i), 1, nsal, prof + 1);
        q = pdf_dict_gets(ctx, o, "Bounds"); if (pdf_array_len(ctx, q) != f->k - 1) FALLA("función: límites"); f->lim[0] = f->dom[0]; f->lim[f->k] = f->dom[1]; for (int i = 1; i < f->k; i++) f->lim[i] = num_de(M, pdf_array_get(ctx, q, i - 1));
        q = pdf_dict_gets(ctx, o, "Encode"); if (pdf_array_len(ctx, q) != 2 * f->k) FALLA("función: Encode"); for (int i = 0; i < 2 * f->k; i++) f->cod[i] = num_de(M, pdf_array_get(ctx, q, i));
    } else if (f->tipo == 4 && f->hay_ran && pdf_is_stream(ctx, o)) carga_ps(M, f, o);
    else FALLA("función que dibuja la reserva");
    if (!apunta) return f;
    if (!num) EMPUJA(&M->M, M->objs) = pdf_keep_obj(ctx, o);
    const size_t i = M->funs.n; (void)EMPUJA(&M->M, M->funs); M->funs.v[i].num = num; M->funs.v[i].o = num ? NULL : o; M->funs.v[i].f = f;
    return f;
}
Funcion *carga_funcion(Motor *M, pdf_obj *o, int nent, int nsal) { if (nsal < 1 || nsal > 4) FALLA("función: salidas"); return carga(M, o, nent, nsal, 0); }
