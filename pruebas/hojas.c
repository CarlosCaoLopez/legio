/* Compara el C que emite lean/Hojas.lean con la versión ingenua. El teorema ya cubre todas las entradas; esto
   comprueba el impresor y el compilador.
     lake -d ../lean exe emisor . && cc -O3 hojas.c -o hojas && ./hojas */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "hojas.h"

static uint64_t s = 0x9E3779B97F4A7C15u;
static uint64_t azar(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s * UINT64_C(0x2545F4914F6CDD1D); }
static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }

static uint64_t ocho_ingenuo(const char *p) { uint64_t v = 0; for (int i = 0; i < 8; i++) v = v * 10 + (uint64_t)(p[i] - '0'); return v; }

int main(void) {
    long mal = 0;
    for (int n = 0; n < 20000000; n++) {
        uint64_t v = azar();
        if (n & 1) v = (v & UINT64_C(0x0F0F0F0F0F0F0F0F)) | UINT64_C(0x3030303030303030);  /* casi todo dígitos */
        uint8_t b[8]; memcpy(b, &v, 8);
        uint64_t m = 0;
        for (int i = 0; i < 8; i++) m |= (uint64_t)(b[i] < '0' || b[i] > '9' ? 0x80 : 0) << (8 * i);
        mal += m != no_digito(v);
        char t[8]; for (int i = 0; i < 8; i++) t[i] = (char)('0' + (v >> (8 * i)) % 10);
        uint64_t w; memcpy(&w, t, 8);
        mal += ocho_ingenuo(t) != ocho_digitos(w);
    }
    for (uint64_t x = 0; x <= 65025; x++) {                              /* todas las entradas, en los 4 canales */
        uint64_t y = entre255x4(x | (65025 - x) << 16 | x << 32 | (65025 - x) << 48);
        uint64_t a = (x + 127) / 255, b = (65025 - x + 127) / 255;
        mal += y != (a | b << 16 | a << 32 | b << 48);
    }
    enum { N = 1 << 15 };                                                /* 256 KB de texto: cabe en L2 */
    static char txt[8 * N]; for (int i = 0; i < 8 * N; i++) txt[i] = (char)('0' + azar() % 10);
    double ta = 1e9, tb = 1e9; volatile uint64_t suma = 0;
    for (int r = 0; r < 50; r++) {
        uint64_t x = 0; double t0 = ahora();
        for (int i = 0; i < N; i++) x += ocho_ingenuo(txt + 8 * i);
        double t1 = ahora(); uint64_t y = 0;
        for (int i = 0; i < N; i++) { uint64_t w; memcpy(&w, txt + 8 * i, 8); y += ocho_digitos(w); }
        double t2 = ahora(); mal += x != y; suma += x;
        if (t1 - t0 < ta) ta = t1 - t0;
        if (t2 - t1 < tb) tb = t2 - t1;
    }
    printf("diferencias con la versión ingenua: %ld\n8 dígitos: %.2f ns ingenuo, %.2f ns demostrado (%.1fx)\n",
           mal, ta * 1e9 / N, tb * 1e9 / N, ta / tb);
    return mal != 0;
}
