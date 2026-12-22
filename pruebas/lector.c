/* ¿Cuánto cuesta leer los operandos de un contenido? Tres maneras:

     1. Byte a byte. El predictor acierta casi todos los saltos y el puntero avanza sin esperar a nadie.
     2. De 8 en 8 con las hojas demostradas (lean/Hojas.lean). Menos instrucciones, pero cada número espera a que se
        calcule dónde acaba el anterior.
     3. Índice y conversión: primero, 64 bytes de una vez, dónde empieza y acaba cada palabra; después, cada número
        con las mismas hojas y sin depender del anterior.

   En x86 (Xeon a 3,0 GHz, gcc y clang) gana la 1 en los cinco textos probados: la 2 va a 0,44-0,61x y la 3, a
   0,53-0,88x. En ARM no está medido. Demostrado no quiere decir rápido.

     python3 flujo.py [fichero.pdf] && lake -d ../lean exe emisor .
     cc -O3 -mcpu=native lector.c -o lector && ./lector flujo.txt          (en x86, -march=native)

   Banco de medida, no el lector del motor: no entiende cadenas, diccionarios, comentarios ni imágenes en línea. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "hojas.h"

typedef struct { double suma; uint64_t numeros, ops, raros; } Total;
static const double DIEZ[] = {1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static inline int digito(uint8_t c) { return (uint8_t)(c - '0') < 10; }

/* Byte a byte: mantisa entera y una sola división, que da el double más cercano mientras quepa en 2^53. */
static inline const uint8_t *numero_1(const uint8_t *p, double *v) {
    int neg = 0, dec = 0; uint64_t m = 0;
    if (*p == '-' || *p == '+') neg = *p++ == '-';
    for (; digito(*p); p++) m = m * 10 + (uint64_t)(*p - '0');
    if (*p == '.') for (p++; digito(*p); p++, dec++) m = m * 10 + (uint64_t)(*p - '0');
    double d = (double)m / DIEZ[dec];
    *v = neg ? -d : d;
    return p;
}
/* Los dígitos que haya al principio de 8 bytes: cuántos son y cuánto valen. */
static inline unsigned tramo(const uint8_t *p, uint64_t *valor) {
    uint64_t w; memcpy(&w, p, 8);
    uint64_t m = no_digito(w);
    unsigned n = m ? (unsigned)__builtin_ctzll(m) >> 3 : 8;
    *valor = n ? ocho_digitos(w << (64 - 8 * n)) : 0;        /* por delante entran ceros: Hojas.ocho_ok solo mira 4 bits */
    return n;
}
static inline const uint8_t *numero_8(const uint8_t *p, double *v, uint64_t *raros) {
    static const uint64_t D[] = {1, 10, 100, 1000, 10000, 100000, 1000000, 10000000, 100000000};
    const uint8_t *q = p + (*p == '-');
    uint64_t a, b = 0; unsigned n = tramo(q, &a), k = 0;
    if (q[n] == '.') { k = tramo(q + n + 1, &b); q += n + 1 + k; } else q += n;
    if (__builtin_expect(digito(*q) || *p == '+', 0)) { ++*raros; return numero_1(p, v); }   /* más de 8 seguidos */
    double d = (double)(a * D[k] + b) / DIEZ[k];              /* mantisa <= 10^16; si pasa de 2^53, ver abajo */
    if (__builtin_expect(a * D[k] + b > (UINT64_C(1) << 53), 0)) ++*raros;
    *v = *p == '-' ? -d : d;
    return q;
}
#define BUCLE(NUMERO) \
    Total t = {0, 0, 0, 0}; double pila[64]; unsigned n = 0; \
    while (p < fin) { \
        uint8_t c = *p; \
        if (digito(c) || c == '-' || c == '.' || c == '+') { p = NUMERO; n = (n + 1) & 63; t.numeros++; p += *p <= ' '; } \
        else if (c <= ' ') p++; \
        else { for (unsigned i = 0; i < n; i++) t.suma += pila[i]; n = 0; t.ops++; do p++; while (*p > ' '); p++; } \
    } \
    return t;
static __attribute__((noinline)) Total lee_1(const uint8_t *p, const uint8_t *fin) { BUCLE(numero_1(p, &pila[n])) }
static __attribute__((noinline)) Total lee_8(const uint8_t *p, const uint8_t *fin) { BUCLE(numero_8(p, &pila[n], &t.raros)) }


/* ---- 3: índice y conversión */
#if defined(__aarch64__)
#include <arm_neon.h>
static inline uint64_t blancos(const uint8_t *p) {           /* bit i: p[i] <= ' ' */
    const uint8x16_t b = {1, 2, 4, 8, 16, 32, 64, 128, 1, 2, 4, 8, 16, 32, 64, 128}, e = vdupq_n_u8(' ');
    uint8x16_t a0 = vandq_u8(vcleq_u8(vld1q_u8(p), e), b), a1 = vandq_u8(vcleq_u8(vld1q_u8(p + 16), e), b);
    uint8x16_t a2 = vandq_u8(vcleq_u8(vld1q_u8(p + 32), e), b), a3 = vandq_u8(vcleq_u8(vld1q_u8(p + 48), e), b);
    a0 = vpaddq_u8(vpaddq_u8(a0, a1), vpaddq_u8(a2, a3));
    return vgetq_lane_u64(vreinterpretq_u64_u8(vpaddq_u8(a0, a0)), 0);
}
#elif defined(__SSE2__)
#include <emmintrin.h>
static inline uint64_t blancos(const uint8_t *p) {
    uint64_t m = 0; const __m128i e = _mm_set1_epi8(' ');
    for (int i = 0; i < 4; i++) {
        __m128i x = _mm_loadu_si128((const __m128i *)(const void *)(p + 16 * i));
        m |= (uint64_t)(uint32_t)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_min_epu8(x, e), x)) << (16 * i);
    }
    return m;
}
#endif
/* Un número de hasta 16 caracteres que ACABA en q (excluido), leído hacia atrás: el punto se quita corriendo un
   sitio lo que va delante de él. */
