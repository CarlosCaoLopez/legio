// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// El lector de contenidos compilado de tres formas: con el índice de palabras, con el índice sin SSE (lo que corre en ARM) y byte a byte. Contenidos
// al azar, bien y mal escritos, con el búfer justo: las mismas órdenes, los mismos números bit a bit y el mismo motivo si no vale.
//   lectura CUANTOS SEMILLA       (lo compila prueba.sh)
#include <stdio.h>
#include "../motor/orden.h"
int lee_contenido_indice(const uint8_t *, size_t, Lexico *); int lee_contenido_portable(const uint8_t *, size_t, Lexico *); int lee_contenido_llano(const uint8_t *, size_t, Lexico *);
void suelta_lexico_llano(Lexico *);
static uint64_t s;
static uint64_t azar(void) { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s * UINT64_C(0x2545F4914F6CDD1D) >> 11; }
static int uno_de(int n) { return (int)(azar() % (uint64_t)n); }
static uint8_t b[1 << 17]; static size_t n;
static void pon(const char *t) { while (*t) b[n++] = (uint8_t)*t++; }
static void blanco(void) { static const char B[] = {' ', ' ', ' ', ' ', '\n', '\r', '\t', '\f', 0, ' '}; int k = uno_de(9) ? 1 : uno_de(uno_de(30) ? 5 : 150); while (k--) b[n++] = (uint8_t)B[uno_de(10)]; }
static void cifras(int k) { while (k--) b[n++] = (uint8_t)('0' + (uno_de(4) ? uno_de(10) : 0)); }
static void numero_al_azar(int raro) {
    const size_t n0 = n; if (!uno_de(4)) b[n++] = uno_de(5) ? '-' : '+';
    const int tope = raro || !uno_de(40) ? 25 : 8; cifras(uno_de(tope)); if (uno_de(3)) { b[n++] = '.'; cifras(uno_de(tope)); }
    if (!memchr(b + n0, '5', n - n0) && uno_de(5000)) cifras(1);   // que casi nunca sea un punto solo
    if (raro && !uno_de(30)) b[n++] = "-+.eE5x/"[uno_de(8)];
}
static void contenido(void) {
    static const char *const OP[] = {"m", "l", "c", "v", "y", "h", "re", "W", "W*", "n", "f", "F", "f*", "S", "s", "B", "B*", "b", "b*", "q", "Q", "cm", "w", "J", "j", "M", "d", "i", "ri", "gs", "g", "G", "rg", "RG", "k", "K",
        "cs", "CS", "sc", "SC", "scn", "SCN", "sh", "Do", "BT", "ET", "Td", "TD", "Tm", "T*", "Tj", "TJ", "'", "\"", "Tf", "Tc", "Tw", "Tz", "TL", "Tr", "Ts", "BMC", "BDC", "EMC", "MP", "DP"};
    static const char *const OTRO[] = {"/F1 9 Tf", "/DeviceRGB cs", "(a (b) \\) 1 2 l) Tj", "<41 42> Tj", "[(a) -3.5 (b)] TJ", "/P <</A [1 (f) true /x]>> BDC", "% 1 2 m\n", "[3 4] 0 d", "/a/b 1 2/c gs", "5 5 m 5 5 l S", "1.50 2 m 1.5 2.0 l S", "3 4m 3 4l S", "0 0 1 1re f"};
    static const char *const MAL[] = {"nada", "xx", "ff", "m*", ")", "]", ">", "{", "(abierta", "<41", "BI", "<<", "1 2 3", "l\x01", "\xff", "1\x01 2", ".", "-", "--1", "1-1", "1.2.3", "mm", "remm"};
    const int k = uno_de(uno_de(20) ? 60 : 4000), mal = uno_de(3) ? 0 : 1 + uno_de(200), raro = mal && !uno_de(3), puntos = !uno_de(5); n = 0;
    for (int i = 0; i < k && n < sizeof b - 4096; i++) {
        blanco(); if (n && !es_blanco(b[n - 1]) && (!mal || uno_de(50))) b[n++] = ' ';
        if (puntos && uno_de(3)) { char t[99]; const int x = uno_de(9000), y = uno_de(9000); snprintf(t, sizeof t, uno_de(2) ? "%d.%d %d m %d.%d %d l S" : "%d.%d0 %d m %d.%d %d.0 l S", x, 5, y, x, 5, y); pon(t); continue; }
        if (mal && !uno_de(mal * 9)) { pon(MAL[uno_de(sizeof MAL / sizeof *MAL)]); continue; }
        if (!uno_de(12)) { pon(OTRO[uno_de(sizeof OTRO / sizeof *OTRO)]); continue; }
        for (int q = uno_de(7); q > 0; q--) { numero_al_azar(raro); blanco(); if ((!mal || uno_de(40)) && !es_blanco(b[n - 1])) b[n++] = ' '; }
        pon(OP[uno_de(sizeof OP / sizeof *OP)]);
    }
}
static int iguales(const Lexico *a, const Lexico *c, int ra, int rc) {
    if (ra != rc || a->ntr != c->ntr) return 0;
    for (int i = 0; i < a->ntr; i++) {
        const Tramo *x = &a->tr[i], *y = &c->tr[i];
        if (x->mal != y->mal || x->fin != y->fin || (x->porque != y->porque && (!x->porque || !y->porque || strcmp(x->porque, y->porque)))) return 0;
        if (x->mal) continue;
        if (x->no != y->no || x->nn != y->nn || x->np != y->np || x->coment != y->coment) return 0;
        if ((x->no && memcmp(x->o, y->o, x->no * sizeof *x->o)) || (x->nn && memcmp(x->num, y->num, x->nn * sizeof *x->num)) || (x->np && memcmp(x->pt, y->pt, x->np * sizeof *x->pt))) return 0;
    }
    return 1;
}
int main(int c, char **v) {
    const int N = c > 1 ? atoi(v[1]) : 1000; s = 0x9E3779B97F4A7C15u ^ (uint64_t)(c > 2 ? atoi(v[2]) : 1); int mal = 0, valen = 0; size_t ops = 0;
    for (int i = 0; i < N && mal < 5; i++) {
        contenido(); uint8_t *t = malloc(n + 1); memcpy(t, b, n); t[n] = 0; Lexico l[3];
        const int r[3] = {lee_contenido_llano(t, n, &l[0]), lee_contenido_indice(t, n, &l[1]), lee_contenido_portable(t, n, &l[2])};
        for (int k = 1; k < 3; k++) if (!iguales(&l[0], &l[k], r[0], r[k])) { char f[64]; snprintf(f, sizeof f, "lectura-mal-%d.txt", mal++); FILE *g = fopen(f, "wb"); if (g) { fwrite(b, 1, n, g); fclose(g); } printf("distinto (%s): contenido %d, en %s: %s en %zu / %s en %zu\n", k == 1 ? "índice" : "portable", i, f, l[0].tr->porque, l[0].tr->fin, l[k].tr->porque, l[k].tr->fin); break; }
        valen += r[0]; ops += l[0].ops; for (int k = 0; k < 3; k++) suelta_lexico_llano(&l[k]);
        free(t);
    }
    printf("%d contenidos, %d valen, %zu órdenes; distintos: %d\n", N, valen, ops, mal); return mal > 0;
}
