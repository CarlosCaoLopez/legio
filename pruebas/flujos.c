/* ¿Cuántos flujos Deflate conviene descifrar a la vez en cada hilo?

   Con uno, el núcleo espera: dónde empieza cada símbolo depende de cuántos bits gastó el anterior. Con dos
   entrelazados, trabaja en uno mientras espera al otro.

     python3 flujo.py [fichero.pdf]
     cc -O3 -mcpu=native flujos.c -o flujos && ./flujos flujo.z          (en x86, -march=native)

   Los bloques se localizan antes de medir y cada uno se descifra con la ventana a cero: esto mide SOLO el bucle de
   descifrar. No es un descompresor para usar: no comprueba entradas malas. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define DENTRO static inline __attribute__((always_inline))
#define FUERA static __attribute__((noinline))
#define RARA_VEZ(c) __builtin_expect(!!(c), 0)

enum { LB = 12, DB = 10, MAXB = 300 };          /* bits de las tablas; bloques que se miden */
enum { COPIA = 1 << 9, ESPECIAL = 1 << 10 };    /* entrada: bits 0-4 largo, 5-8 extra, 9-10 avisos, 16-31 base */
typedef struct { uint32_t L[1 << LB], D[1 << DB]; uint16_t L15[1 << 15], D15[1 << 15]; } Tablas;
typedef struct { uint64_t pos; size_t sal, donde; Tablas *t; } Bloque;

