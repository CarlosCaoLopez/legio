/* El predictor deshecho por tramos (rutas/imagen/predictor.c) contra una cuenta en serie, escrita aparte y con la definición del PNG.
     ./predictor_prueba N semilla [hilos]     N imágenes al azar: tamaño, colores, mezcla de filtros, compresión y tamaño de trozo.
   Una de cada ocho lleva un filtro que no existe, y otra se queda corta o trae de más. A una de cada seis se le estropea el flujo comprimido: ahí
   basta con que acabe, porque un tramo que falla sin avisar dejaría a los demás esperando para siempre. */
#include "../rutas/imagen/predictor.h"
#include <stdio.h>
#include <zlib.h>

static uint64_t az;
static uint32_t azar(void) { az ^= az << 13; az ^= az >> 7; az ^= az << 17; return (uint32_t)(az >> 16); }
static void serie(uint8_t *s, const uint8_t *d, size_t w, size_t h, size_t nc, int png) {
    for (size_t y = 0; y < h; y++) {
        const int f = png ? *d++ : 1; uint8_t *o = s + y * w; const uint8_t *r = y ? o - w : NULL;
        for (size_t x = 0; x < w; x++) {
            const int a = x >= nc ? o[x - nc] : 0, b = r ? r[x] : 0, c = r && x >= nc ? r[x - nc] : 0, p = a + b - c;
            const int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
            o[x] = (uint8_t)(*d++ + (f == 0 ? 0 : f == 1 ? a : f == 2 ? b : f == 3 ? (a + b) / 2 : pa <= pb && pa <= pc ? a : pb <= pc ? b : c));
        }
    }
}
typedef struct { const uint8_t *bien; uint8_t *vez; size_t n; atomic_int mal; _Atomic uint64_t suma; } Comp;
static void compara(void *v, uint64_t pos, const uint8_t *b, size_t n, int h) {   // cada byte, una vez y el que toca
    Comp *k = v; (void)h; atomic_fetch_add(&k->suma, n);
    if (pos > k->n || n > k->n - pos || memcmp(k->bien + pos, b, n)) { atomic_store(&k->mal, 1); return; }
    for (size_t i = 0; i < n; i++) if (k->vez[pos + i]++) atomic_store(&k->mal, 1);
}
int main(int argc, char **argv) {
    const long N = argc > 1 ? atol(argv[1]) : 1000; az = (argc > 2 ? strtoull(argv[2], NULL, 10) : 1) * 2654435761u + 1; hilos_empieza(argc > 3 ? atoi(argv[3]) : 0);
    long mal = 0, raras = 0, tramos = 0, rotas = 0;
    for (long i = 0; i < N; i++) {
        const size_t nc = 1 + azar() % 3, w = nc * (1 + (azar() % 4 ? azar() % 2000 : azar() % 60000)), png = azar() % 6 != 0; size_t h = 1 + azar() % 90;
        if (w > 100000) h = 1 + h / 3;
        const size_t fila = w + png, n = fila * h, extra = azar() % 5000; uint8_t *d = malloc(n + extra), *s = malloc(w * h);
        // 0: todos; 1: solo los que miran arriba; 2: solo uno; 3: casi todos miran arriba; 4: por rachas. Los datos, de azar puro a muy repetidos
        const int mez = azar() % 5, uno = azar() % 5, ruido = azar() % 4; int f = 2;
        for (size_t y = 0; y < h; y++) {
            uint8_t *r = d + y * fila; const int q = azar() % 5;
            f = mez == 0 ? q : mez == 1 ? 2 + (int)(azar() % 3) : mez == 2 ? uno : mez == 3 ? (azar() % 16 ? 2 + (int)(azar() % 3) : (int)(azar() % 2)) : azar() % 8 ? f : q;
            if (png) *r++ = (uint8_t)f;
            for (size_t x = 0; x < w; x++) r[x] = (uint8_t)(ruido == 0 ? azar() : ruido == 1 ? azar() % 4 : ruido == 2 ? 255 * (azar() % 9 == 0) : 3 * (x % 7 == 0));
        }
        for (size_t x = 0; x < extra; x++) d[n + x] = (uint8_t)azar();
        serie(s, d, w, h, nc, (int)png);
        const int rara = png && azar() % 8 == 0, largo = azar() % 8; size_t da = n;
        if (rara) d[fila * (azar() % h)] = (uint8_t)(5 + azar() % 251); else if (largo == 0) da = azar() % n; else if (largo == 1) da = n + extra;
        z_stream e = {0}; deflateInit2(&e, (int)(azar() % 10), Z_DEFLATED, 15, 1 + (int)(azar() % 9), (int)(azar() % 5)); const size_t cap = deflateBound(&e, da) + 64; uint8_t *z = malloc(cap);
        e.next_in = d; e.avail_in = (uInt)da; e.next_out = z; e.avail_out = (uInt)cap; deflate(&e, Z_FINISH); const size_t nz = e.total_out; deflateEnd(&e);
        const int rota = azar() % 6 == 0 && nz; rotas += rota; for (int j = 0; rota && j < 3; j++) z[azar() % (j ? nz : nz < 300 ? nz : 300)] ^= (uint8_t)(1u << azar() % 8);   // una, cerca del principio
        Comp k = {.bien = s, .n = w * h, .vez = calloc(1, w * h)}; const size_t trozo = 512u << (azar() % 9); tramos += (long)(nz / trozo) + 1;
        Filas *F = filas_crea(hilos_cuantos(), (int)nc, w, h, (int)png, compara, &k); if (!F) return 1;
        const int64_t r = inflar_a_tramos(z, nz, filas_llega, filas_acaba, F, n + 8192, trozo); const int bien = filas_suelta(F);
        const size_t espero = da >= n ? w * h : da / fila * w + (da % fila > png ? da % fila - png : 0);
        const int va = rota ? 1 : rara ? !bien : bien && r == (int64_t)da && !k.mal && k.suma == espero; raras += rara;
        if (!va) { mal++; printf("MAL %ld: w %zu h %zu nc %zu png %zu trozo %zu rara %d bien %d r %lld de %zu suma %llu de %zu distinto %d\n", i, w, h, nc, png, trozo, rara, bien, (long long)r, da, (unsigned long long)k.suma, espero, (int)k.mal); }
        free(k.vez); free(z); free(d); free(s);
    }
    printf("%ld imágenes, %ld con un filtro que no existe, %ld con el flujo estropeado, %ld trozos, %d hilos: %ld mal\n", N, raras, rotas, tramos, hilos_cuantos(), mal);
    return mal != 0;
}
