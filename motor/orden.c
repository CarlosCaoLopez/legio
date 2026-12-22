// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Cada hilo empieza detrás de algo que parece un operador y acaba al llegar al principio del siguiente. Si el que viene
// de antes no acaba justo ahí, la suposición era falsa y ese tramo se vuelve a leer desde el sitio bueno: es la misma
// comprobación que en Deflate (Flate.trozos_ok vale para cualquier lector que avance por estados).
#include "orden.h"
#include "inflar.h"
#include "../gen/cose.h"
#include <sys/mman.h>

size_t ORDEN_TROZO = 1u << 20;
static const double DIEZ[] = {1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19};

EN_LINEA const uint8_t *numero(const uint8_t *p, const uint8_t *fin, double *v) {
    int neg = 0, dec = 0, cif = 0; uint64_t m = 0;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    for (; p < fin && (uint8_t)(*p - '0') < 10; p++, cif++) { if (RARO(m >= UINT64_C(1000000000000000000))) goto largo; m = m * 10 + (uint64_t)(*p - '0'); }
    if (p < fin && *p == '.') for (p++; p < fin && (uint8_t)(*p - '0') < 10; p++, cif++) {
        if (RARO(m >= UINT64_C(100000000000000000))) { while (p < fin && (uint8_t)(*p - '0') < 10) p++; break; }   // 18 cifras: lo demás no cuenta
        m = m * 10 + (uint64_t)(*p - '0');
        if (RARO(++dec > 18)) goto muchos;                // con ceros `m` no crece y el tope de arriba no salta: DIEZ se acabaría
    }
    if (!cif) return NULL;
    *v = (double)m / DIEZ[dec]; if (neg) *v = -*v;
    return p;
muchos:;                                                  // 0,000…: vale, con la precisión de un double
    double e = 1e-19, u = (double)m / DIEZ[dec];
    for (p++; p < fin && (uint8_t)(*p - '0') < 10; p++) { e *= 0.1; u += e * (*p - '0'); }
    *v = neg ? -u : u;
    return p;
largo:;                                                   // enteros enormes: valen, con la precisión de un double
    double d = (double)m;
    for (; p < fin && (uint8_t)(*p - '0') < 10; p++) d = d * 10 + (*p - '0');
    if (p < fin && *p == '.') for (p++; p < fin && (uint8_t)(*p - '0') < 10; p++) {}
    if (!isfinite(d)) return NULL;
    *v = neg ? -d : d;
    return p;
}
const uint8_t *lee_numero(const uint8_t *p, const uint8_t *fin, double *v) { return p < fin ? numero(p, fin, v) : NULL; }

