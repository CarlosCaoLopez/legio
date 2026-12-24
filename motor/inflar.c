// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Inflar por trozos. Cada hilo busca un comienzo de bloque creíble, infla dejando marcas donde haría falta la ventana de
// antes (Flate.marcadores_ok) y dice en qué bit acaba. Solo se usan los trozos que cosen: el siguiente es el que empieza
// justo en el bit donde acabó este (Flate.trozos_ok). Un comienzo falso no cose con nadie y se descarta; quien venía por
// detrás sigue leyendo hasta coser con otro. La única cadena en serie son las ventanas de 32 KB (Flate.ventana_ok): pasan de
// trozo en trozo. Lo inflado con marcas no se guarda: solo hace falta su final, así que da vueltas en un anillo que cabe en la L2, y lo que se
// guarda son las fichas (cuántos literales, qué copia). Al llegar la ventana se repiten las copias, ya con los bytes de verdad.
#include "inflar.h"
#include "../gen/cose.h"
#include <sched.h>
#include <sys/mman.h>

size_t INFLAR_TROZO = 1u << 20;
enum { VEN = 32768, LB = 12, DB = 10, MARCA = 0x8000 };
enum { COPIA = 1 << 9, ESPECIAL = 1 << 10 };              // entrada: bits 0-4 largo, 5-8 extra, 9-10 avisos, 16-31 base
typedef struct { uint16_t cuenta[16], sim[288]; } Canon;  // códigos largos: descifrado canónico bit a bit
typedef struct { uint32_t L[1 << LB], D[1 << DB]; Canon cl, cd; } Tablas;
typedef struct { const uint8_t *z; uint64_t bits; } Ent;   // la entrada y su largo en bits

