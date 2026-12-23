// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Con predictor, una fila puede necesitar la de arriba. Las de filtro 0 (ninguno) y 1 (izquierda) no: cada tramo empieza en la
// primera que encuentra (Predictor.arranque_ok), guarda lo que trae antes (la cabeza) y, al acabar, deja su estado al tramo
// siguiente y hace la cabeza con el que dejó el anterior (Predictor.costura_ok). Si no hay ninguna o la cabeza se alarga, espera
// al anterior y sigue desde él: en serie, pero sin guardar la imagen.
#include "predictor.h"
#include <pthread.h>

enum { BORDE = 16 };                                      // ceros a la izquierda de cada fila, y sitio de sobra a la derecha
typedef struct Estado { struct Estado *sig; uint64_t pos; uint8_t *ant, *act; int f; } Estado;   // pos: el siguiente byte de los datos
typedef struct { _Alignas(LINEA_CACHE) int abierto, cosido; uint64_t ini, pos; Estado *e; uint8_t *cab; size_t ncab, cap; } Tramo;   // e: NULL mientras no se sabe la fila de arriba
struct Filas { int nh, nc, png; uint64_t ancho, fila, total; Destino d; void *ctx; Tramo *t; atomic_int mal; pthread_mutex_t ce; pthread_cond_t aviso; Estado *dejados, *libres; };

static void mal(Filas *F) { pthread_mutex_lock(&F->ce); atomic_store(&F->mal, 1); pthread_cond_broadcast(&F->aviso); pthread_mutex_unlock(&F->ce); }
static Estado *nuevo(Filas *F, uint64_t pos) {
    pthread_mutex_lock(&F->ce); Estado *e = F->libres; if (e) F->libres = e->sig; pthread_mutex_unlock(&F->ce);
    if (!e) {
        const size_t una = (size_t)F->ancho + 2 * BORDE; e = calloc(1, sizeof *e + 2 * una); if (!e) { mal(F); return NULL; }
        e->ant = (uint8_t *)(e + 1) + BORDE; e->act = e->ant + una;
    }
    e->sig = NULL; e->pos = pos; e->f = 1; return e;
}
static void sobra(Filas *F, Estado *e) { pthread_mutex_lock(&F->ce); e->sig = F->libres; F->libres = e; pthread_mutex_unlock(&F->ce); }
static void deja(Filas *F, Estado *e) { pthread_mutex_lock(&F->ce); e->sig = F->dejados; F->dejados = e; pthread_cond_broadcast(&F->aviso); pthread_mutex_unlock(&F->ce); }
// El estado con el que acabó el tramo de antes. Ya está en marcha (inflar.h), y solo espera a los suyos de antes: siempre llega.
static Estado *recoge(Filas *F, uint64_t pos) {
    Estado *e = NULL; pthread_mutex_lock(&F->ce);
    while (!atomic_load(&F->mal)) {
        Estado **q = &F->dejados; while (*q && (*q)->pos != pos) q = &(*q)->sig;
        if (*q) { e = *q; *q = e->sig; break; }
        pthread_cond_wait(&F->aviso, &F->ce);
    }
    pthread_mutex_unlock(&F->ce); return e;
}

