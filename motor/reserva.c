// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
#include "comun.h"
#include "fuentes.h"
#include "reserva.h"
#include <errno.h>
#include <pthread.h>
#include <time.h>
#ifdef __APPLE__
#include <malloc/malloc.h>
#define TAMANO(p) malloc_size(p)
#else
#include <malloc.h>
#define TAMANO(p) malloc_usable_size(p)
#endif

enum { MAX_CTX = 64, MARGEN = 16, BANDAS = 16, CARGADA = 200000 };
static const size_t TOPE = (size_t)16 << 30;              // la arena corta a los 24 GB: mejor un error limpio antes
static pthread_mutex_t cerr[FZ_LOCK_MAX];
static atomic_size_t usado;
static fz_context *base, *copia[MAX_CTX];

static void cierra(void *u, int l) { (void)u; pthread_mutex_lock(&cerr[l]); }
static void abre(void *u, int l) { (void)u; pthread_mutex_unlock(&cerr[l]); }
static void *pide_(void *u, size_t n) {
    (void)u;
    if (n > TOPE || atomic_load_explicit(&usado, memory_order_relaxed) > TOPE - n) return NULL;
    void *p = malloc(n); if (p) atomic_fetch_add_explicit(&usado, TAMANO(p), memory_order_relaxed);
    return p;
}
static void *cambia_(void *u, void *v, size_t n) {
    (void)u;
    const size_t a = v ? TAMANO(v) : 0;
    if (n > TOPE || (n > a && atomic_load_explicit(&usado, memory_order_relaxed) > TOPE - n)) return NULL;
    void *p = realloc(v, n); if (!p) return NULL;
    atomic_fetch_sub_explicit(&usado, a, memory_order_relaxed); atomic_fetch_add_explicit(&usado, TAMANO(p), memory_order_relaxed);
    return p;
}
static void suelta_(void *u, void *p) { (void)u; if (p) atomic_fetch_sub_explicit(&usado, TAMANO(p), memory_order_relaxed); free(p); }

fz_context *reserva_contexto(void) {
    static fz_alloc_context al = {NULL, pide_, cambia_, suelta_};
    static fz_locks_context lo = {NULL, cierra, abre};
    for (int i = 0; i < FZ_LOCK_MAX; i++) pthread_mutex_init(&cerr[i], NULL);
    base = fz_new_context(&al, &lo, FZ_STORE_DEFAULT);
    if (base) { fz_register_document_handlers(base); fuentes_del_sistema(base); }
    return base;
}
void reserva_suelta(void) { for (int i = 0; i < MAX_CTX; i++) { fz_drop_context(copia[i]); copia[i] = NULL; } fz_drop_context(base); base = NULL; }

// Plazo: MuPDF dibuja a fuerza bruta, y hay ficheros que no acabarían nunca. Pasado, se le pide que pare y la página da un error limpio.
static struct { pthread_mutex_t m; pthread_cond_t c; int en, vencido; struct timespec fin; fz_cookie g[MAX_CTX + 1]; } P = {.m = PTHREAD_MUTEX_INITIALIZER, .c = PTHREAD_COND_INITIALIZER};
void (*reserva_colgada)(void);
static void *vigila(void *v) {
    (void)v; pthread_mutex_lock(&P.m);
    while (P.en) if (pthread_cond_timedwait(&P.c, &P.m, &P.fin) == ETIMEDOUT && P.en) { P.vencido = 1; for (int i = 0; i <= MAX_CTX; i++) P.g[i].abort = 1; break; }
    // Hay bucles de MuPDF que no miran la señal (las celdas de un patrón). Si en 10 s no ha vuelto, no va a volver: que decida quien nos llama.
    P.fin.tv_sec += 10; while (P.en && P.vencido) if (pthread_cond_timedwait(&P.c, &P.m, &P.fin) == ETIMEDOUT && P.en) { if (reserva_colgada) reserva_colgada(); break; }
    pthread_mutex_unlock(&P.m); return NULL;
}
static int plazo_empieza(pthread_t *h) {
    const char *e = getenv("MOTOR_PLAZO"); const int s = e ? atoi(e) : 280; memset(P.g, 0, sizeof P.g); P.vencido = 0; P.en = 1;
    clock_gettime(CLOCK_REALTIME, &P.fin); P.fin.tv_sec += s > 0 ? s : 1;
    if (pthread_create(h, NULL, vigila, NULL)) { P.en = 0; return 0; }
    return 1;
}
static void plazo_acaba(pthread_t h) { pthread_mutex_lock(&P.m); P.en = 0; pthread_cond_signal(&P.c); pthread_mutex_unlock(&P.m); pthread_join(h, NULL); }

