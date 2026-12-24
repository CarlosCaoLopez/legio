/* inflar por trozos contra zlib: flujos de verdad, trozos de varios tamaños y entradas estropeadas.
     ./inflar_prueba flujo.z...            cada flujo, byte a byte
     ./inflar_prueba -m N semilla          N mutaciones de flujos hechos aquí: no se sale y, si los dos aceptan, dan lo mismo */
#include "../motor/inflar.h"
#include <stdio.h>
#include <zlib.h>

static uint64_t az;
static uint32_t azar(void) { az ^= az << 13; az ^= az >> 7; az ^= az << 17; return (uint32_t)(az >> 16); }
static int64_t con_zlib(const uint8_t *z, size_t n, uint8_t *s, size_t cap, int bits) {
    z_stream e = {0}; if (inflateInit2(&e, bits)) return -1;
    size_t i = 0, o = 0; int r = Z_OK;
    while (r == Z_OK) {
        e.next_in = (Bytef *)(uintptr_t)(z + i); e.avail_in = n - i > 1u << 30 ? 1u << 30 : (uInt)(n - i);
        e.next_out = s + o; e.avail_out = cap - o > 1u << 30 ? 1u << 30 : (uInt)(cap - o);
        const uInt a = e.avail_in, b = e.avail_out;
        r = inflate(&e, Z_NO_FLUSH); i += a - e.avail_in; o += b - e.avail_out;
        if (a == e.avail_in && b == e.avail_out) break;
    }
    inflateEnd(&e);
    return r == Z_STREAM_END ? (int64_t)o : -1;
}
typedef struct { const uint8_t *bien; uint64_t n; atomic_int mal; _Atomic uint64_t suma; } Comp;
static void compara(void *c, uint64_t pos, const uint8_t *b, size_t n, int h) {
    Comp *k = c; (void)h; atomic_fetch_add(&k->suma, n);
    if (pos + n > k->n || memcmp(k->bien + pos, b, n)) atomic_store(&k->mal, 1);
}
// 200 MB en bloques sin comprimir y, sin ningún bloque dinámico por medio, uno final con copias: los literales pendientes se apuntan todos a la vez.
static int sin_comprimir(void) {
    enum { K = 3052, L = 65535 }; const size_t n = (size_t)K * L + 600; uint8_t *z = malloc((size_t)K * (L + 5) + 4096), *b = malloc(n), *q = z; if (!z || !b) return 0;
    *q++ = 0x78; *q++ = 1;
    for (size_t i = 0; i < K; i++) { const uint8_t c[5] = {0, 255, 255, 0, 0}; memcpy(q, c, 5); memset(q + 5, (int)(i % 251), L); memcpy(b + i * L, q + 5, L); q += 5 + L; }
    memset(b + n - 600, 'x', 600); z_stream e = {0}; deflateInit2(&e, 9, Z_DEFLATED, -15, 8, Z_FIXED); e.next_in = b + n - 600; e.avail_in = 600; e.next_out = q; e.avail_out = 4096; deflate(&e, Z_FINISH); q += e.total_out; deflateEnd(&e);
    const size_t nz = (size_t)(q - z); uint8_t *j = malloc(nz); if (!j) return 0;
    memcpy(j, z, nz); free(z);
    Comp c = {.bien = b, .n = n}; const int64_t r = inflar_a(j, nz, compara, &c, UINT64_C(1) << 30, 1 << 20); free(j); free(b);
    return r == (int64_t)n && !c.mal && c.suma == n;
}
int main(int argc, char **argv) {
    hilos_empieza(0);
    if (argc > 2 && !strcmp(argv[1], "-m")) {
        const long N = atol(argv[2]); az = argc > 3 ? strtoull(argv[3], NULL, 10) * 2654435761u + 1 : 88172645463325252u;
        if (!sin_comprimir()) { printf("200 MB SIN COMPRIMIR, MAL\n"); return 1; }
        enum { T = 300000 }; uint8_t *t = malloc(T), *z = malloc(2 * T), *a = malloc(8 * T), *q = malloc(2 * T);
        long acepta = 0, distintos = 0, sin = 0;
        for (long i = 0; i < N; i++) {
            static uLongf nz; static size_t n;
            if (i % 50 == 0) {
                n = azar() % T; const int m = azar() % 4;
                for (size_t k = 0; k < n; k++) t[k] = (uint8_t)(m == 0 ? azar() : m == 1 ? (uint32_t)"0123456789 .lmS\n"[azar() % 16] : m == 2 ? (k > 99 && azar() % 8 ? t[k - 1 - azar() % 99] : azar()) : 7);
                nz = 2 * T; z_stream e = {0}; deflateInit2(&e, 1 + azar() % 9, Z_DEFLATED, 15, 1 + azar() % 9, azar() % 5);
                e.next_in = t; e.avail_in = (uInt)n; e.next_out = z; e.avail_out = 2 * T; deflate(&e, Z_FINISH); nz = e.total_out; deflateEnd(&e);
            }
            memcpy(q, z, nz); size_t l = nz;
            const int k = i % 50 ? 1 + azar() % 4 : 0;
            for (int j = 0; j < k && l; j++) { const uint32_t w = azar() % l; if (azar() % 8 == 0) l = w; else q[w] ^= (uint8_t)(1u << (azar() % 8)); }
            // el búfer justo, para que ASan vea cualquier lectura de más
            uint8_t *j = malloc(l ? l : 1); memcpy(j, q, l);
            INFLAR_TROZO = 512u << (azar() % 7);
            uint8_t *s = NULL; const int64_t r = inflar_todo(j, l, &s, 8 * T);
            // zlib mira además la suma de comprobación; aquí se compara el Deflate de dentro
            const int cab = l >= 2 && (j[0] & 15) == 8 && (j[0] >> 4) <= 7 && ((j[0] << 8 | j[1]) % 31) == 0 && !(j[1] & 32) ? 2 : 0;
            const int64_t rz = con_zlib(j + cab, l - (size_t)cab, a, 8 * T, -15);
            acepta += r >= 0; distintos += r >= 0 && rz >= 0 && (r != rz || memcmp(s, a, (size_t)r)); sin += (r >= 0) != (rz >= 0);
            if (!k && (r != (int64_t)n || memcmp(s, t, n))) { printf("ENTERO MAL en %ld\n", i); return 1; }
            if (r >= 0) inflar_suelta(s, r);
            free(j);
        }
        printf("%ld entradas: aceptadas %ld, distintas de zlib %ld, una acepta y la otra no %ld\n", N, acepta, distintos, sin);
        free(q); free(a); free(z); free(t);
        return distintos != 0 || sin != 0;
    }
    int mal = 0;
    for (int i = 1; i < argc; i++) {
        FILE *f = fopen(argv[i], "rb"); if (!f) return 1;
        fseek(f, 0, SEEK_END); const size_t n = (size_t)ftell(f); rewind(f);
        uint8_t *z = malloc(n); if (fread(z, 1, n, f) != n) return 1;
        fclose(f);
        double t0 = ahora_s(); uint8_t *s = NULL; const int64_t r = inflar_todo(z, n, &s, UINT64_C(12) << 30); double t1 = ahora_s();
        if (r < 0) { printf("%s: MAL\n", argv[i]); mal = 1; continue; }
        uint8_t *b = malloc((size_t)r + 1); double t2 = ahora_s(); const int64_t rz = con_zlib(z, n, b, (size_t)r + 1, 15); double t3 = ahora_s();
        Comp c = {.bien = b, .n = (uint64_t)r}; double t4 = ahora_s(); const int64_t ra = inflar_a(z, n, compara, &c, UINT64_C(12) << 30, INFLAR_TROZO); double t5 = ahora_s();
        const int bien = r == rz && !memcmp(s, b, (size_t)r) && ra == r && !c.mal && c.suma == (uint64_t)r;
        printf("%-40s %8.1f MB  propio %7.1f ms  a trozos %7.1f ms  zlib %8.1f ms  %s\n", argv[i], (double)r / 1e6, (t1 - t0) * 1e3, (t5 - t4) * 1e3, (t3 - t2) * 1e3, bien ? "mismos bytes" : "DISTINTO");
        mal |= !bien; inflar_suelta(s, r); free(b); free(z);
    }
    return mal;
}
