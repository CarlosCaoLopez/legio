// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Cada hilo empieza detrás de algo que parece un operador y acaba al llegar al principio del siguiente. Si el que viene
// de antes no acaba justo ahí, la suposición era falsa y ese tramo se vuelve a leer desde el sitio bueno: es la misma
// comprobación que en Deflate (Flate.trozos_ok vale para cualquier lector que avance por estados).
#include "orden.h"
#include "inflar.h"
#include "../gen/cose.h"
#include "../gen/hojas.h"
#include <sys/mman.h>
#if defined(__SSE2__) && !defined(SIN_SSE)
#include <emmintrin.h>
#endif

size_t ORDEN_TROZO = 1u << 20;
static const double DIEZ[] = {1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19};
static const uint32_t CIEN[] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000};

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
// Una sola lectura y una comparación por operador: con un `switch`, cada letra distinta es un salto difícil de adivinar. El multiplicador se buscó
// para que no choquen dos; si al añadir uno chocaran, el fichero no compila.
#define SITIO_OP(k) ((uint32_t)((k) * UINT32_C(0x1e428f67)) >> 24)
#define OP(k, op) [SITIO_OP(k)] = {k, op}
#pragma GCC diagnostic push
#ifdef __clang__
#pragma GCC diagnostic error "-Winitializer-overrides"
#else
#pragma GCC diagnostic error "-Woverride-init"
#endif
static const struct { uint32_t k, op; } OPS[256] = {
    OP(K1('m'), O_m), OP(K1('l'), O_l), OP(K1('c'), O_c), OP(K1('v'), O_v), OP(K1('y'), O_y), OP(K1('h'), O_h), OP(K2('r', 'e'), O_re),
    OP(K1('W'), O_W), OP(K2('W', '*'), O_Wx), OP(K1('n'), O_n), OP(K1('f'), O_f), OP(K1('F'), O_f), OP(K2('f', '*'), O_fx), OP(K1('S'), O_S),
    OP(K1('s'), O_s), OP(K1('B'), O_B), OP(K2('B', '*'), O_Bx), OP(K1('b'), O_b), OP(K2('b', '*'), O_bx), OP(K1('q'), O_q), OP(K1('Q'), O_Q),
    OP(K2('c', 'm'), O_cm), OP(K1('w'), O_w), OP(K1('J'), O_J), OP(K1('j'), O_j), OP(K1('M'), O_M), OP(K1('d'), O_d), OP(K1('i'), O_i),
    OP(K2('r', 'i'), O_ri), OP(K2('g', 's'), O_gs), OP(K1('g'), O_g), OP(K1('G'), O_G), OP(K2('r', 'g'), O_rg), OP(K2('R', 'G'), O_RG),
    OP(K1('k'), O_k), OP(K1('K'), O_K), OP(K2('c', 's'), O_cs), OP(K2('C', 'S'), O_CS), OP(K2('s', 'c'), O_sc), OP(K2('S', 'C'), O_SC),
    OP(K3('s', 'c', 'n'), O_scn), OP(K3('S', 'C', 'N'), O_SCN), OP(K2('s', 'h'), O_sh), OP(K2('D', 'o'), O_Do), OP(K2('B', 'T'), O_BT),
    OP(K2('E', 'T'), O_ET), OP(K2('T', 'd'), O_Td), OP(K2('T', 'D'), O_TD), OP(K2('T', 'm'), O_Tm), OP(K2('T', '*'), O_Tx), OP(K2('T', 'j'), O_Tj),
    OP(K2('T', 'J'), O_TJ), OP(K1('\''), O_Tq), OP(K1('"'), O_Tqq), OP(K2('T', 'f'), O_Tf), OP(K2('T', 'c'), O_Tc), OP(K2('T', 'w'), O_Tw),
    OP(K2('T', 'z'), O_Tz), OP(K2('T', 'L'), O_TL), OP(K2('T', 'r'), O_Tr), OP(K2('T', 's'), O_Ts), OP(K3('B', 'M', 'C'), O_BMC),
    OP(K3('B', 'D', 'C'), O_BDC), OP(K3('E', 'M', 'C'), O_EMC), OP(K2('M', 'P'), O_MP), OP(K2('D', 'P'), O_DP),
};
#pragma GCC diagnostic pop
EN_LINEA int cual(uint32_t k) { const uint32_t i = SITIO_OP(k); return k && OPS[i].k == k ? (int)OPS[i].op : O_OTRO; }
// Los vectores de un tramo salen de malloc o, si se lee según se infla, de losas del hilo: el tramo abierto tiene todo lo que queda de la suya, así que
// casi nunca se copia al crecer, los fallos de página son de 2 MB y se suelta todo en unas pocas llamadas (medidas/corrido.md).
enum { LOSA = 16 << 20, LOSA_AL = 2 << 20 };
typedef struct Losa { uint8_t *p; size_t n; } Losa;       // lo pedido a mmap
typedef struct Vivero { Losa *v; int n, c; struct { uint8_t *libre, *fin; } k[5]; } Vivero;
static void *crece(Vivero *V, int cual_, void *v, size_t usado, size_t *cab, size_t mas, size_t tam) {
    if (!V) { const size_t c = *cab * 2 + mas + 1024; void *p = realloc(v, c * tam); if (p) *cab = c; return p; }
    uint8_t *p = (uint8_t *)(((uintptr_t)V->k[cual_].libre + 63) & ~(uintptr_t)63), *fin = V->k[cual_].fin;
    if (v || !V->k[cual_].libre || p >= fin || (size_t)(fin - p) < mas * tam) {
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
    Vivero *V = r->viv; if (r->o) V->k[0].libre = (uint8_t *)(r->o + r->no); if (r->num) V->k[1].libre = (uint8_t *)(r->num + r->nn); if (r->pt) V->k[2].libre = (uint8_t *)(r->pt + r->np); if (r->mo) V->k[3].libre = (uint8_t *)(r->mo + r->nmo);
}
static void suelta_losa(void *v, int i, int hilo) { const Losa *l = (Losa *)v + i; (void)hilo; madvise(l->p, l->n, MADV_DONTNEED); munmap(l->p, l->n); }
#define SITIO(k, v, n, c, mas, tam) ((n) + (mas) <= (c) || ((p_ = crece(r->viv, k, (v), (n), &(c), (mas), (tam))) ? ((v) = p_, 1) : 0))

void *sitio_losa(void *viv, size_t n) {                   // una losa nunca se vuelve a usar: lo que sale de mmap ya es cero
    Vivero *V = viv; size_t cab = 0; n = (n + 63) & ~(size_t)63; uint8_t *p = crece(V, 4, NULL, 0, &cab, n, 1); if (p) V->k[4].libre = p + n;
    return p;
}
Mota *sitio_mota(Tramo *r) { void *p_; return SITIO(3, r->mo, r->nmo, r->cmo, 1, sizeof(Mota)) ? &r->mo[r->nmo] : NULL; }

// ---- el índice: dónde empieza y acaba cada palabra
// Buscar el final de un número byte a byte es un salto por byte y una cadena de esperas. Aquí se marcan los blancos de 64 bytes a la vez y se apuntan los
// sitios donde empieza y acaba cada palabra; después, cada una se lee sin esperar a la anterior.
enum { VENTANA = 4096 };
#ifdef SIN_INDICE                                         // para pruebas/lectura.c, que compara los dos caminos
enum { CON_INDICE = 0 };
#else
enum { CON_INDICE = 1 };
#endif
typedef struct { const uint8_t *w, *fin, *cola; int n; uint16_t t[VENTANA + 16]; } Indice;   // t: principio, final, principio, final…; cola: la palabra que no acaba dentro, o fin
typedef uint8_t V16 __attribute__((vector_size(16)));
EN_LINEA uint64_t blancos64(const uint8_t *p) {           // un bit por byte, lo mismo que es_blanco()
    uint64_t r = 0;
    for (int i = 0; i < 4; i++) {
        V16 v; memcpy(&v, p + 16 * i, 16);
        const V16 u = v - 9, m = (V16)((v & 0xdf) == 0) | ((V16)(u <= 4) & (V16)(u != 2));   // NUL y espacio; 9 a 13 menos el 11
#if defined(__SSE2__) && !defined(SIN_SSE)
        r |= (uint64_t)(uint32_t)_mm_movemask_epi8((__m128i)m) << (16 * i);
#else
        uint64_t a[2]; memcpy(a, &m, 16); r |= (junta_bits(a[0]) | junta_bits(a[1]) << 8) << (16 * i);
#endif
    }
    return r;
}
static void indexa(Indice *x, const uint8_t *p, size_t n) {   // n, múltiplo de 64 y no más de VENTANA; delante de p se supone un blanco
    int k = 0; uint64_t antes = 1; x->w = p; x->fin = p + n;
    for (size_t i = 0; i < n; i += 64) {
        const uint64_t b = blancos64(p + i); uint64_t c = b ^ (b << 1 | antes); antes = b >> 63;
        const int hay = __builtin_popcountll(c); uint16_t *t = x->t + k;
        for (int j = 0; j < hay; j += 4) for (int q = 0; q < 4; q++) { t[j + q] = (uint16_t)(i + (size_t)(c ? __builtin_ctzll(c) : 0)); c &= c - 1; }   // de cuatro en cuatro: menos saltos
        k += hay;
    }
    x->n = k & ~1; x->cola = k & 1 ? p + x->t[k - 1] : x->fin;
}
EN_LINEA uint64_t ocho_de(const uint8_t *p) { uint64_t v; memcpy(&v, p, 8); return v; }
// El número que ocupa justo [s, e): 0 a 7 cifras, y quizá un punto y otras 0 a 7. Lo demás, 0: lo dirá numero(). Mismo entero y misma división que allí.
// Se leen hasta 8 bytes más allá de `e`. Correr las cifras y rellenar con ceros vale lo mismo: Hojas.primeros_ok.
EN_LINEA int numero_justo(const uint8_t *s, const uint8_t *e, double *v) {
    const int neg = *s == '-'; s += neg | (*s == '+');
    const uint64_t a = ocho_de(s), na = no_digito(a); if (RARO(!na)) return 0;
    const int64_t li = __builtin_ctzll(na) >> 3, nd = e - s - li - 1;       // nd = -1: sin punto
    if (RARO(nd > 7 || (nd >= 0 && s[li] != '.') || li + (nd > 0 ? nd : 0) == 0 || nd < -1)) return 0;
    const int nf = nd > 0 ? (int)nd : 0; const uint64_t b = ocho_de(s + li + 1);
    if (RARO(no_digito(b) << (56 - 8 * nf) << 8)) return 0;
    const uint64_t m = ocho_digitos(a << (56 - 8 * li) << 8) * CIEN[nf] + ocho_digitos(b << (56 - 8 * nf) << 8);
    const double d = (double)m / DIEZ[nf]; *v = neg ? -d : d; return 1;
}

static const char NO_CONOCE[] = "operador que no conoce";
// Se acaba de apuntar una S. Si es x y m x y l S, sin nada más en el path, es un punto: va a su racha. 0 si no hay memoria.
EN_LINEA int punto_visto(Tramo *r, size_t *base) {
    void *p_; if (r->no < 3 || r->nn < 4) return 1;
    Orden *o = r->o + r->no - 3; const double *v = r->num + r->nn - 4;
    if (!(o[0].op == O_m && o[1].op == O_l && o[0].n == 2 && o[1].n == 2 && !o[2].n && v[0] == v[2] && v[1] == v[3]
        && (double)(float)v[0] == v[0] && (double)(float)v[1] == v[1])) return 1;
    const int prev = r->no > 3 ? o[-1].op : O_NADA; if (!(prev == O_PUNTOS || prev == O_NADA || prev >= O_n)) return 1;
    if (RARO(!SITIO(2, r->pt, r->np, r->cp, 2, 4))) return 0;
    r->pt[r->np++] = (float)v[0]; r->pt[r->np++] = (float)v[1];
    r->nn -= 4; *base = r->nn; r->no -= 3;
    if (prev == O_PUNTOS && r->o[r->no - 1].n < ORDEN_MAX) r->o[r->no - 1].n++;
    else r->o[r->no++] = (Orden){O_PUNTOS, 0, 1};
    return 1;
}
// Lee desde `ini` hasta el primer final de operador que esté en `hasta` o más allá. Con `sigue`, lo que hay es el principio de algo que aún está
// saliendo: añade a lo que ya tenía `r` las órdenes que acaban antes del final (una palabra pegada al final puede no estar entera) y no toca lo demás.
EN_LINEA void lee_tramo(const uint8_t *t, size_t n, size_t ini, size_t hasta, Tramo *r, const int sigue) {
    const uint8_t *p = t + ini, *fin = t + n, *lim = t + hasta, *arg = NULL; void *p_;
    if (!sigue) { r->ini = ini; r->no = r->nn = r->np = 0; r->sabe = 0; }
    r->mal = r->coment = 0; r->porque = NULL;
    size_t base = r->nn; int txt = 0, nivel = 0, sabe = r->sabe; const uint8_t *hecho = p; int k_ = 0;   // base: dónde empiezan en num los operandos de esta orden
    Indice x; x.w = x.fin = NULL; const uint8_t *const seguro = fin - t > 16 ? (lim < fin - 16 ? lim : fin - 16) : t;   // hasta aquí se puede leer de 8 en 8
    for (;;) {
        // Lo corriente, números y operadores entre blancos, por el índice. En cuanto algo no es eso, el camino de abajo lee esa palabra y se vuelve aquí.
        if (CON_INDICE && !txt && !nivel) {
            if (p >= x.fin && seguro - p >= 64) { const size_t m = (size_t)(seguro - p) & ~(size_t)63; indexa(&x, p, m < VENTANA ? m : VENTANA); k_ = 0; }
            if (p < x.fin) {
                while (k_ < x.n && x.w + x.t[k_ + 1] <= p) k_ += 2;
                if (RARO(!SITIO(1, r->num, r->nn, r->cn, VENTANA / 2 + 8, 8) || !SITIO(0, r->o, r->no, r->co, VENTANA / 2 + 1, sizeof(Orden)))) goto mal;
                const uint8_t *const p0 = p; int k = k_, k0 = k; double *num = r->num; Orden *o = r->o; size_t nn = r->nn, no = r->no;
                if (k < x.n && x.w + x.t[k] >= p) {
                    for (; k < x.n; k += 2) {
                        const uint8_t *s = x.w + x.t[k], *e = x.w + x.t[k + 1];
                        if (*s < 'A') { if (RARO(!numero_justo(s, e, &num[nn]))) break; nn++; continue; }
                        const size_t m = (size_t)(e - s); if (RARO(m > 3)) break;
                        uint32_t c4; memcpy(&c4, s, 4); const int op = cual(c4 & (UINT32_C(0xffffff) >> (24 - 8 * m)));
                        if (RARO(op == O_OTRO || nn - base > ORDEN_MAX)) break;
                        o[no++] = (Orden){(uint8_t)op, 0, (uint32_t)(nn - base) & ORDEN_MAX}; base = nn; arg = NULL; hecho = e; k0 = k + 2;
                        if (op == O_S && sabe) { r->nn = nn; r->no = no; if (RARO(!punto_visto(r, &base))) goto mal; nn = r->nn; no = r->no; }
                        if (op >= O_n) sabe = 1;
                    }
                    r->nn = nn; r->no = no; k_ = k; if (!arg && nn > base) arg = x.w + x.t[k0];
                    p = k < x.n ? x.w + x.t[k] : x.cola;
                } else if (k >= x.n && x.cola >= p) p = x.cola;
                if (p == x.cola && k_ >= x.n) { x.fin = NULL; if (p > p0) continue; }   // se acabó la ventana: otra desde aquí, salvo que no quepa ni una palabra
            }
        }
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
        if (op == O_S && sabe && RARO(!punto_visto(r, &base))) goto mal;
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
typedef struct { _Alignas(LINEA_CACHE) Segmento *s; int n, c, espera, nuevo; uint8_t *buf; size_t nb, cb, leido; Vivero viv; } Lector;
typedef struct { Lector *l; uint8_t *texto; uint64_t base; atomic_int mal; const Cocina *co; } Corriente;   // base: dónde empieza la parte que se está leyendo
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
static int recibe_(Corriente *o, Lector *l, uint64_t pos, const uint8_t *b, size_t n, int hilo) {
    if (!l->n || l->s[l->n - 1].fin != pos) {
        if (!cierra_segmento(l)) return 0;
        if (l->n == l->c) { const int c = l->c * 2 + 16; void *p = realloc(l->s, (size_t)c * sizeof(Segmento)); if (!p) return 0; l->s = p; l->c = c; }
        l->s[l->n++] = (Segmento){.pos = pos, .fin = pos}; l->espera = 1; l->leido = 0; l->nuevo = pos ? 2 : 3;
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
    Tramo *r = &s->tr[s->n - 1]; lee_tramo(l->buf, l->nb, de, l->nb, r, 1); if (r->mal) return 0;
    if (o->co) { o->co->cuece(o->co->ctx, r, l->nuevo, hilo); l->nuevo = 0; }
    apunta(r);
    l->leido += r->fin - de; l->nb -= r->fin; memmove(l->buf, l->buf + r->fin, l->nb);
    if (l->leido >= ORDEN_TROZO) { l->leido = 0; if (!otro_tramo(s, &l->viv, o->texto, r->dest)) return 0; l->nuevo = 1; }
    return l->nb < ATASCO;
}
static void recibe(void *c, uint64_t pos, const uint8_t *b, size_t n, int h) { Corriente *o = c; if (!atomic_load_explicit(&o->mal, memory_order_relaxed) && !recibe_(o, &o->l[h], o->base + pos, b, n, h)) atomic_store(&o->mal, 1); }
static int por_pos(const void *a, const void *b) { const uint64_t x = ((const Segmento *)a)->pos, y = ((const Segmento *)b)->pos; return (x > y) - (x < y); }
static const Vivero VIVO;                                // marca de «sus vectores están en una losa»
static void suelta_tramo(const Tramo *t) { if (t->viv) return; free(t->o); free(t->num); free(t->pt); free(t->mo); }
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
int64_t lee_partes(const Parte *p, int k, uint64_t tope, Lexico *l, uint8_t **suelta, const Cocina *co) {
    const int nh = hilos_cuantos(); uint64_t max = 64; if (nh == 1) return -1;
    for (int i = 0; i < k; i++) {
        if (p[i].n > tope) return -1;
        uint64_t m = p[i].z ? (uint64_t)p[i].n * 1032 + 65536 : p[i].n; if (m > tope) m = tope;
        max += m + 1; if (max > UINT64_C(1) << 44) return -1;
    }
    const size_t cab = ((size_t)max + 65535) & ~(size_t)65535; uint8_t *texto = mmap(NULL, cab, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (texto == MAP_FAILED) return -1;
    Corriente o = {.l = aligned_alloc(LINEA_CACHE, (size_t)nh * sizeof(Lector)), .texto = texto, .co = co}; Segmento *s = NULL; int ns = 0, nt = 0, bien = 0; Resto f = {0}; *l = (Lexico){.t = texto};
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