typedef struct { fz_display_list *l; fz_matrix m; int w, h, k; uint8_t *rgb; atomic_int mal; } Obra;
static void a_rgb(fz_context *c, fz_pixmap *p, int de, int alto, int y0, int w, uint8_t *rgb) {
    const ptrdiff_t paso = fz_pixmap_stride(c, p); const uint8_t *s = fz_pixmap_samples(c, p) + de * paso;
    for (int y = 0; y < alto; y++) memcpy(rgb + (size_t)(y0 + y) * (size_t)w * 3, s + y * paso, (size_t)w * 3);
}
static void banda(void *v, int i, int hilo) {
    Obra *o = v; fz_context *c = hilo ? copia[hilo] : base; fz_pixmap *p = NULL; fz_device *d = NULL;
    const int y0 = (int)((int64_t)o->h * i / o->k), y1 = (int)((int64_t)o->h * (i + 1) / o->k);
    if (y0 >= y1) return;
    const int a0 = imax(0, y0 - MARGEN), a1 = imin(o->h, y1 + MARGEN);   // MuPDF redondea distinto junto al borde de lo que pinta: esas filas se tiran
    fz_var(p); fz_var(d);
    fz_try(c) {
        p = fz_new_pixmap_with_bbox(c, fz_device_rgb(c), fz_make_irect(0, a0, o->w, a1), NULL, 0);
        fz_clear_pixmap_with_value(c, p, 255);
        d = fz_new_draw_device(c, fz_identity, p);
        fz_run_display_list(c, o->l, d, o->m, fz_make_rect(0, (float)a0, (float)o->w, (float)a1), &P.g[hilo]);
        fz_close_device(c, d);
        a_rgb(c, p, y0 - a0, y1 - y0, y0, o->w, o->rgb);
    }
    fz_always(c) { fz_drop_device(c, d); fz_drop_pixmap(c, p); }
    fz_catch(c) { fz_report_error(c); atomic_store(&o->mal, 1); }
}
// Con imágenes no se reparte: MuPDF saca de cada una el trozo que pide la banda, o uno mayor si otra banda ya lo dejó en la caché, y el
// dibujo dependía de quién llegara antes (hasta 118 niveles en algún píxel). Además, cada banda descomprimía entera la imagen que tocaba.
// Tampoco con degradados, grupos, máscaras ni patrones: los calcula según lo que se ve de ellos, y por bandas salen distintos (hasta 156).
typedef struct { fz_device d; int hay; int64_t puntos; } Mira;
static void mira_imagen(fz_context *c, fz_device *d, fz_image *i, fz_matrix m, float a, fz_color_params q) { (void)c; (void)i; (void)m; (void)a; (void)q; ((Mira *)d)->hay = 1; }
static void mira_mascara(fz_context *c, fz_device *d, fz_image *i, fz_matrix m, fz_colorspace *cs, const float *k, float a, fz_color_params q) { (void)c; (void)i; (void)m; (void)cs; (void)k; (void)a; (void)q; ((Mira *)d)->hay = 1; }
static void mira_recorte(fz_context *c, fz_device *d, fz_image *i, fz_matrix m, fz_rect r) { (void)c; (void)i; (void)m; (void)r; ((Mira *)d)->hay = 1; }
static void mira_sombra(fz_context *c, fz_device *d, fz_shade *s, fz_matrix m, float a, fz_color_params q) { (void)c; (void)s; (void)m; (void)a; (void)q; ((Mira *)d)->hay = 1; }
static void mira_grupo(fz_context *c, fz_device *d, fz_rect r, fz_colorspace *cs, int ai, int ko, int modo, float a) { (void)c; (void)r; (void)cs; (void)ai; (void)ko; (void)modo; (void)a; ((Mira *)d)->hay = 1; }
static void mira_suave(fz_context *c, fz_device *d, fz_rect r, int lum, fz_colorspace *cs, const float *k, fz_color_params q) { (void)c; (void)r; (void)lum; (void)cs; (void)k; (void)q; ((Mira *)d)->hay = 1; }
static int mira_celda(fz_context *c, fz_device *d, fz_rect r, fz_rect v, float x, float y, fz_matrix m, int id, int doc) { (void)c; (void)r; (void)v; (void)x; (void)y; (void)m; (void)id; (void)doc; ((Mira *)d)->hay = 1; return 0; }
static void p1(fz_context *c, void *v, float x, float y) { (void)c; (void)x; (void)y; ++*(int64_t *)v; }
static void p3(fz_context *c, void *v, float a, float b, float d, float e, float f, float g) { (void)c; (void)a; (void)b; (void)d; (void)e; (void)f; (void)g; *(int64_t *)v += 8; }
static void p0(fz_context *c, void *v) { (void)c; (void)v; }
static const fz_path_walker CUENTA = {.moveto = p1, .lineto = p1, .curveto = p3, .closepath = p0};
static void mira_relleno(fz_context *c, fz_device *d, const fz_path *p, int eo, fz_matrix m, fz_colorspace *cs, const float *k, float a, fz_color_params q) { (void)eo; (void)m; (void)cs; (void)k; (void)a; (void)q; fz_walk_path(c, p, &CUENTA, &((Mira *)d)->puntos); }
static void mira_trazo(fz_context *c, fz_device *d, const fz_path *p, const fz_stroke_state *s, fz_matrix m, fz_colorspace *cs, const float *k, float a, fz_color_params q) { (void)s; (void)m; (void)cs; (void)k; (void)a; (void)q; fz_walk_path(c, p, &CUENTA, &((Mira *)d)->puntos); }
// Un lado cortado por la banda también se redondea de otra forma (hasta 17 niveles en su borde). Solo se parte lo que MuPDF tardaría mucho en
// dibujar, y siempre en las mismas bandas: el dibujo no depende de los hilos.
static int se_parte(fz_context *ctx, fz_display_list *l) {
    Mira *m = fz_new_derived_device(ctx, Mira); int r = 0; fz_var(r); m->d.fill_image = mira_imagen; m->d.fill_image_mask = mira_mascara; m->d.clip_image_mask = mira_recorte;
    m->d.fill_path = mira_relleno; m->d.stroke_path = mira_trazo; m->d.fill_shade = mira_sombra; m->d.begin_group = mira_grupo; m->d.begin_mask = mira_suave; m->d.begin_tile = mira_celda;
    fz_try(ctx) { fz_run_display_list(ctx, l, &m->d, fz_identity, fz_infinite_rect, &P.g[MAX_CTX]); fz_close_device(ctx, &m->d); r = !m->hay && m->puntos > CARGADA; }
    fz_always(ctx) fz_drop_device(ctx, &m->d);
    fz_catch(ctx) fz_rethrow(ctx);
    return r;
}
static int dibuja(fz_context *ctx, fz_page *page, fz_matrix m, int w, int h, uint8_t *rgb) {
    fz_display_list *l = NULL; fz_device *d = NULL; fz_pixmap *p = NULL; int bien = 0;
    fz_var(l); fz_var(d); fz_var(p); fz_var(bien);
    const int nh = imin(hilos_cuantos(), MAX_CTX);
    for (int i = 1; i < nh; i++) if (!copia[i] && !(copia[i] = fz_clone_context(base))) return 0;
    {
        fz_try(ctx) {
            l = fz_new_display_list(ctx, fz_bound_page(ctx, page)); d = fz_new_list_device(ctx, l); fz_run_page(ctx, page, d, fz_identity, &P.g[MAX_CTX]); fz_close_device(ctx, d);
            Obra o = {.l = l, .m = m, .w = w, .h = h, .k = BANDAS, .rgb = rgb};
            if (se_parte(ctx, l)) { cronica("reserva: por bandas"); reparte(o.k, banda, &o); bien = !atomic_load(&o.mal); }
        }
        fz_always(ctx) { fz_drop_device(ctx, d); d = NULL; fz_drop_display_list(ctx, l); }
        fz_catch(ctx) { fz_report_error(ctx); bien = 0; }
        if (bien || P.vencido) return bien;
        cronica("reserva: de un tirón");
    }
    fz_try(ctx) {
        p = fz_new_pixmap_with_bbox(ctx, fz_device_rgb(ctx), fz_make_irect(0, 0, w, h), NULL, 0);
        fz_clear_pixmap_with_value(ctx, p, 255);
        d = fz_new_draw_device(ctx, fz_identity, p);
        fz_run_page(ctx, page, d, m, &P.g[MAX_CTX]);
        fz_close_device(ctx, d);
        a_rgb(ctx, p, 0, h, 0, w, rgb);
    }
    fz_always(ctx) { fz_drop_device(ctx, d); fz_drop_pixmap(ctx, p); }
    fz_catch(ctx) fz_rethrow(ctx);
    return 1;
}
int reserva_dibuja(fz_context *ctx, fz_page *page, fz_matrix m, int w, int h, uint8_t *rgb) {
    pthread_t v; const int hay = plazo_empieza(&v); int bien = 0, mal = 0; fz_var(bien); fz_var(mal);
    fz_try(ctx) bien = dibuja(ctx, page, m, w, h, rgb);
    fz_always(ctx) { if (hay) plazo_acaba(v); }
    fz_catch(ctx) { if (!P.vencido) fz_rethrow(ctx); fz_ignore_error(ctx); mal = 1; }
    if (P.vencido || mal) fz_throw(ctx, FZ_ERROR_LIMIT, "se acaba el plazo");
    return bien;
}