static const uint16_t LBASE[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t LEXTRA[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t DBASE[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t DEXTRA[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

// 57 bits o más desde la posición p; más allá del final, ceros.
EN_LINEA uint64_t mira(const Ent *e, uint64_t p) {
    const uint64_t b = p >> 3, n = e->bits >> 3; uint64_t v = 0;
    if (b + 8 <= n) memcpy(&v, e->z + b, 8);
    else if (b < n) memcpy(&v, e->z + b, (size_t)(n - b));
    return v >> (p & 7);
}
static uint32_t entrada_l(unsigned s, unsigned n) {
    if (s == 256 || s > 285) return ESPECIAL;
    return s < 256 ? n | s << 16 : n | (uint32_t)LEXTRA[s - 257] << 5 | COPIA | (uint32_t)LBASE[s - 257] << 16;
}
static uint32_t entrada_d(unsigned s, unsigned n) { return s > 29 ? ESPECIAL : n | (uint32_t)DEXTRA[s] << 5 | (uint32_t)DBASE[s] << 16; }

// Kraft: 0 completo, >0 incompleto, <0 imposible.
static int sobra(const uint8_t *l, int m, uint16_t cuenta[16]) {
    memset(cuenta, 0, 32);
    for (int i = 0; i < m; i++) cuenta[l[i]]++;
    int q = 1;
    for (int k = 1; k < 16; k++) { q = 2 * q - cuenta[k]; if (q < 0) return q; }
    return q;
}
static void tabla(uint32_t *t, int b, const uint8_t *l, int m, Canon *c, uint32_t (*ent)(unsigned, unsigned)) {
    uint16_t pos[16] = {0}, sig[16] = {0}; unsigned cod = 0;
    for (int k = 1; k < 16; k++) { cod = (cod + (k > 1 ? c->cuenta[k - 1] : 0)) << 1; sig[k] = (uint16_t)cod; if (k > 1) pos[k] = (uint16_t)(pos[k - 1] + c->cuenta[k - 1]); }
    for (int i = 0; i < 1 << b; i++) t[i] = ESPECIAL;
    for (int i = 0; i < m; i++) if (l[i]) {
        const unsigned n = l[i], v = sig[n]++;
        c->sim[pos[n]++] = (uint16_t)i;
        if (n > (unsigned)b) continue;
        unsigned r = 0;
        for (unsigned k = 0; k < n; k++) r |= ((v >> k) & 1) << (n - 1 - k);
        const uint32_t e = ent((unsigned)i, n);
        for (unsigned j = r; j < 1u << b; j += 1u << n) t[j] = e;
    }
}
// Un símbolo por el camino lento. Devuelve símbolo << 4 | largo, o -1.
static int lento(const Canon *c, uint64_t v) {
    int cod = 0, pri = 0, ind = 0;
    for (int k = 1; k < 16; k++) {
        cod |= (int)(v & 1); v >>= 1;
        const int n = c->cuenta[k];
        if (cod - n < pri) return c->sim[ind + cod - pri] << 4 | k;
        ind += n; pri = (pri + n) << 1; cod <<= 1;
    }
    return -1;
}
// Lee la cabecera de un bloque dinámico y hace sus tablas. `estricto`: al buscar, solo códigos completos.
static int cabecera(const Ent *e, uint64_t *pp, Tablas *t, int estricto) {
    static const uint8_t O[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    uint64_t p = *pp, v = mira(e, p);
    const int hl = (int)(v & 31) + 257, hd = (int)((v >> 5) & 31) + 1, hc = (int)((v >> 10) & 15) + 4;
    if (hl > 286 || hd > 30) return 0;
    p += 14; v = mira(e, p);
    uint8_t c[19] = {0}, l[320]; uint16_t cu[16];
    for (int i = 0; i < hc; i++) c[O[i]] = (v >> (3 * i)) & 7;
    p += (uint64_t)(3 * hc);
    if (sobra(c, 19, cu) != 0) return 0;
    uint8_t tc[128]; unsigned cod = 0, sig[8] = {0};
    for (int k = 1; k < 8; k++) { cod = (cod + (k > 1 ? cu[k - 1] : 0)) << 1; sig[k] = cod; }
    memset(tc, 0, sizeof tc);
    for (int i = 0; i < 19; i++) if (c[i]) {
        const unsigned n = c[i], w = sig[n]++; unsigned r = 0;
        for (unsigned k = 0; k < n; k++) r |= ((w >> k) & 1) << (n - 1 - k);
        for (unsigned j = r; j < 128; j += 1u << n) tc[j] = (uint8_t)(n | (unsigned)i << 3);
    }
    for (int i = 0; i < hl + hd;) {
        v = mira(e, p);
        const int n = tc[v & 127] & 7, s = tc[v & 127] >> 3; int r = 1, x = s;
        if (!n) return 0;
        v >>= n; p += (uint64_t)n;
        if (s == 16) { if (!i) return 0; x = l[i - 1]; r = 3 + (int)(v & 3); p += 2; }
        else if (s == 17) { x = 0; r = 3 + (int)(v & 7); p += 3; }
        else if (s == 18) { x = 0; r = 11 + (int)(v & 127); p += 7; }
        if (i + r > hl + hd) return 0;
        while (r--) l[i++] = (uint8_t)x;
    }
    if (p > e->bits || !l[256]) return 0;
    const int a = sobra(l, hl, t->cl.cuenta), b = sobra(l + hl, hd, t->cd.cuenta);
    t->cl.cuenta[0] = t->cd.cuenta[0] = 0;
    int ml = 0, md = 0;                                   // como zlib: un código incompleto solo vale si es de un bit
    for (int i = 0; i < hl; i++) ml = imax(ml, l[i]);
    for (int i = 0; i < hd; i++) md = imax(md, l[hl + i]);
    if (a < 0 || b < 0 || (a > 0 && (estricto || ml > 1)) || (b > 0 && md > 1)) return 0;
    tabla(t->L, LB, l, hl, &t->cl, entrada_l); tabla(t->D, DB, l + hl, hd, &t->cd, entrada_d);
    *pp = p;
    return 1;
}
static void fijas(Tablas *t) {
    uint8_t l[288]; int i = 0;
    for (; i < 144; i++) l[i] = 8;
    for (; i < 256; i++) l[i] = 9;
    for (; i < 280; i++) l[i] = 7;
    for (; i < 288; i++) l[i] = 8;
    sobra(l, 288, t->cl.cuenta); t->cl.cuenta[0] = 0; tabla(t->L, LB, l, 288, &t->cl, entrada_l);
    memset(l, 5, 30); sobra(l, 30, t->cd.cuenta); t->cd.cuenta[0] = 0; tabla(t->D, DB, l, 30, &t->cd, entrada_d);
}

// Salida de un trozo: con marcas (u16) o directa (u8). Mismo código para las dos.
// Con marcas, `b` es el anillo: los VEN de historia delante, y al llenarse su final vuelve al principio (Flate.infla_mas: lo de antes no cuenta).
// `ido` es lo que ya ha salido de él. Una ficha: distancia - 1 (15 bits), largo - 3 (8 bits) y cuántos literales van antes (9 bits); con SOLO, SOLO
// literales y ninguna copia. Los del final se quedan en `lit`, sin ficha.
typedef struct { void *b; size_t cap, n; int fija; uint64_t ido; uint32_t *fic; uint8_t *lit; size_t nf, cf, nl, cl, ul; } Sal;   // `n` cuenta elementos; ul: literales ya en fichas
enum { ANILLO = VEN + (96 << 10), SOLO = 511 };
static int fichas_caben(Sal *s) {                         // sitio para lo que salga de una vuelta entera del anillo, y de sobra
    const size_t deben = (s->nl - s->ul) / SOLO;          // los literales sin ficha se apuntan todos con la próxima copia: tras mucho sin comprimir son muchas
    if (s->cf - s->nf < ANILLO + deben) { const size_t c = s->cf * 2 + 2 * ANILLO + deben; void *p = realloc(s->fic, c * sizeof *s->fic); if (!p) return 0; s->fic = p; s->cf = c; }
    if (s->cl - s->nl < 2 * ANILLO) { const size_t c = s->cl * 2 + 4 * ANILLO; void *p = realloc(s->lit, c); if (!p) return 0; s->lit = p; s->cl = c; }
    return 1;
}
static int hueco(Sal *s, size_t mas, size_t tam) {
    if (s->fic) {
        if (s->n + mas > s->cap) { uint16_t *b = s->b; const size_t k = s->n - VEN; memmove(b, b + k, VEN * sizeof *b); s->n = VEN; s->ido += k; }
        return s->n + mas <= s->cap && fichas_caben(s);
    }
    if (s->n + mas <= s->cap) return 1;
    if (s->fija) return 0;
    size_t c = s->cap * 2; if (c < s->n + mas) c = s->n + mas;
    void *p = realloc(s->b, c * tam);
    if (!p) return 0;
    s->b = p; s->cap = c;
    return 1;
}
// Un bloque entero desde *pp. 1 bien (y *fin si era el último), 0 mal.
#define BLOQUE(NOMBRE, E, FICHAS)                                                                                       \
static int NOMBRE(const Ent *e, uint64_t *pp, Tablas *t, Sal *s, int *fin, uint64_t tope) {                            \
    uint64_t p = *pp, v = mira(e, p);                                                                                  \
    if (p + 3 > e->bits) return 0;                                                                                     \
    *fin = (int)(v & 1); const int tipo = (int)(v >> 1) & 3; p += 3;                                                   \
    if (tipo == 3) return 0;                                                                                           \
    if (tipo == 0) {                                                                                                   \
        p = (p + 7) & ~UINT64_C(7); v = mira(e, p); p += 32;                                                           \
        const unsigned n = v & 0xffff;                                                                                 \
        if (((v >> 16) & 0xffff) != (n ^ 0xffff) || p + 8 * (uint64_t)n > e->bits || s->ido + s->n + n > tope || !hueco(s, n, sizeof(E))) return 0; \
        E *o = (E *)s->b + s->n; const uint8_t *i = e->z + (p >> 3);                                                   \
        for (unsigned k = 0; k < n; k++) o[k] = i[k];                                                                  \
        if (FICHAS) { memcpy(s->lit + s->nl, i, n); s->nl += n; }                                                      \
        s->n += n; *pp = p + 8 * (uint64_t)n; return 1;                                                                \
    }                                                                                                                  \
    if (tipo == 1) fijas(t); else if (!cabecera(e, &p, t, 0)) return 0;                                                \
    const uint32_t *L = t->L, *D = t->D; const uint8_t *z = e->z; const uint64_t nb = e->bits >> 3;                    \
    if (FICHAS && !hueco(s, 1024, sizeof(E))) return 0;                                                                \
    uint32_t *fic = FICHAS ? s->fic + s->nf : NULL; uint8_t *lit = FICHAS ? s->lit + s->nl : NULL; size_t ul = s->ul; uint64_t queda = tope - s->ido; \
    E *b = s->b; size_t n = s->n, lim = s->cap > 320 ? s->cap - 320 : 0;                                               \
    uint64_t ip = p >> 3, bb; unsigned bc;                                                                             \
    { bb = mira(e, p & ~UINT64_C(7)) >> (p & 7); bc = 56 - (unsigned)(p & 7); bb &= (UINT64_C(1) << bc) - 1; ip += 7; }  \
    for (;;) {                                                                                                         \
        if (RARO(n > lim)) {                                                                                           \
            s->n = n;                                                                                                  \
            if (FICHAS) { s->nf = (size_t)(fic - s->fic); s->nl = (size_t)(lit - s->lit); s->ul = ul; }                \
            if (!hueco(s, s->fija ? 0 : 1024, sizeof(E))) return 0;                                                    \
            if (FICHAS) { n = s->n; fic = s->fic + s->nf; lit = s->lit + s->nl; queda = tope - s->ido; }               \
            b = s->b;                                                                                                  \
            if (!s->fija) lim = s->cap - 320;                                                                          \
        }                                                                                                              \
        /* rellena a 56 bits o más; pasado el final entran ceros y lo caza la comprobación de abajo */                 \
        if (RARO(ip + 8 > nb)) { Ent q = *e; if (ip > nb + 64) return 0; bb |= mira(&q, ip << 3) << bc; }              \
        else { uint64_t w; memcpy(&w, z + ip, 8); bb |= w << bc; }                                                     \
        ip += (63 - bc) >> 3; bc |= 56;                                                                                \
        uint32_t x = L[bb & ((1 << LB) - 1)];                                                                          \
        if (!(x & (COPIA | ESPECIAL)) && n <= lim) {                                                                   \
            bb >>= x & 31; bc -= x & 31; b[n++] = (E)(x >> 16); if (FICHAS) *lit++ = (uint8_t)(x >> 16); x = L[bb & ((1 << LB) - 1)];                           \
            if (!(x & (COPIA | ESPECIAL))) {                                                                           \
                bb >>= x & 31; bc -= x & 31; b[n++] = (E)(x >> 16); if (FICHAS) *lit++ = (uint8_t)(x >> 16); continue;                                          \
            }                                                                                                          \
        }                                                                                                              \
        unsigned larg, dist;                                                                                           \
        if (RARO(x & ESPECIAL)) {                                                                                      \
            const int q = lento(&t->cl, bb);                                                                           \
            if (q < 0) return 0;                                                                                       \
            const unsigned si = (unsigned)q >> 4, k = (unsigned)q & 15;                                                \
            if (si == 256) { bb >>= k; bc -= k; break; }                                                               \
            x = entrada_l(si, k); if (x & ESPECIAL) return 0;                                                          \
        }                                                                                                              \
        bb >>= x & 31; bc -= x & 31;                                                                                   \
        if (!(x & COPIA)) { if (RARO(n >= s->cap)) return 0; b[n++] = (E)(x >> 16); if (FICHAS) *lit++ = (uint8_t)(x >> 16); continue; }                        \
        unsigned ex = (x >> 5) & 15; larg = (x >> 16) + ((unsigned)bb & ((1u << ex) - 1)); bb >>= ex; bc -= ex;        \
        if (RARO(bc < 30)) { if (ip + 8 <= nb) { uint64_t w; memcpy(&w, z + ip, 8); bb |= w << bc; } else bb |= mira(e, ip << 3) << bc; ip += (63 - bc) >> 3; bc |= 56; } \
        x = D[bb & ((1 << DB) - 1)];                                                                                   \
        if (RARO(x & ESPECIAL)) { const int q = lento(&t->cd, bb); if (q < 0) return 0; x = entrada_d((unsigned)q >> 4, (unsigned)q & 15); if (x & ESPECIAL) return 0; } \
        bb >>= x & 31; bc -= x & 31; ex = (x >> 5) & 15;                                                               \
        dist = (x >> 16) + ((unsigned)bb & ((1u << ex) - 1)); bb >>= ex; bc -= ex;                                     \
        if (RARO(dist > n || n + larg > queda)) return 0;                                                              \
        if (RARO(n + larg > s->cap)) return 0;                                                                         \
        E *o = b + n; const E *d = o - dist;                                                                           \
        if (n + larg + 16 <= s->cap && dist >= 16) for (unsigned k = 0; k < larg; k += 16) memcpy(o + k, d + k, 16 * sizeof(E)); \
        else for (unsigned k = 0; k < larg; k++) o[k] = d[k];                                                          \
        if (FICHAS) {                                                                                                  \
            size_t nl = (size_t)(lit - s->lit) - ul; ul += nl; while (RARO(nl >= SOLO)) { *fic++ = (uint32_t)SOLO << 23; nl -= SOLO; } \
            *fic++ = (dist - 1) | (larg - 3) << 15 | (uint32_t)nl << 23;                                               \
        }                                                                                                              \
        n += larg;                                                                                                     \
    }                                                                                                                  \
    s->n = n;                                                                                                          \
    if (FICHAS) { s->nf = (size_t)(fic - s->fic); s->nl = (size_t)(lit - s->lit); s->ul = ul; }                        \
    p = (ip << 3) - bc;                                                                                                \
    if (p > e->bits) return 0;                                                                                         \
    *pp = p;                                                                                                           \
    return 1;                                                                                                          \
}
BLOQUE(bloque8, uint8_t, 0)
BLOQUE(bloque16, uint16_t, 1)

// Salta la cabecera zlib si la hay. Devuelve el primer bit de datos.
static uint64_t principio(const uint8_t *z, size_t n) {
    return n >= 2 && (z[0] & 15) == 8 && (z[0] >> 4) <= 7 && ((z[0] << 8 | z[1]) % 31) == 0 && !(z[1] & 32) ? 16 : 0;
}
int64_t inflar_serie(const uint8_t *z, size_t n, uint8_t *sal, size_t cap) {
    const Ent e = {z, (uint64_t)n * 8};
    uint64_t p = principio(z, n); int fin = 0;
    Tablas *t = malloc(sizeof *t); Sal s = {.b = sal, .cap = cap, .fija = 1};
    if (!t) return -1;
    while (!fin) if (!bloque8(&e, &p, t, &s, &fin, cap)) { free(t); return -1; }
    free(t);
    return (int64_t)s.n;
}

typedef struct { uint64_t ini; atomic_int visto; int hay; } Trozo;   // visto: 0 sin buscar, 1 buscando, 2 ya
// El testigo pasa de trozo en trozo por la cadena: a quién le toca, qué posición de la salida es la suya y los 32 KB de antes.
typedef struct { _Alignas(64) atomic_int toca; uint64_t pos; uint8_t ven[VEN]; } Testigo;
typedef struct { Ent e; Trozo *t; int n; uint64_t nominal, paso, tope; Destino d; Acaba acaba; void *ctx; uint8_t *mem; Tablas *tab; Sal *s; uint8_t **buf, **tr; atomic_int mal; uint16_t kraft[4096]; Testigo w; } Obra;
enum { NADIE = INT32_MAX };

static void espera(int *k) {
#if defined(__x86_64__)
    __builtin_ia32_pause();
#else
    __asm__ volatile("yield");
#endif
    if (++*k > 4096) { sched_yield(); *k = 0; }
}
static uint64_t desde(const Obra *o, int i) { return o->nominal + (uint64_t)i * o->paso; }
// Lo primero que mira cabecera(): los largos del código de códigos, de 3 bits, tienen que dar un código completo. Aquí, sumando 2^(7 - largo) de cuatro
// en cuatro con una tabla: casi todos los comienzos falsos caen aquí, y así cuestan unas pocas lecturas. `v`: cuántos hay (4 bits) y los largos.
static void kraft4(uint16_t *k) { for (unsigned i = 0; i < 4096; i++) { k[i] = 0; for (unsigned j = 0; j < 12; j += 3) { const unsigned l = i >> j & 7; k[i] = (uint16_t)(k[i] + (l ? 128 >> l : 0)); } } }
EN_LINEA int puede(uint64_t v, const uint16_t *k) {
    const unsigned n = 3 * ((unsigned)(v & 15) + 4); v = v >> 4 & ((UINT64_C(1) << (n < 51 ? n : 51)) - 1);   // de 18 y 19 largos solo llegan enteros 17
    const unsigned s = k[v & 4095] + k[v >> 12 & 4095] + k[v >> 24 & 4095] + k[v >> 36 & 4095] + k[v >> 48];
    return n <= 51 ? s == 128 : s <= 128;
}
static void busca(Obra *o, int i, Tablas *tb) {           // la hace quien antes la necesite; los demás esperan a que acabe
    Trozo *t = &o->t[i]; int libre = 0, k = 0;
    if (atomic_load_explicit(&t->visto, memory_order_acquire) == 2) return;
    if (!atomic_compare_exchange_strong(&t->visto, &libre, 1)) { while (atomic_load_explicit(&t->visto, memory_order_acquire) != 2) espera(&k); return; }
    const uint64_t a = desde(o, i), b = a + o->paso < o->e.bits ? a + o->paso : o->e.bits;
    enum { DE_UNA = 44 };                                 // posiciones que se miran a la vez: mira() da 57 bits y cada una necesita 13
    for (uint64_t p = a; p < b && !t->hay; p += DE_UNA) {
        const uint64_t v = mira(&o->e, p);
        // Empieza por 0, 0, 1 (no es el último y es dinámico), y ninguno de los dos números de 5 bits que siguen es 30 ni 31.
        uint64_t m = ~v & ~(v >> 1) & v >> 2 & ~(v >> 4 & v >> 5 & v >> 6 & v >> 7) & ~(v >> 9 & v >> 10 & v >> 11 & v >> 12) & ((UINT64_C(1) << DE_UNA) - 1);
        for (; m; m &= m - 1) {
            uint64_t q = p + (uint64_t)__builtin_ctzll(m); if (q >= b) break;
            if (!puede(mira(&o->e, q + 13), o->kraft)) continue;
            q += 3; if (cabecera(&o->e, &q, tb, 1)) { t->ini = p + (uint64_t)__builtin_ctzll(m); t->hay = 1; break; }
        }
    }
    atomic_store_explicit(&t->visto, 2, memory_order_release);
}
// Un valor de 16 bits es un byte o una marca: qué byte sale de cada uno, en una tabla. Solo para la ventana que se pasa al siguiente.
static void traduce(uint8_t *tr, const uint8_t *ven) { for (int i = 0; i < 256; i++) tr[i] = (uint8_t)i; memcpy(tr + MARCA, ven, VEN); }
EN_LINEA void resuelve(const uint16_t *a, size_t n, const uint8_t *tr, uint8_t *o) {
    size_t k = 0;
    for (; k + 8 <= n; k += 8) { uint64_t v = 0; for (int j = 7; j >= 0; j--) v = v << 8 | tr[a[k + (size_t)j]]; memcpy(o + k, &v, 8); }
    for (; k < n; k++) o[k] = tr[a[k]];
}
// ¿Ninguna copia se sale del principio del flujo? Solo puede pasar a menos de VEN bytes de él.
static int desde_dentro(const Sal *s, uint64_t pos) {
    for (size_t i = 0; i < s->nf && pos < VEN; i++) {
        const uint32_t x = s->fic[i], nl = x >> 23; pos += nl; if (nl == SOLO) continue;
        if ((x & 0x7fff) + 1 > pos) return 0;
        pos += (x >> 15 & 255) + 3;
    }
    return 1;
}
// Repite los literales y las copias desde la ventana de verdad y va entregando.
typedef struct { Obra *o; uint64_t pos; int h; } Entrega;
static void entrega(const Entrega *e, uint64_t ya, const uint8_t *b, size_t n) { if (e->o->mem) memcpy(e->o->mem + e->pos + ya, b, n); else e->o->d(e->o->ctx, e->pos + ya, b, n, e->h); }
enum { PASO = 1 << 16, SOBRA = 1024 };                    // se entrega de 64 en 64 KB: no sale de la L2
static void repite(const Sal *s, uint8_t *buf, const Entrega *e) {   // buf: VEN bytes de ventana, y sitio para PASO + SOBRA
    const uint32_t *f = s->fic, *const ff = f + s->nf; const uint8_t *l = s->lit; uint8_t *const b0 = buf + VEN, *o = b0, *const lim = b0 + PASO; uint64_t ya = 0;
    #define VACIA() do { entrega(e, ya, b0, PASO); ya += PASO; const size_t r = (size_t)(o - lim); memmove(buf, lim - VEN, VEN + r); o = b0 + r; } while (0)
    for (; f < ff; f++) {
        if (RARO(o >= lim)) VACIA();
        const uint32_t x = *f; const size_t nl = x >> 23, dist = (x & 0x7fff) + 1, larg = (x >> 15 & 255) + 3;
        memcpy(o, l, 16); if (RARO(nl > 16)) memcpy(o + 16, l + 16, nl - 16);   // detrás del último literal hay sitio de sobra
        o += nl; l += nl; if (RARO(nl == SOLO)) continue;
        const uint8_t *d = o - dist;
        if (dist >= 16) { memcpy(o, d, 16); if (larg > 16) for (size_t k = 16; k < larg; k += 16) memcpy(o + k, d + k, 16); }
        else for (size_t k = 0; k < larg; k++) o[k] = d[k];
        o += larg;
    }
    for (size_t q = s->nl - s->ul; q;) { if (o >= lim) VACIA(); const size_t n = q < SOLO ? q : SOLO; memcpy(o, l, n); o += n; l += n; q -= n; }
    if (o >= lim) VACIA();
    if (o > b0) entrega(e, ya, b0, (size_t)(o - b0));
}
static void trozo(void *c, int i, int h) {
    Obra *o = c; Tablas *tb = &o->tab[h]; Sal *s = &o->s[h]; int sig = i + 1, fin = 0, ok = 0, k = 0, toca;
    if (i) busca(o, i, tb);
    if (!o->t[i].hay || atomic_load(&o->mal)) return;     // nadie acabará aquí: la cadena lo salta
    if (!s->b) { s->cap = ANILLO; s->b = malloc(ANILLO * sizeof(uint16_t)); }
    s->nf = s->nl = s->ul = 0; s->ido = 0; s->n = VEN; if (!s->b || !fichas_caben(s)) { atomic_store(&o->mal, 1); return; }
    uint16_t *b = s->b; for (int j = 0; j < VEN; j++) b[j] = (uint16_t)(MARCA | j);
    uint64_t p = o->t[i].ini;
    while (bloque16(&o->e, &p, tb, s, &fin, o->tope + VEN)) {
        if (fin) { ok = 1; break; }
        while (sig < o->n && p >= desde(o, sig)) { busca(o, sig, tb); if (o->t[sig].hay && o->t[sig].ini >= p) break; sig++; }
        if (sig < o->n && p >= desde(o, sig) && cose(p, o->t[sig].ini)) { ok = 1; break; }
        if (atomic_load_explicit(&o->w.toca, memory_order_relaxed) > i || atomic_load_explicit(&o->mal, memory_order_relaxed)) return;   // era un comienzo falso
    }
    // Todos los de antes ya están en marcha, así que el testigo llega o pasa de largo.
    while ((toca = atomic_load_explicit(&o->w.toca, memory_order_acquire)) < i) { if (atomic_load_explicit(&o->mal, memory_order_relaxed)) return; espera(&k); }
    if (toca > i) return;
    const uint64_t m = s->ido + s->n - VEN, pos = o->w.pos;
    if (!ok || m > o->tope - pos || !desde_dentro(s, pos)) goto mal;   // después de pasar el testigo ya no se puede fallar
    if (!o->tr[h] && !(o->tr[h] = calloc(1, 1u << 16))) goto mal;
    if (!o->buf[h] && !(o->buf[h] = malloc(VEN + PASO + SOBRA))) goto mal;
    memcpy(o->buf[h], o->w.ven, VEN); traduce(o->tr[h], o->w.ven);
    resuelve(b + s->n - VEN, VEN, o->tr[h], o->w.ven);    // los últimos VEN del anillo, con las marcas que queden de la ventana de antes (Flate.ventana_ok)
    o->w.pos = pos + m; atomic_store_explicit(&o->w.toca, fin ? NADIE : sig, memory_order_release);
    repite(s, o->buf[h], &(Entrega){o, pos, h});
    if (o->acaba && m) o->acaba(o->ctx, pos + m, h);
    return;
mal: atomic_store(&o->mal, 1);
}
static int64_t obra(const uint8_t *z, size_t n, uint8_t *mem, Destino d, Acaba acaba, void *ctx, uint64_t tope, size_t bytes) {
    const int nh = hilos_cuantos(); const uint64_t p = principio(z, n), bits = (uint64_t)n * 8; if (p >= bits) return -1;
    Obra *o = aligned_alloc(64, (sizeof *o + 63) & ~(size_t)63); if (!o) return -1;
    memset(o, 0, sizeof *o); o->e = (Ent){z, bits}; o->nominal = p; o->paso = (uint64_t)bytes * 8; o->tope = tope; o->d = d; o->acaba = acaba; o->ctx = ctx; o->mem = mem; kraft4(o->kraft);
    const uint64_t nt = (bits - p + o->paso - 1) / o->paso; int64_t r = -1;
    if (nt < NADIE) {
        o->n = (int)nt; o->t = calloc((size_t)nt, sizeof(Trozo)); o->tab = malloc((size_t)nh * sizeof(Tablas)); o->s = calloc((size_t)nh, sizeof(Sal)); o->buf = calloc((size_t)nh, sizeof *o->buf); o->tr = calloc((size_t)nh, sizeof *o->tr);
        if (o->t && o->tab && o->s && o->buf && o->tr) {
            o->t[0].ini = p; o->t[0].hay = 1; atomic_store(&o->t[0].visto, 2);   // el primero empieza donde el flujo: seguro
            reparte(o->n, trozo, o);
            if (!atomic_load(&o->mal) && atomic_load(&o->w.toca) == NADIE) r = (int64_t)o->w.pos;
        }
        if (o->s) for (int k = 0; k < nh; k++) { free(o->s[k].b); free(o->s[k].fic); free(o->s[k].lit); }
        if (o->buf) for (int k = 0; k < nh; k++) free(o->buf[k]);
        if (o->tr) for (int k = 0; k < nh; k++) free(o->tr[k]);
        free(o->t); free(o->tab); free(o->s); free(o->buf); free(o->tr);
    }
    free(o); return r;
}
int64_t inflar_a(const uint8_t *z, size_t n, Destino d, void *ctx, uint64_t tope, size_t trozo) { return obra(z, n, NULL, d, NULL, ctx, tope, trozo); }
int64_t inflar_a_tramos(const uint8_t *z, size_t n, Destino d, Acaba a, void *ctx, uint64_t tope, size_t trozo) { return obra(z, n, NULL, d, a, ctx, tope, trozo); }

static size_t reserva(uint64_t n) { return (size_t)((n + 64 + 16383) & ~UINT64_C(16383)); }
int64_t inflar_todo(const uint8_t *z, size_t n, uint8_t **sal, uint64_t tope) { return inflar_entre(z, n, sal, tope, 0, 0); }
int64_t inflar_entre(const uint8_t *z, size_t n, uint8_t **sal, uint64_t tope, size_t antes, size_t detras) {
    // Deflate no pasa de 1032 a 1: se reserva solo el sitio y se gasta lo que se escriba.
    uint64_t max = (uint64_t)n * 1032 + 65536; if (max > tope) max = tope;
    if (antes > (size_t)1 << 40 || detras > (size_t)1 << 40) return -1;
    const size_t cab = reserva(antes + max + detras);
    uint8_t *m = mmap(NULL, cab, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON | MAP_NORESERVE, -1, 0);
    if (m == MAP_FAILED) return -1;
#ifdef MADV_HUGEPAGE
    if (n >= 1u << 20) madvise(m, cab, MADV_HUGEPAGE);
#endif
    const int64_t r = n < 2 * INFLAR_TROZO || hilos_cuantos() == 1 ? inflar_serie(z, n, m + antes, (size_t)max) : obra(z, n, m + antes, NULL, NULL, NULL, max, INFLAR_TROZO);
    if (r < 0) { munmap(m, cab); return -1; }
    const size_t todo = antes + (size_t)r + detras, util = reserva(todo);
    if (util < cab) munmap(m + util, cab - util);
    memset(m + todo, 0, 64);
    *sal = m;
    return r;
}
void inflar_suelta(uint8_t *s, int64_t n) { if (s) devuelve(s, reserva((uint64_t)n)); }
