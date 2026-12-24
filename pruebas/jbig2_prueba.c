/* El jbig2dec de MuPDF con nuestro parche (terceros/jbig2.patch), compilado suelto con ASan y UBSan.
     ./jbig2_prueba dibujo.pbm N semilla flujo.jb2...
   Todos los flujos codifican el mismo dibujo, cada uno con otra parte de la norma (ITU-T T.88), y tiene que salir exacto. Con una cabecera de
   fichero delante, que ISO 32000-2 (7.4.7) no admite en un PDF, no tiene que salir nada. Después, N flujos estropeados: basta con que acaben sin
   error de memoria y sin fugas. Las reservas van limitadas: una mutación pide miles de millones de píxeles cada dos por tres. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <jbig2.h>

static uint64_t az;
static uint32_t azar(uint32_t n) { az ^= az << 13; az ^= az >> 7; az ^= az << 17; return (uint32_t)((az >> 20) % n); }

static size_t vivo;
static void *pide(Jbig2Allocator *a, size_t n) {
    (void)a;
    if (n > (size_t)2 << 20 || vivo + n > (size_t)32 << 20) return NULL;
    size_t *p = malloc(n + 16);
    if (!p) return NULL;
    *p = n; vivo += n;
    return p + 2;
}
static void suelta(Jbig2Allocator *a, void *v) {
    (void)a;
    if (!v) return;
    size_t *p = (size_t *)v - 2;
    vivo -= *p; free(p);
}
static void *cambia(Jbig2Allocator *a, void *v, size_t n) {
    void *q = pide(a, n);
    if (q && v) { size_t m = ((size_t *)v)[-2]; memcpy(q, v, m < n ? m : n); suelta(a, v); }
    return q;
}
static Jbig2Allocator reservas = { pide, suelta, cambia };
static void aviso(void *d, const char *m, Jbig2Severity s, uint32_t n) { (void)d; (void)m; (void)s; (void)n; }

static uint8_t *lee(const char *ruta, size_t *n) {
    FILE *f = fopen(ruta, "rb");
    if (!f) { perror(ruta); exit(2); }
    uint8_t *b = malloc(1 << 20);
    *n = fread(b, 1, 1 << 20, f);
    fclose(f);
    return b;
}

static int W, H;
static const uint8_t *dibujo;
/* píxeles distintos, o -1 si no sale una página de ese tamaño */
static long decodifica(const uint8_t *b, size_t n) {
    long mal = -1;
    Jbig2Ctx *x = jbig2_ctx_new(&reservas, JBIG2_OPTIONS_EMBEDDED, NULL, aviso, NULL);
    if (!x) return -1;
    jbig2_data_in(x, b, n);
    jbig2_complete_page(x);
    Jbig2Image *i = jbig2_page_out(x);
    if (i && i->width == (uint32_t)W && i->height == (uint32_t)H) {
        mal = 0;
        for (int y = 0; y < H; y++)
            for (int k = 0; k < W; k++) mal += ((i->data[y * i->stride + k / 8] ^ dibujo[y * ((W + 7) / 8) + k / 8]) >> (7 - k % 8)) & 1;
    }
    if (i) jbig2_release_page(x, i);
    jbig2_ctx_free(x);
    return mal;
}

static size_t estropea(uint8_t *b, size_t n) {
    static const uint32_t raros[] = { 0, 1, 2, 0x7fffffff, 0x80000000, 0xffffffff, 0xfffffffe, 0x10000, 0xffff, 255, 256, 1000000 };
    static const uint8_t tipos[] = { 0, 4, 6, 16, 20, 22, 36, 38, 40, 42, 48, 50, 53 };
    for (int k = 1 + (int)azar(4); k > 0 && n > 8; k--) {
        size_t i = azar((uint32_t)(azar(3) && n > 120 ? 120 : n) - 4);   /* más en las cabeceras */
        switch (azar(6)) {
        case 0: b[i] ^= (uint8_t)(1 << azar(8)); break;
        case 1: b[i] = (uint8_t)azar(256); break;
        case 2: { uint32_t v = raros[azar(12)]; for (int j = 0; j < 4; j++) b[i + j] = (uint8_t)(v >> (24 - 8 * j)); break; }
        case 3: b[i] = tipos[azar(13)]; break;
        case 4: n -= azar((uint32_t)n / 2); break;
        case 5: { size_t m = 1 + azar(40); if (i + m < n) { memmove(b + i, b + i + m, n - i - m); n -= m; } break; }
        }
    }
    return n;
}

int main(int c, char **v) {
    if (c < 5) { fprintf(stderr, "uso: jbig2_prueba dibujo.pbm N semilla flujo.jb2...\n"); return 2; }
    size_t n; int cab = 0, fallos = 0;
    uint8_t *pbm = lee(v[1], &n);
    if (sscanf((char *)pbm, "P4 %d %d%n", &W, &H, &cab) != 2 || n < (size_t)cab + 1 + (size_t)H * ((W + 7) / 8)) { fprintf(stderr, "dibujo ilegible\n"); return 2; }
    dibujo = pbm + cab + 1;
    static const uint8_t fichero[13] = { 0x97, 'J', 'B', '2', 0x0d, 0x0a, 0x1a, 0x0a, 1, 0, 0, 0, 1 };
    for (int k = 4; k < c; k++) {
        uint8_t *b = lee(v[k], &n);
        long mal = decodifica(b, n);
        if (mal) { printf("%s: %ld píxeles distintos (-1: sin página)\n", v[k], mal); fallos++; }
        memmove(b + 13, b, n); memcpy(b, fichero, 13);
        if (decodifica(b, n + 13) != -1) { printf("%s: con cabecera de fichero también se dibuja\n", v[k]); fallos++; }
        free(b);
    }
    long N = atol(v[2]);
    az = strtoull(v[3], NULL, 10) * 0x9E3779B97F4A7C15u | 1;
    for (long m = 0; m < N; m++) {
        const char *f = v[4 + azar((uint32_t)c - 4)];
        uint8_t *b = lee(f, &n);
        n = estropea(b, n);
        uint8_t *justo = malloc(n);   /* a medida, para que ASan vea leer de más */
        memcpy(justo, b, n); free(b);
        alarm(20);
        decodifica(justo, n);
        alarm(0);
        free(justo);
        if (vivo) { printf("%s: fuga de %zu bytes en la mutación %ld\n", f, vivo, m); fallos++; vivo = 0; }
    }
    printf("%d flujos y %ld mutaciones: %d fallos\n", c - 4, N, fallos);
    free(pbm);
    return fallos != 0;
}