#define K1(a) (uint32_t)(a)
#define K2(a, b) ((uint32_t)(a) | (uint32_t)(b) << 8)
#define K3(a, b, c) ((uint32_t)(a) | (uint32_t)(b) << 8 | (uint32_t)(c) << 16)
static int cual(uint32_t k) {
    switch (k) {
    case K1('m'): return O_m; case K1('l'): return O_l; case K1('c'): return O_c; case K1('v'): return O_v; case K1('y'): return O_y;
    case K1('h'): return O_h; case K2('r', 'e'): return O_re; case K1('W'): return O_W; case K2('W', '*'): return O_Wx; case K1('n'): return O_n;
    case K1('f'): case K1('F'): return O_f; case K2('f', '*'): return O_fx; case K1('S'): return O_S; case K1('s'): return O_s;
    case K1('B'): return O_B; case K2('B', '*'): return O_Bx; case K1('b'): return O_b; case K2('b', '*'): return O_bx;
    case K1('q'): return O_q; case K1('Q'): return O_Q; case K2('c', 'm'): return O_cm; case K1('w'): return O_w; case K1('J'): return O_J;
    case K1('j'): return O_j; case K1('M'): return O_M; case K1('d'): return O_d; case K1('i'): return O_i; case K2('r', 'i'): return O_ri;
    case K2('g', 's'): return O_gs; case K1('g'): return O_g; case K1('G'): return O_G; case K2('r', 'g'): return O_rg; case K2('R', 'G'): return O_RG;
    case K1('k'): return O_k; case K1('K'): return O_K; case K2('c', 's'): return O_cs; case K2('C', 'S'): return O_CS;
    case K2('s', 'c'): return O_sc; case K2('S', 'C'): return O_SC; case K3('s', 'c', 'n'): return O_scn; case K3('S', 'C', 'N'): return O_SCN;
    case K2('s', 'h'): return O_sh; case K2('D', 'o'): return O_Do; case K2('B', 'T'): return O_BT; case K2('E', 'T'): return O_ET;
    case K2('T', 'd'): return O_Td; case K2('T', 'D'): return O_TD; case K2('T', 'm'): return O_Tm; case K2('T', '*'): return O_Tx;
    case K2('T', 'j'): return O_Tj; case K2('T', 'J'): return O_TJ; case K1('\''): return O_Tq; case K1('"'): return O_Tqq;
    case K2('T', 'f'): return O_Tf; case K2('T', 'c'): return O_Tc; case K2('T', 'w'): return O_Tw; case K2('T', 'z'): return O_Tz;
    case K2('T', 'L'): return O_TL; case K2('T', 'r'): return O_Tr; case K2('T', 's'): return O_Ts;
    case K3('B', 'M', 'C'): return O_BMC; case K3('B', 'D', 'C'): return O_BDC; case K3('E', 'M', 'C'): return O_EMC;
    case K2('M', 'P'): return O_MP; case K2('D', 'P'): return O_DP;
    }
    return O_OTRO;
}
// Los vectores de un tramo salen de malloc o, si se lee según se infla, de losas del hilo: el tramo abierto tiene todo lo que queda de la suya, así que
// casi nunca se copia al crecer, los fallos de página son de 2 MB y se suelta todo en unas pocas llamadas (medidas/corrido.md).
enum { LOSA = 16 << 20, LOSA_AL = 2 << 20 };
typedef struct Losa { uint8_t *p; size_t n; } Losa;       // lo pedido a mmap
typedef struct Vivero { Losa *v; int n, c; struct { uint8_t *libre, *fin; } k[3]; } Vivero;
static void *crece(Vivero *V, int cual_, void *v, size_t usado, size_t *cab, size_t mas, size_t tam) {
    if (!V) { const size_t c = *cab * 2 + mas + 1024; void *p = realloc(v, c * tam); if (p) *cab = c; return p; }
    uint8_t *p = (uint8_t *)(((uintptr_t)V->k[cual_].libre + 63) & ~(uintptr_t)63), *fin = V->k[cual_].fin;
    if (v || !p || p >= fin || (size_t)(fin - p) < mas * tam) {
        size_t n = (usado * 2 + mas) * tam; if (n < LOSA) n = LOSA; n = ((n + LOSA_AL - 1) & ~(size_t)(LOSA_AL - 1)) + LOSA_AL;
        if (V->n == V->c) { const int c = V->c * 2 + 16; void *q = realloc(V->v, (size_t)c * sizeof(Losa)); if (!q) return NULL; V->v = q; V->c = c; }
        uint8_t *m = mmap(NULL, n, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0); if (m == MAP_FAILED) return NULL;
#ifdef MADV_HUGEPAGE
        madvise(m, n, MADV_HUGEPAGE);
#endif
        V->v[V->n++] = (Losa){m, n}; fin = m + n; p = m + (LOSA_AL - (uintptr_t)m % LOSA_AL) % LOSA_AL;
        if (usado) memcpy(p, v, usado * tam);
        V->k[cual_].fin = fin;
    }
    V->k[cual_].libre = p; *cab = (size_t)(fin - p) / tam; return p;
}
static void apunta(const Tramo *r) {                      // hasta dónde llega lo usado: el siguiente tramo empieza ahí
    Vivero *V = r->viv; if (r->o) V->k[0].libre = (uint8_t *)(r->o + r->no); if (r->num) V->k[1].libre = (uint8_t *)(r->num + r->nn); if (r->pt) V->k[2].libre = (uint8_t *)(r->pt + r->np);
}
static void suelta_losa(void *v, int i, int hilo) { const Losa *l = (Losa *)v + i; (void)hilo; madvise(l->p, l->n, MADV_DONTNEED); munmap(l->p, l->n); }
#define SITIO(k, v, n, c, mas, tam) ((n) + (mas) <= (c) || ((p_ = crece(r->viv, k, (v), (n), &(c), (mas), (tam))) ? ((v) = p_, 1) : 0))