static const uint16_t LBASE[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const uint8_t LEXTRA[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const uint16_t DBASE[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const uint8_t DEXTRA[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static uint8_t *ent, *sal;
static Bloque B[MAXB];
static int nb;

static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
static uint64_t bits(uint64_t p) { uint64_t v; memcpy(&v, ent + (p >> 3), 8); return v >> (p & 7); }

/* Tabla directa de 2^b entradas: largo | símbolo << 4. */
static void directa(uint16_t *t, int b, const uint8_t *largo, int m) {
    int cuantos[16] = {0}, sig[16] = {0}, c = 0;
    for (int i = 0; i < m; i++) cuantos[largo[i]]++;
    cuantos[0] = 0;
    for (int i = 1; i < 16; i++) { c = (c + cuantos[i - 1]) << 1; sig[i] = c; }
    memset(t, 0, sizeof(uint16_t) << b);
    for (int i = 0; i < m; i++) if (largo[i]) {
        uint32_t v = (uint32_t)sig[largo[i]]++, r = 0;
        for (int k = 0; k < largo[i]; k++) r |= ((v >> k) & 1) << (largo[i] - 1 - k);
        for (uint32_t j = r; j < 1u << b; j += 1u << largo[i]) t[j] = (uint16_t)(largo[i] | i << 4);
    }
}
static uint32_t entrada_l(uint16_t w) {
    uint32_t n = w & 15, s = w >> 4;
    if (!n || s == 256 || s > 285) return ESPECIAL;
    return s < 256 ? n | s << 16 : n | (uint32_t)LEXTRA[s - 257] << 5 | COPIA | (uint32_t)LBASE[s - 257] << 16;
}
static uint32_t entrada_d(uint16_t w) {
    uint32_t n = w & 15, s = w >> 4;
    return !n || s > 29 ? ESPECIAL : n | (uint32_t)DEXTRA[s] << 5 | (uint32_t)DBASE[s] << 16;
}

/* Recorre el flujo en serie y apunta dónde empiezan los datos de cada bloque y cuánto sale. */
static void localiza(void) {
    uint64_t p = 16;
    size_t donde = 32768;
    for (int fin = 0; !fin && nb < MAXB; nb++) {
        uint64_t v = bits(p);
        fin = v & 1;
        if (((v >> 1) & 3) != 2) break;                     /* solo bloques dinámicos */
        p += 3; v = bits(p); p += 14;
        int hl = (int)(v & 31) + 257, hd = (int)((v >> 5) & 31) + 1, hc = (int)((v >> 10) & 15) + 4;
        static const uint8_t O[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        uint8_t c[19] = {0}, l[320] = {0};
        for (int i = 0; i < hc; i++, p += 3) c[O[i]] = bits(p) & 7;
        uint16_t tc[128]; directa(tc, 7, c, 19);
        for (int i = 0; i < hl + hd;) {
            v = bits(p);
            int n = tc[v & 127] & 15, s = tc[v & 127] >> 4, r = 1, x = s;
            v >>= n; p += (uint64_t)n;
            if (s == 16) { x = l[i - 1]; r = 3 + (int)(v & 3); p += 2; }
            else if (s == 17) { x = 0; r = 3 + (int)(v & 7); p += 3; }
            else if (s == 18) { x = 0; r = 11 + (int)(v & 127); p += 7; }
            while (r--) l[i++] = (uint8_t)x;
        }
        Tablas *t = aligned_alloc(128, sizeof(Tablas));
        if (!t) exit(1);
        directa(t->L15, 15, l, hl); directa(t->D15, 15, l + hl, hd > 30 ? 30 : hd);
        for (int i = 0; i < 1 << LB; i++) t->L[i] = (t->L15[i] & 15) <= LB ? entrada_l(t->L15[i]) : ESPECIAL;
        for (int i = 0; i < 1 << DB; i++) t->D[i] = (t->D15[i] & 15) <= DB ? entrada_d(t->D15[i]) : ESPECIAL;
        B[nb] = (Bloque){p, 0, donde, t};
        for (;;) {
            v = bits(p);
            uint32_t w = t->L15[v & 32767], s = w >> 4;
            p += w & 15;
            if (s == 256) break;
            if (s < 256) { B[nb].sal++; continue; }
            uint32_t e = entrada_l((uint16_t)w), x = (e >> 5) & 15;
            B[nb].sal += (e >> 16) + (bits(p) & ((1u << x) - 1)); p += x;
            w = t->D15[bits(p) & 32767]; p += (w & 15) + DEXTRA[w >> 4];
        }
        donde += B[nb].sal + 32768 + 512;
    }
    sal = calloc(donde + 65536, 1);
}

typedef struct { uint64_t bb; const uint8_t *ip; uint32_t bc; uint8_t *op; const Tablas *t; } Flujo;

static void abre(Flujo *f, int i) {
    uint64_t v; memcpy(&v, ent + (B[i].pos >> 3), 8);
    uint32_t q = B[i].pos & 7;
    f->ip = ent + (B[i].pos >> 3) + 1; f->bc = 8 - q; f->bb = (v & 255) >> q;
    f->op = sal + B[i].donde; f->t = B[i].t;
}
DENTRO void rellena(Flujo *f) { uint64_t v; memcpy(&v, f->ip, 8); f->bb |= v << f->bc; f->ip += (63 - f->bc) >> 3; f->bc |= 56; }
DENTRO void gasta(Flujo *f, uint32_t n) { f->bb >>= n; f->bc -= n; }
DENTRO uint32_t toma(Flujo *f, uint32_t n) { uint32_t v = (uint32_t)f->bb & ((1u << n) - 1); gasta(f, n); return v; }

/* Copias largas o que se solapan. */
FUERA void copia(uint8_t *op, uint32_t n, uint32_t d) {
    if (d >= 16) for (uint32_t i = 0; i < n; i += 16) memcpy(op + i, op + i - d, 16);
    else for (uint32_t i = 0; i < n; i++) op[i] = op[(ptrdiff_t)i - (ptrdiff_t)d];
}
/* Código de más de LB bits o fin de bloque (1). */
FUERA int raro(Flujo *f) {
    uint32_t w = f->t->L15[f->bb & 32767], s = w >> 4;
    gasta(f, w & 15);
    if (s == 256) return 1;
    if (s < 256) { *f->op++ = (uint8_t)s; return 0; }
    uint32_t e = entrada_l((uint16_t)w), n = (e >> 16) + toma(f, (e >> 5) & 15);
    rellena(f);
    w = f->t->D15[f->bb & 32767]; gasta(f, w & 15); e = entrada_d((uint16_t)w);
    copia(f->op, n, (e >> 16) + toma(f, (e >> 5) & 15)); f->op += n;
    return 0;
}
/* Hasta tres literales, o una copia. Todo el estado va en registros: `f` es una variable local de quien llama. */
DENTRO int paso(Flujo *f) {
    rellena(f);
    uint32_t e = f->t->L[f->bb & ((1 << LB) - 1)];
    if (!(e & (COPIA | ESPECIAL))) {
        gasta(f, e & 31); *f->op++ = (uint8_t)(e >> 16); e = f->t->L[f->bb & ((1 << LB) - 1)];
        if (!(e & (COPIA | ESPECIAL))) {
            gasta(f, e & 31); *f->op++ = (uint8_t)(e >> 16); e = f->t->L[f->bb & ((1 << LB) - 1)];
            if (!(e & (COPIA | ESPECIAL))) { gasta(f, e & 31); *f->op++ = (uint8_t)(e >> 16); return 0; }
        }
        rellena(f);
    }
    if (RARA_VEZ(e & ESPECIAL)) { Flujo g = *f; int r = raro(&g); *f = g; return r; }
    gasta(f, e & 31);
    uint32_t n = (e >> 16) + toma(f, (e >> 5) & 15), d = f->t->D[f->bb & ((1 << DB) - 1)];
    if (RARA_VEZ(d & ESPECIAL)) { rellena(f); d = entrada_d(f->t->D15[f->bb & 32767]); }
    gasta(f, d & 31);
    d = (d >> 16) + toma(f, (d >> 5) & 15);
    if (RARA_VEZ(n > 16 || d < 16)) copia(f->op, n, d); else memcpy(f->op, f->op - d, 16);
    f->op += n;
    return 0;
}

#define AVANZA(f) if (RARA_VEZ(paso(&f))) { if (sig == nb) { f.op = NULL; break; } abre(&f, sig++); }
#define ACABA(f) if (f.op) while (!paso(&f)) {}
FUERA void uno(void) { int sig = 0; Flujo a; abre(&a, sig++); for (;;) { AVANZA(a) } }
FUERA void dos(void) { int sig = 0; Flujo a, b; abre(&a, sig++); abre(&b, sig++); for (;;) { AVANZA(a) AVANZA(b) } ACABA(a) ACABA(b) }
FUERA void tres(void) {
    int sig = 0; Flujo a, b, c; abre(&a, sig++); abre(&b, sig++); abre(&c, sig++);
    for (;;) { AVANZA(a) AVANZA(b) AVANZA(c) }
    ACABA(a) ACABA(b) ACABA(c)
}

int main(int argc, char **argv) {
    FILE *f = fopen(argc > 1 ? argv[1] : "flujo.z", "rb");
    if (!f) { fputs("falta flujo.z: python3 flujo.py\n", stderr); return 1; }
    fseek(f, 0, SEEK_END); size_t n = (size_t)ftell(f); rewind(f);
    ent = calloc(n + 64, 1);
    if (!ent || fread(ent, 1, n, f) != n) return 1;
    localiza();
    if (nb < 4) { fputs("hacen falta al menos 4 bloques dinámicos\n", stderr); return 1; }
    size_t tot = 0; for (int i = 0; i < nb; i++) tot += B[i].sal;
    printf("%d bloques, %.1f MB descomprimidos\n", nb, tot / 1e6);
    void (*prueba[])(void) = {uno, dos, tres};
    uint64_t h0 = 0; double t1 = 0; int mal = 0;
    for (int q = 0; q < 3; q++) {
        double m = 1e9;
        for (int r = 0; r < 9; r++) { double t = ahora(); prueba[q](); t = ahora() - t; if (t < m) m = t; }
        uint64_t h = 0;
        for (int i = 0; i < nb; i++) for (size_t j = 0; j < B[i].sal; j++) h = h * 31 + sal[B[i].donde + j];
        if (!q) { h0 = h; t1 = m; }
        mal |= h != h0;
        printf("%d a la vez: %7.1f ms  %5.2f GB/s  %.2fx  %s\n", q + 1, m * 1e3, tot / m / 1e9, t1 / m, h == h0 ? "mismos bytes" : "DISTINTO");
    }
    return mal;
}