static inline double numero_fin(const uint8_t *p, const uint8_t *q, uint64_t *raros) {
    const int neg = *p == '-';
    const unsigned l = (unsigned)(q - p) - (unsigned)(neg | (*p == '+'));
    if (__builtin_expect(l > 16, 0)) { double d; ++*raros; numero_1(p, &d); return d; }
    uint64_t lo, hi; memcpy(&lo, q - 16, 8); memcpy(&hi, q - 8, 8);         /* hi: los 8 últimos */
    if (l <= 8) { lo = 0; hi &= ~UINT64_C(0) << (8 * (8 - l)); } else lo &= ~UINT64_C(0) << (8 * (16 - l));
    uint64_t t = hi ^ UINT64_C(0x2E2E2E2E2E2E2E2E);                         /* '.' -> 0 */
    t = ~(((t & UINT64_C(0x7F7F7F7F7F7F7F7F)) + UINT64_C(0x7F7F7F7F7F7F7F7F)) | t | UINT64_C(0x7F7F7F7F7F7F7F7F));
    unsigned k = 0;
    if (t) {
        k = (unsigned)__builtin_clzll(t) >> 3;                              /* dígitos detrás del punto */
        const uint64_t m = k ? ~UINT64_C(0) << (8 * (8 - k)) : 0;
        hi = (hi & m) | (((hi << 8) | (lo >> 56)) & ~m); lo <<= 8;
    } else if (l > 8 && memchr(p, '.', l)) { double d; ++*raros; numero_1(p, &d); return d; }
    const double d = (double)(ocho_digitos(lo) * 100000000 + ocho_digitos(hi)) / DIEZ[k];
    return neg ? -d : d;
}
static __attribute__((noinline)) Total lee_i(const uint8_t *p, const uint8_t *fin) {
    enum { BLOQUES = 64 };                                                  /* 4 KB de texto por vuelta */
    static uint32_t pos[BLOQUES * 64 + 66];
    Total t = {0, 0, 0, 0}; double pila[64]; unsigned n = 0, m = 0; uint64_t antes = 1;
    const uint8_t *base = p;
    for (; p < fin; p += BLOQUES * 64) {
        for (int i = 0; i < BLOQUES && p + 64 * i < fin; i++) {
            uint64_t b = blancos(p + 64 * i), c = b ^ (b << 1 | antes);     /* cambios: principio, fin, principio... */
            antes = b >> 63;
            const uint32_t o = (uint32_t)(p + 64 * i - base);
            const unsigned k = (unsigned)__builtin_popcountll(c);
            for (unsigned j = 0; j < k; j += 4) for (unsigned e = 0; e < 4; e++) {  /* de 4 en 4: casi sin fallos de salto */
                pos[m + j + e] = o + (uint32_t)(c ? __builtin_ctzll(c) : 0); c &= c - 1;
            }
            m += k;
        }
        if (p + BLOQUES * 64 >= fin && (m & 1)) pos[m++] = (uint32_t)(fin - base);  /* la última palabra acaba con el texto */
        unsigned j = 0;
        for (; j + 2 <= m; j += 2) {
            const uint8_t *a = base + pos[j], *z = base + pos[j + 1];
            if (digito(*a) || *a == '-' || *a == '.' || *a == '+') { pila[n] = numero_fin(a, z, &t.raros); n = (n + 1) & 63; t.numeros++; }
            else { for (unsigned i = 0; i < n; i++) t.suma += pila[i]; n = 0; t.ops++; }
        }
        if (j < m) pos[0] = pos[j];                                         /* palabra a medias: sigue en la otra vuelta */
        m -= j;
    }
    return t;
}

int main(int argc, char **argv) {
    FILE *f = fopen(argc > 1 ? argv[1] : "flujo.txt", "rb");
    if (!f) { fputs("falta flujo.txt: python3 flujo.py\n", stderr); return 1; }
    fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); rewind(f);
    uint8_t *b = calloc(n + 256, 1);
    if (!b || fread(b + 64, 1, n, f) != n) return 1;
    b += 64;                                                                /* se lee hacia atrás */
    Total (*lee[])(const uint8_t *, const uint8_t *) = {lee_1, lee_8, lee_i};
    static const char *que[] = {"byte a byte", "de 8 en 8", "índice y conversión"};
    double m[3] = {1e9, 1e9, 1e9}; Total t[3]; int mal = 0;
    for (int r = 0; r < 9; r++) for (int q = 0; q < 3; q++) {
        double t0 = ahora(); t[q] = lee[q](b, b + n); t0 = ahora() - t0;
        if (t0 < m[q]) m[q] = t0;
    }
    printf("%.1f MB, %.2f M números, %.2f M operadores\n", (double)n / 1e6, (double)t[0].numeros / 1e6, (double)t[0].ops / 1e6);
    for (int q = 0; q < 3; q++) {
        int igual = !memcmp(&t[0].suma, &t[q].suma, 8) && t[0].numeros == t[q].numeros && t[0].ops == t[q].ops;
        mal |= !igual;
        printf("%-20s %7.1f ms  %5.2f GB/s  %.2fx  %s\n", que[q], m[q] * 1e3, (double)n / m[q] / 1e9, m[0] / m[q], igual ? "mismos números, bit a bit" : "DISTINTO");
    }
    free(b - 64);
    return mal;
}