static const char NO_CONOCE[] = "operador que no conoce";
// Lee desde `ini` hasta el primer final de operador que esté en `hasta` o más allá. Con `sigue`, lo que hay es el principio de algo que aún está
// saliendo: añade a lo que ya tenía `r` las órdenes que acaban antes del final (una palabra pegada al final puede no estar entera) y no toca lo demás.
EN_LINEA void lee_tramo(const uint8_t *t, size_t n, size_t ini, size_t hasta, Tramo *r, const int sigue) {
    const uint8_t *p = t + ini, *fin = t + n, *lim = t + hasta, *arg = NULL; void *p_;
    if (!sigue) { r->ini = ini; r->no = r->nn = r->np = 0; r->sabe = 0; }
    r->mal = r->coment = 0; r->porque = NULL;
    size_t base = r->nn; int txt = 0, nivel = 0, sabe = r->sabe; const uint8_t *hecho = p;   // base: dónde empiezan en num los operandos de esta orden
    for (;;) {
        while (p < fin && es_blanco(*p)) p++;
        if (p >= fin || (p >= lim && !arg)) break;
        const uint8_t c = *p;
        if ((uint8_t)(c - '0') < 10 || c == '-' || c == '.' || c == '+') {
            double v; if (!arg) arg = p;
            const uint8_t *q = numero(p, fin, &v);
            if (!q || (q < fin && !es_blanco(*q) && !es_delim(*q) && !((*q | 32) >= 'a' && (*q | 32) <= 'z'))) { r->porque = "número raro"; goto mal; }
            p = q;
            if (nivel || txt) continue;
            if (RARO(!SITIO(1, r->num, r->nn, r->cn, 8, 8))) goto mal;
            r->num[r->nn++] = v;
            continue;
        }
        if (c == '%') { while (p < fin && *p != '\n' && *p != '\r') p++; if (p >= fin) r->coment = 1; continue; }
        if (c == '/') { if (!arg) arg = p; txt = 1; p++; while (p < fin && !es_blanco(*p) && !es_delim(*p)) p++; continue; }
        if (c == '(') {
            if (!arg) arg = p;
            txt = 1; int d = 0;
            for (; p < fin; p++) { if (*p == '\\') { p++; continue; } if (*p == '(') d++; else if (*p == ')' && !--d) break; }
            if (p >= fin) { r->porque = "cadena sin cerrar"; goto mal; }
            p++; continue;
        }
        if (c == '<') {
            if (!arg) arg = p;
            txt = 1;
            if (p + 1 < fin && p[1] == '<') { nivel++; p += 2; continue; }
            while (p < fin && *p != '>') p++;
            if (p >= fin) { r->porque = "cadena sin cerrar"; goto mal; }
            p++; continue;
        }
        if (c == '>') { if (p + 1 >= fin || p[1] != '>' || !nivel) { r->porque = "'>' suelto"; goto mal; } nivel--; p += 2; continue; }
        if (c == '[') { if (!arg) arg = p; txt = 1; nivel++; p++; continue; }
        if (c == ']') { if (!nivel) { r->porque = "']' suelto"; goto mal; } nivel--; p++; continue; }
        if (c == ')' || c == '{' || c == '}') { r->porque = "delimitador suelto"; goto mal; }
        const uint8_t *q = p; uint32_t k = 0; int m = 0;
        while (q < fin && !es_blanco(*q) && !es_delim(*q)) { if (m < 4) k |= (uint32_t)*q << (8 * m); m++; q++; }
        if (sigue && q >= fin) break;
        if (nivel) { p = q; continue; }                   // true, false, null, R dentro de un diccionario o una lista
        const int op = m > 3 ? O_OTRO : cual(k);
        if (op == O_OTRO) { r->porque = NO_CONOCE; goto mal; }
        if (RARO(!SITIO(0, r->o, r->no, r->co, 1, sizeof(Orden)))) goto mal;
        if (txt) {
            if (RARO(!SITIO(1, r->num, r->nn, r->cn, 8, 8))) goto mal;
            size_t de = (size_t)(arg - t), a = (size_t)(p - t);
            if (r->dest) { memcpy(r->dest, arg, a - de); a -= de; de = (size_t)(r->dest - r->texto); a += de; r->dest += a - de; *r->dest++ = ' '; }   // cabe: ocupa menos que lo leído
            r->nn = base; r->num[r->nn++] = (double)de; r->num[r->nn++] = (double)a;
        }
        if (RARO(r->nn - base > ORDEN_MAX)) { r->porque = "demasiados operandos"; goto mal; }
        r->o[r->no++] = (Orden){(uint8_t)op, txt != 0, (uint32_t)(r->nn - base) & ORDEN_MAX};
        p = hecho = q; base = r->nn; arg = NULL; txt = 0;
        if (op == O_S && r->no >= 3 && sabe) {            // x y m x y l S, sin nada más en el path: un punto
            Orden *o = r->o + r->no - 3; const double *v = r->num + r->nn - 4;
            if (o[0].op == O_m && o[1].op == O_l && o[0].n == 2 && o[1].n == 2 && !o[2].n && v[0] == v[2] && v[1] == v[3]
                && (double)(float)v[0] == v[0] && (double)(float)v[1] == v[1]) {
                const int prev = r->no > 3 ? o[-1].op : O_NADA;
                if (prev == O_PUNTOS || prev == O_NADA || prev >= O_n) {
                    if (RARO(!SITIO(2, r->pt, r->np, r->cp, 2, 4))) goto mal;
                    r->pt[r->np++] = (float)v[0]; r->pt[r->np++] = (float)v[1];
                    r->nn -= 4; base = r->nn; r->no -= 3;
                    if (prev == O_PUNTOS && r->o[r->no - 1].n < ORDEN_MAX) r->o[r->no - 1].n++;
                    else r->o[r->no++] = (Orden){O_PUNTOS, 0, 1};
                }
            }
        }
        if (op >= O_n) sabe = 1;                          // a partir de aquí se sabe que no hay un path a medias
    }
    if (sigue) { r->nn = base; r->sabe = sabe; r->fin = (size_t)(hecho - t); return; }
    if (arg) { r->porque = "operandos sin operador"; goto mal; }
    r->fin = (size_t)(p - t);
    return;
mal:
    if (sigue && r->porque && r->porque != NO_CONOCE) { r->nn = base; r->sabe = sabe; r->fin = (size_t)(hecho - t); return; }   // quizá solo está a medias
    r->mal = 1; r->fin = (size_t)(p - t);
}
static void tramo(const uint8_t *t, size_t n, size_t ini, size_t hasta, Tramo *r) { lee_tramo(t, n, ini, hasta, r, 0); }
typedef struct { Lexico *l; size_t *corte; } Obra;
static void lee(void *c, int i, int h) { Obra *o = c; (void)h; tramo(o->l->t, o->l->n, o->corte[i], o->corte[i + 1], &o->l->tr[i]); }