// Media y Paeth de tres en tres bytes. Cada píxel espera al de su izquierda, que va en un registro y no en memoria. Lee y escribe un byte de más,
// que luego se pisa o cae en el borde. Devuelve los bytes hechos; el resto, uno a uno.
typedef int16_t Ancho __attribute__((vector_size(16))); typedef uint8_t Corto __attribute__((vector_size(8)));
EN_LINEA Ancho abre(const uint8_t *p) { Corto t = {0}; memcpy(&t, p, 4); return __builtin_convertvector(t, Ancho); }
EN_LINEA void cierra(uint8_t *p, Ancho v) { const Corto t = __builtin_convertvector(v, Corto); memcpy(p, &t, 4); }
EN_LINEA Ancho positivo(Ancho v) { const Ancho m = v >> 15; return (v ^ m) - m; }
static size_t de_tres(int f, const uint8_t *x, const uint8_t *b, uint8_t *o, size_t n) {
    if (n < 4) return 0;
    size_t i = 0; Ancho a = abre(o - 3), c = abre(b - 3);
    if (f == 3) for (; i + 4 <= n; i += 3) { a = (abre(x + i) + ((a + abre(b + i)) >> 1)) & 255; cierra(o + i, a); }
    else for (; i + 4 <= n; i += 3) {                     // Predictor.paeth_ok; las diferencias caben (paeth_cabe)
        const Ancho d = abre(b + i), u = d - c, v = a - c, pa = positivo(u), pb = positivo(v), pc = positivo(u + v);
        const Ancho no = (pa > pb) | (pa > pc), es_c = pb > pc;
        a = (abre(x + i) + ((a & ~no) | (no & ((d & ~es_c) | (c & es_c))))) & 255; cierra(o + i, a); c = d;
    }
    return i;
}
// n bytes de una fila desde una columna: x, las diferencias; b, lo de arriba; o, lo que sale. A la izquierda de las tres hay nc bytes que se pueden leer.
static void deshace(int f, int nc, const uint8_t *x, const uint8_t *b, uint8_t *o, size_t n) {
    if (nc == 3 && f > 2) { const size_t k = de_tres(f, x, b, o, n); x += k; b += k; o += k; n -= k; }
    const uint8_t *a = o - nc, *c = b - nc;
    if (f == 0) memcpy(o, x, n);
    else if (f == 1) for (size_t i = 0; i < n; i++) o[i] = (uint8_t)(x[i] + a[i]);
    else if (f == 2) for (size_t i = 0; i < n; i++) o[i] = (uint8_t)(x[i] + b[i]);
    else if (f == 3) for (size_t i = 0; i < n; i++) o[i] = (uint8_t)(x[i] + ((a[i] + b[i]) >> 1));
    else for (size_t i = 0; i < n; i++) {                 // Predictor.paeth_ok
        const int u = b[i] - c[i], v = a[i] - c[i], pa = abs(u), pb = abs(v), pc = abs(u + v);
        o[i] = (uint8_t)(x[i] + (pa <= pb && pa <= pc ? a[i] : pb <= pc ? b[i] : c[i]));
    }
}
static void avanza(Filas *F, Estado *e, const uint8_t *b, size_t n, int hilo) {
    uint64_t y = e->pos / F->fila; size_t r = (size_t)(e->pos % F->fila);
    while (n && e->pos < F->total) {
        if (F->png && !r) { e->f = *b++; n--; e->pos++; r = 1; if (e->f > 4) { mal(F); return; } continue; }
        const size_t c = r - (size_t)F->png, falta = (size_t)F->ancho - c, k = n < falta ? n : falta;
        deshace(e->f, F->nc, b, e->ant + c, e->act + c, k);
        F->d(F->ctx, y * F->ancho + c, e->act + c, k, hilo);
        b += k; n -= k; e->pos += k; r += k;
        if (r == F->fila) { uint8_t *t = e->ant; e->ant = e->act; e->act = t; r = 0; y++; }
    }
}
static int guarda(Tramo *t, const uint8_t *b, size_t n) {
    if (!n) return 1;                                     // sin cabeza no hay ni búfer
    if (n > t->cap - t->ncab) { size_t c = t->cap ? t->cap : 1u << 16; while (c - t->ncab < n) c *= 2; uint8_t *p = realloc(t->cab, c); if (!p) return 0; t->cab = p; t->cap = c; }
    memcpy(t->cab + t->ncab, b, n); t->ncab += n; return 1;
}
// Hace la cabeza con lo que dejó el tramo de antes y devuelve cómo queda.
static Estado *cose(Filas *F, Tramo *t, int hilo) {
    Estado *e = recoge(F, t->ini); if (e) avanza(F, e, t->cab, t->ncab, hilo);
    t->ncab = 0; t->cosido = 1; return e;
}
void filas_llega(void *f, uint64_t pos, const uint8_t *b, size_t n, int hilo) {
    Filas *F = f; Tramo *t = &F->t[hilo]; if (atomic_load_explicit(&F->mal, memory_order_relaxed)) return;
    if (!t->abierto) { t->abierto = 1; t->ini = t->pos = pos; t->ncab = 0; t->e = NULL; t->cosido = 0; if (!pos) { t->cosido = 1; if (!(t->e = nuevo(F, 0))) return; memset(t->e->ant, 0, (size_t)F->ancho); } }
    if (pos != t->pos) { mal(F); return; }
    t->pos = pos + n; if (pos >= F->total) return;        // lo que sobra detrás de la imagen
    if (n > F->total - pos) n = (size_t)(F->total - pos);
    if (!t->e) {
        const uint64_t salta = (F->fila - pos % F->fila) % F->fila; size_t q = salta < n ? (size_t)salta : n;
        while (q < n && F->png && b[q] > 1) q = F->fila < n - q ? q + (size_t)F->fila : n;
        if (!guarda(t, b, q)) { mal(F); return; }
        if (q < n) { if (!(t->e = nuevo(F, pos + q))) return; }
        else if (t->ncab > (1u << 20) + 4 * F->fila) { if (!(t->e = cose(F, t, hilo))) return; }
        b += q; n -= q;
    }
    if (n) avanza(F, t->e, b, n, hilo);
}
void filas_acaba(void *f, uint64_t pos, int hilo) {
    Filas *F = f; Tramo *t = &F->t[hilo]; Estado *e = t->e; const int abierto = t->abierto; t->abierto = 0; t->e = NULL;
    if (!abierto || t->ini >= F->total) return;
    if (!atomic_load(&F->mal) && pos != t->pos) mal(F);
    if (atomic_load(&F->mal)) { if (e) sobra(F, e); return; }
    if (!e && !(e = cose(F, t, hilo))) return;
    if (pos < F->total) deja(F, e); else sobra(F, e);     // primero lo que otro espera
    if (!t->cosido && (e = cose(F, t, hilo))) sobra(F, e);
}
Filas *filas_crea(int hilos, int nc, uint64_t ancho, uint64_t alto, int png, Destino d, void *ctx) {
    if (nc < 1 || nc > 4 || !ancho || ancho > 1u << 30 || !alto || alto > 1u << 30) return NULL;
    Filas *F = calloc(1, sizeof *F); if (!F) return NULL;
    const size_t nt = (size_t)hilos * sizeof(Tramo);
    if (!(F->t = aligned_alloc(LINEA_CACHE, nt))) { free(F); return NULL; }
    memset(F->t, 0, nt); F->nh = hilos; F->nc = nc; F->png = png != 0; F->ancho = ancho; F->fila = ancho + (uint64_t)F->png; F->total = F->fila * alto; F->d = d; F->ctx = ctx;
    pthread_mutex_init(&F->ce, NULL); pthread_cond_init(&F->aviso, NULL); return F;
}
int filas_suelta(Filas *F) {
    const int bien = !atomic_load(&F->mal);
    for (int i = 0; i < F->nh; i++) { free(F->t[i].cab); free(F->t[i].e); }
    for (int i = 0; i < 2; i++) for (Estado *e = i ? F->libres : F->dejados, *s; e; e = s) { s = e->sig; free(e); }
    pthread_mutex_destroy(&F->ce); pthread_cond_destroy(&F->aviso); free(F->t); free(F); return bien;
}
