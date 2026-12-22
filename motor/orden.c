// Cada hilo empieza detrás de algo que parece un operador y acaba al llegar al principio del siguiente. Si el que viene
// de antes no acaba justo ahí, la suposición era falsa y ese tramo se vuelve a leer desde el sitio bueno: es la misma
// comprobación que en Deflate (Flate.trozos_ok vale para cualquier lector que avance por estados).
#include "orden.h"
#include "../gen/cose.h"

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
#define SITIO(v, n, c, mas, tam) ((n) + (mas) <= (c) || ((c) = (c) * 2 + (mas) + 1024, (p_ = realloc((v), (c) * (tam))) ? ((v) = p_, 1) : 0))

// Lee desde `ini` hasta el primer final de operador que esté en `hasta` o más allá.
static void tramo(const uint8_t *t, size_t n, size_t ini, size_t hasta, Tramo *r) {
    const uint8_t *p = t + ini, *fin = t + n, *lim = t + hasta, *arg = NULL; void *p_;
    r->ini = ini; r->no = r->nn = r->np = 0; r->mal = 0; r->nm = 0;
    size_t base = 0; int txt = 0, nivel = 0, sabe = 0;    // base: dónde empiezan en num los operandos de esta orden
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
            if (RARO(!SITIO(r->num, r->nn, r->cn, 8, 8))) goto mal;
            r->num[r->nn++] = v;
            continue;
        }
        if (c == '%') { while (p < fin && *p != '\n' && *p != '\r') p++; continue; }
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
        if (nivel) { p = q; continue; }                   // true, false, null, R dentro de un diccionario o una lista
        const int op = m > 3 ? O_OTRO : cual(k);
        if (op == O_OTRO) { r->porque = "operador que no conoce"; goto mal; }
        if (RARO(!SITIO(r->o, r->no, r->co, 1, sizeof(Orden)))) goto mal;
        if (txt) {
            if (RARO(!SITIO(r->num, r->nn, r->cn, 8, 8))) goto mal;
            r->nn = base; r->num[r->nn++] = (double)(arg - t); r->num[r->nn++] = (double)(p - t);
        }
        r->o[r->no++] = (Orden){(uint8_t)op, (uint8_t)txt, (uint32_t)(r->nn - base)};
        p = q; base = r->nn; arg = NULL; txt = 0;
        if (op == O_S && r->no >= 3 && sabe) {            // x y m x y l S, sin nada más en el path: un punto
            Orden *o = r->o + r->no - 3; const double *v = r->num + r->nn - 4;
            if (o[0].op == O_m && o[1].op == O_l && o[0].n == 2 && o[1].n == 2 && !o[2].n && v[0] == v[2] && v[1] == v[3]
                && (double)(float)v[0] == v[0] && (double)(float)v[1] == v[1]) {
                const int prev = r->no > 3 ? o[-1].op : O_NADA;
                if (prev == O_PUNTOS || prev == O_NADA || prev >= O_n) {
                    if (RARO(!SITIO(r->pt, r->np, r->cp, 2, 4))) goto mal;
                    r->pt[r->np++] = (float)v[0]; r->pt[r->np++] = (float)v[1];
                    r->nn -= 4; base = r->nn; r->no -= 3;
                    if (prev == O_PUNTOS && r->o[r->no - 1].n < UINT32_MAX) r->o[r->no - 1].n++;
                    else r->o[r->no++] = (Orden){O_PUNTOS, 0, 1};
                }
            }
        }
        if (op >= O_n) sabe = 1;                          // a partir de aquí se sabe que no hay un path a medias
    }
    if (arg) { r->porque = "operandos sin operador"; goto mal; }
    r->fin = (size_t)(p - t);
    return;
mal:
    r->mal = 1; r->fin = (size_t)(p - t);
}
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
static void suelta1(void *v, int i, int hilo) { const Tramo *t = &((Lexico *)v)->tr[i]; (void)hilo; free(t->o); free(t->num); free(t->pt); }
void suelta_lexico(Lexico *l) {
    if (l->ntr) reparte(l->ntr, suelta1, l);
    free(l->tr); l->tr = NULL; l->ntr = 0;
}