// Un sitio creíble para empezar: detrás de una palabra de letras con blancos a los dos lados.
static size_t creible(const uint8_t *t, size_t n, size_t p) {
    for (size_t tope = p + 65536 < n ? p + 65536 : n; p + 1 < tope; p++) {
        if (!es_blanco(t[p])) continue;
        size_t q = p + 1;
        while (q < tope && (((t[q] | 32) >= 'a' && (t[q] | 32) <= 'z') || t[q] == '*')) q++;
        if (q > p + 1 && q < tope && es_blanco(t[q])) { while (q < n && es_blanco(t[q])) q++; return q; }
    }
    return n;
}
int lee_contenido(const uint8_t *t, size_t n, Lexico *l) {
    *l = (Lexico){.t = t, .n = n};
    int k = n < 4 * ORDEN_TROZO || hilos_cuantos() == 1 ? 1 : (int)dmin((double)(n / ORDEN_TROZO), 4096);
    l->tr = calloc((size_t)k, sizeof(Tramo)); size_t *c = malloc(((size_t)k + 1) * sizeof *c);
    if (!l->tr || !c) { free(c); return 0; }
    l->ntr = k; c[0] = 0; c[k] = n;
    for (int i = 1; i < k; i++) { c[i] = creible(t, n, n / (size_t)k * (size_t)i); if (c[i] < c[i - 1]) c[i] = c[i - 1]; }
    Obra o = {l, c};
    reparte(k, lee, &o);
    size_t donde = 0; int bien = 1;
    for (int i = 0; i < k && bien; i++) {
        Tramo *r = &l->tr[i];
        if (!cose(donde, r->ini)) tramo(t, n, donde, c[i + 1] > donde ? c[i + 1] : donde, r);   // supuso mal: otra vez, desde el sitio bueno
        if (r->mal) { cronica("contenido: %s en %zu", r->porque ? r->porque : "memoria", r->fin); bien = 0; }
        donde = r->fin; l->ops += r->no;
    }
    free(c);
    return bien;
}

// ---- leer según sale de inflar
// Escribir medio giga y volver a leerlo cuesta más que entenderlo: cada hilo lee los 64 KB que acaba de sacar, aún en su caché, y del texto solo se
// guardan los operandos que no son números, en el sitio que les tocaría. Cada segmento empieza en un sitio creíble; lo que queda entre el último
// final de orden de uno y ese sitio del siguiente se lee después, y si no acaba justo ahí, la suposición era falsa y no vale nada de esto.
enum { ATASCO = 1 << 20 };                                // más que esto sin un final de orden: no es un contenido normal
typedef struct { uint64_t pos, fin; uint8_t *cab, *cola; size_t ncab, ncola; Tramo *tr; int n, c; } Segmento;
typedef struct { _Alignas(LINEA_CACHE) Segmento *s; int n, c, espera; uint8_t *buf; size_t nb, cb, leido; Vivero viv; } Lector;
typedef struct { Lector *l; uint8_t *texto; uint64_t base; atomic_int mal; } Corriente;   // base: dónde empieza la parte que se está leyendo
static uint8_t *copia_de(const uint8_t *p, size_t n) { uint8_t *q = malloc(n + 1); if (q && n) memcpy(q, p, n); return q; }
static Tramo *otro_tramo(Segmento *s, Vivero *viv, uint8_t *texto, uint8_t *dest) {
    if (s->n == s->c) { const int c = s->c * 2 + 16; void *p = realloc(s->tr, (size_t)c * sizeof(Tramo)); if (!p) return NULL; s->tr = p; s->c = c; }
    Tramo *r = &s->tr[s->n++]; *r = (Tramo){.dest = dest, .texto = texto, .viv = viv}; return r;
}
static int cierra_segmento(Lector *l) {
    if (!l->n) return 1;
    Segmento *s = &l->s[l->n - 1]; uint8_t *c = copia_de(l->buf, l->nb); if (!c) return 0;
    if (l->espera) { s->cab = c; s->ncab = l->nb; } else { s->cola = c; s->ncola = l->nb; }
    l->nb = 0; l->espera = 0; return 1;
}
static int recibe_(Corriente *o, Lector *l, uint64_t pos, const uint8_t *b, size_t n) {
    if (!l->n || l->s[l->n - 1].fin != pos) {
        if (!cierra_segmento(l)) return 0;
        if (l->n == l->c) { const int c = l->c * 2 + 16; void *p = realloc(l->s, (size_t)c * sizeof(Segmento)); if (!p) return 0; l->s = p; l->c = c; }
        l->s[l->n++] = (Segmento){.pos = pos, .fin = pos}; l->espera = 1; l->leido = 0;
    }
    Segmento *s = &l->s[l->n - 1];
    if (l->nb + n + 64 > l->cb) { const size_t c = (l->nb + n) * 2 + 4096; void *p = realloc(l->buf, c); if (!p) return 0; l->buf = p; l->cb = c; }
    memcpy(l->buf + l->nb, b, n); l->nb += n; memset(l->buf + l->nb, 0, 64); s->fin += n;
    size_t de = 0;
    if (l->espera) {
        if (s->pos) de = creible(l->buf, l->nb, 0);
        if (de >= l->nb) return l->nb < ATASCO;
        if (!(s->cab = copia_de(l->buf, de)) || !otro_tramo(s, &l->viv, o->texto, o->texto + s->pos + de)) return 0;
        s->ncab = de; l->espera = 0;
    }
    Tramo *r = &s->tr[s->n - 1]; lee_tramo(l->buf, l->nb, de, l->nb, r, 1); apunta(r); if (r->mal) return 0;
    l->leido += r->fin - de; l->nb -= r->fin; memmove(l->buf, l->buf + r->fin, l->nb);
    if (l->leido >= ORDEN_TROZO) { l->leido = 0; if (!otro_tramo(s, &l->viv, o->texto, r->dest)) return 0; }
    return l->nb < ATASCO;
}
static void recibe(void *c, uint64_t pos, const uint8_t *b, size_t n, int h) { Corriente *o = c; if (!atomic_load_explicit(&o->mal, memory_order_relaxed) && !recibe_(o, &o->l[h], o->base + pos, b, n)) atomic_store(&o->mal, 1); }
static int por_pos(const void *a, const void *b) { const uint64_t x = ((const Segmento *)a)->pos, y = ((const Segmento *)b)->pos; return (x > y) - (x < y); }
static const Vivero VIVO;                                // marca de «sus vectores están en una losa»
static void suelta_tramo(const Tramo *t) { if (t->viv) return; free(t->o); free(t->num); free(t->pt); }
typedef struct { uint8_t *p; size_t n, c, donde; } Resto;
static int suma(Resto *r, const uint8_t *p, size_t n) {
    if (r->n + n + 64 > r->c) { const size_t c = (r->n + n) * 2 + 4096; void *q = realloc(r->p, c); if (!q) return 0; r->p = q; r->c = c; }
    if (n) memcpy(r->p + r->n, p, n);
    r->n += n; memset(r->p + r->n, 0, 64); return 1;
}
static int lee_resto(Resto *r, uint8_t *texto, Lexico *l, int ultimo) {
    if (!r->n) return 1;
    Tramo *t = &l->tr[l->ntr++]; *t = (Tramo){.dest = texto + r->donde, .texto = texto}; tramo(r->p, r->n, 0, r->n, t); r->n = 0;
    return !t->mal && (ultimo || !t->coment);
}
typedef struct { Corriente *o; const Parte *p; } Repaso;
static void repasa(void *c, int i, int h) { const Repaso *r = c; const size_t a = (size_t)i * ORDEN_TROZO, m = r->p->n - a; recibe(r->o, a, r->p->p + a, m < ORDEN_TROZO ? m : ORDEN_TROZO, h); }
int64_t lee_partes(const Parte *p, int k, uint64_t tope, Lexico *l, uint8_t **suelta) {
    const int nh = hilos_cuantos(); uint64_t max = 64; if (nh == 1) return -1;
    for (int i = 0; i < k; i++) {
        if (p[i].n > tope) return -1;
        uint64_t m = p[i].z ? (uint64_t)p[i].n * 1032 + 65536 : p[i].n; if (m > tope) m = tope;
        max += m + 1; if (max > UINT64_C(1) << 44) return -1;
    }
    const size_t cab = ((size_t)max + 65535) & ~(size_t)65535; uint8_t *texto = mmap(NULL, cab, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (texto == MAP_FAILED) return -1;
    Corriente o = {.l = aligned_alloc(LINEA_CACHE, (size_t)nh * sizeof(Lector)), .texto = texto}; Segmento *s = NULL; int ns = 0, nt = 0, bien = 0; Resto f = {0}; *l = (Lexico){.t = texto};
    if (o.l) {
        memset(o.l, 0, (size_t)nh * sizeof(Lector)); bien = 1;
        for (int i = 0; i < k && bien; i++) {
            int64_t m = (int64_t)p[i].n;
            if (p[i].z) m = inflar_a(p[i].p, p[i].n, recibe, &o, tope, INFLAR_TROZO / 2);
            else { Repaso r = {&o, &p[i]}; const size_t v = (p[i].n + ORDEN_TROZO - 1) / ORDEN_TROZO; if (v > INT32_MAX) m = -1; else reparte((int)v, repasa, &r); }
            bien = m >= 0 && o.base + (uint64_t)m < tope && !atomic_load(&o.mal); if (!bien) break;
            o.base += (uint64_t)m; recibe(&o, 0, (const uint8_t *)"\n", 1, 0); o.base++;                // entre flujos, un blanco
        }
        bien &= !atomic_load(&o.mal);
        for (int h = 0; h < nh; h++) { bien &= cierra_segmento(&o.l[h]); ns += o.l[h].n; for (int i = 0; i < o.l[h].n; i++) nt += o.l[h].s[i].n; }
        s = malloc(((size_t)ns + 1) * sizeof *s); l->tr = calloc((size_t)nt + (size_t)ns + 2, sizeof(Tramo)); bien &= s && l->tr;
        if (s) { ns = 0; for (int h = 0; h < nh; h++) if (o.l[h].n) { memcpy(s + ns, o.l[h].s, (size_t)o.l[h].n * sizeof *s); ns += o.l[h].n; } qsort(s, (size_t)ns, sizeof *s, por_pos); }
        else for (int h = 0; h < nh; h++) for (int i = 0; i < o.l[h].n; i++) { Segmento *g = &o.l[h].s[i]; for (int q = 0; q < g->n; q++) suelta_tramo(&g->tr[q]); free(g->tr); free(g->cab); free(g->cola); }
        uint64_t pos = 0;
        for (int i = 0; i < ns && bien; i++) {
            bien = s[i].pos == pos && suma(&f, s[i].cab, s[i].ncab); pos = s[i].fin; if (!bien || !s[i].n) continue;
            bien = lee_resto(&f, texto, l, 0); for (int q = 0; q < s[i].n; q++) { l->tr[l->ntr] = s[i].tr[q]; if (s[i].tr[q].no) l->ntr++; else { suelta_tramo(&s[i].tr[q]); l->tr[l->ntr] = (Tramo){0}; } }
            s[i].n = 0; f.donde = (size_t)s[i].fin - s[i].ncola; bien = bien && suma(&f, s[i].cola, s[i].ncola);
        }
        bien = bien && pos == o.base && lee_resto(&f, texto, l, 1);
        for (int i = 0; s && i < ns; i++) { for (int q = 0; q < s[i].n; q++) suelta_tramo(&s[i].tr[q]); free(s[i].tr); free(s[i].cab); free(s[i].cola); }
        int nl = 0; for (int h = 0; h < nh; h++) nl += o.l[h].viv.n;
        l->losa = malloc(((size_t)nl + 1) * sizeof(Losa)); bien &= l->losa != NULL;
        for (int h = 0; h < nh; h++) {
            const Vivero *V = &o.l[h].viv; for (int i = 0; i < V->n; i++) if (l->losa) l->losa[l->nlosa++] = V->v[i]; else suelta_losa(V->v, i, 0);
            for (int i = 0; i < l->ntr; i++) if (l->tr[i].viv == V) l->tr[i].viv = (Vivero *)&VIVO;
            free(V->v); free(o.l[h].s); free(o.l[h].buf);
        }
    }
    free(o.l); free(s); free(f.p);
    if (!bien) { suelta_lexico(l); munmap(texto, cab); cronica("contenido: no se deja leer según se infla"); return -1; }
    for (int i = 0; i < l->ntr; i++) l->ops += l->tr[i].no;
    const size_t util = ((size_t)o.base + 64 + 65535) & ~(size_t)65535; if (util < cab) munmap(texto + util, cab - util);
    l->n = (size_t)o.base; *suelta = texto; return (int64_t)util - 64;   // inflar_suelta() vuelve a sumar los 64 y redondea a 16 KB: sale `util`
}
static void suelta1(void *v, int i, int hilo) { const Tramo *t = &((Lexico *)v)->tr[i]; (void)hilo; suelta_tramo(t); }
void suelta_lexico(Lexico *l) {
    if (l->ntr) reparte(l->ntr, suelta1, l);
    if (l->nlosa) reparte(l->nlosa, suelta_losa, l->losa);
    free(l->tr); free(l->losa); l->tr = NULL; l->losa = NULL; l->ntr = l->nlosa = 0;
}
