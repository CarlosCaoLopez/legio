// Abre el documento y decide quién dibuja cada página: el motor propio si la entiende entera; si no, la reserva.
#include "motor.h"
#include "pagina.h"
#include "reserva.h"
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

struct Documento { fz_context *ctx; fz_document *doc; pdf_document *pdf; uint8_t *f; size_t nf; int n; uint8_t *rgb; size_t nrgb; };
static fz_context *ctx0;
void motor_prepara(void) {
    const char *h = getenv("MOTOR_HILOS");
    hilos_empieza(h ? atoi(h) : 0);
    ctx0 = reserva_contexto();
}
static void lanza(void *ctx, const char *m) { fz_throw(ctx, FZ_ERROR_GENERIC, "motor: %s", m); }

Documento *documento_abre(const char *ruta, int *paginas, char *err, int nerr) {
    fz_context *ctx = ctx0; Documento *d = calloc(1, sizeof *d); fz_stream *s = NULL; struct stat st;
    if (!ctx || !d) { snprintf(err, (size_t)nerr, "sin memoria"); free(d); return NULL; }
    d->ctx = ctx;
    const int fd = open(ruta, O_RDONLY | O_CLOEXEC);
    if (fd < 0 || fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0) { snprintf(err, (size_t)nerr, "no se puede leer el fichero"); if (fd >= 0) close(fd); free(d); return NULL; }
    void *m = mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); close(fd);
    if (m == MAP_FAILED) { snprintf(err, (size_t)nerr, "no se puede leer el fichero"); free(d); return NULL; }
    d->f = m; d->nf = (size_t)st.st_size;
    fz_var(s);
    fz_try(ctx) {
        s = fz_open_memory(ctx, d->f, d->nf);
        d->doc = fz_open_document_with_stream(ctx, "application/pdf", s);
        d->pdf = pdf_document_from_fz_document(ctx, d->doc);
        d->n = fz_count_pages(ctx, d->doc);
    }
    fz_always(ctx) fz_drop_stream(ctx, s);
    fz_catch(ctx) { snprintf(err, (size_t)nerr, "%s", fz_caught_message(ctx)); fz_report_error(ctx); documento_cierra(d); return NULL; }
    *paginas = d->n;
    return d;
}
void documento_cierra(Documento *d) {
    if (!d) return;
    fz_drop_document(d->ctx, d->doc);
    if (d->f) munmap(d->f, d->nf);
    free(d->rgb); free(d);
}

static int por_defecto_rgb(uint8_t *d, const float *s, int n) {
    for (int i = 0; i < n; i++) for (int k = 0; k < 3; k++) { const float v = s[4 * i + k] + (1 - s[4 * i + 3]); d[3 * i + k] = (uint8_t)(acota01(v) * 255.f + 0.5f); }
    return 0;
}
typedef struct { float *p; int w; } Papel;
static void blanco(void *v, int i, int hilo) { const Papel *q = v; (void)hilo; for (float *p = q->p + (size_t)i * (size_t)q->w * 4, *f = p + (size_t)q->w * 4; p < f; p++) *p = 1; }
typedef struct { const float *l; uint8_t *rgb; int w, h; } Sal;
static void sal(void *v, int i, int hilo) { Sal *s = v; (void)hilo; for (int y = i * 32; y < imin(s->h, i * 32 + 32); y++) por_defecto_rgb(s->rgb + (size_t)y * (size_t)s->w * 3, s->l + (size_t)y * (size_t)s->w * 4, s->w); }

static uint32_t rutas_activas(void) {                     // MOTOR_SIN=puntos,rondas,... apaga rutas: para las pruebas
    static const struct { const char *n; uint32_t r; } R[] = {{"puntos", R_PUNTOS}, {"rondas", R_RONDAS}, {"recortes", R_RECORTES}, {"cadena", R_CADENA}, {"agujas", R_AGUJAS}, {"bucle", R_BUCLE}, {"texturas", R_TEXTURAS}};
    uint32_t r = R_TODAS; const char *s = getenv("MOTOR_SIN");
    for (size_t i = 0; s && i < sizeof R / sizeof *R; i++) if (strstr(s, R[i].n)) r &= ~R[i].r;
    return r;
}
// Caja y giro de la página, con lo heredado. Mismas reglas que la reserva (pdf_page_obj_transform), en double.
static void marco(Motor *M, pdf_obj *pag, pdf_obj *her[4], double r[4], int *giro, double *uu) {
    fz_context *ctx = M->ctx; double c[4]; pdf_obj *mb = her[0], *cb = her[1];
    if (pdf_array_len(ctx, mb) != 4) falla(&M->M, "página sin caja");
    for (int i = 0; i < 4; i++) r[i] = num_de(M, pdf_array_get(ctx, mb, i));
    if (r[0] > r[2]) { const double t = r[0]; r[0] = r[2]; r[2] = t; }
    if (r[1] > r[3]) { const double t = r[1]; r[1] = r[3]; r[3] = t; }
    if (cb) {
        if (pdf_array_len(ctx, cb) != 4) falla(&M->M, "CropBox rara");
        for (int i = 0; i < 4; i++) c[i] = num_de(M, pdf_array_get(ctx, cb, i));
        if (c[0] > c[2]) { const double t = c[0]; c[0] = c[2]; c[2] = t; }
        if (c[1] > c[3]) { const double t = c[1]; c[1] = c[3]; c[3] = t; }
        r[0] = dmax(r[0], c[0]); r[1] = dmax(r[1], c[1]); r[2] = dmin(r[2], c[2]); r[3] = dmin(r[3], c[3]);
    }
    if (!(r[2] - r[0] >= 1) || !(r[3] - r[1] >= 1)) falla(&M->M, "caja de página rara");
    const int g = pdf_to_int(ctx, her[2]);
    if (g % 90) falla(&M->M, "giro raro");
    *giro = ((g % 360) + 360) % 360;
    pdf_obj *u = pdf_dict_get(ctx, pag, PDF_NAME(UserUnit)); *uu = u ? num_de(M, u) : 1;
    if (!(*uu > 0)) falla(&M->M, "UserUnit rara");
}
static int propio(Documento *d, int n, int lado, Imagen *im) {
    fz_context *ctx = d->ctx; Motor *M = calloc(1, sizeof *M); int bien = 0; const double t0 = ahora_s();
    if (!M || !d->pdf || getenv("MOTOR_RESERVA")) { free(M); return 0; }
    M->M.tope = (size_t)14 << 30; M->M.lanza = lanza; M->M.quien = ctx; M->ctx = ctx; M->doc = d->pdf; M->fich = d->f; M->nfich = d->nf; M->rutas = (int)rutas_activas();
    fz_var(bien);
    fz_try(ctx) {
        pdf_obj *pag = NULL, *her[4]; double r[4], uu; int giro;
        if (!(M->rutas & R_CADENA) || !ruta_cadena(M, n - 1, &pag, her)) {
            static pdf_obj *const H[4] = {PDF_NAME(MediaBox), PDF_NAME(CropBox), PDF_NAME(Rotate), PDF_NAME(Resources)};
            pag = pdf_lookup_page_obj(ctx, d->pdf, n - 1); for (int i = 0; pag && i < 4; i++) her[i] = pdf_dict_get_inheritable(ctx, pag, H[i]);
        }
        if (!pag) falla(&M->M, "página que no está");
        if (pdf_array_len(ctx, pdf_dict_get(ctx, pag, PDF_NAME(Annots)))) falla(&M->M, "anotaciones");
        marco(M, pag, her, r, &giro, &uu);
        double w = (r[2] - r[0]) * uu, h = (r[3] - r[1]) * uu; if (giro % 180) { const double t = w; w = h; h = t; }
        const double e = lado / dmax(w, h); int W, H;
        if (w >= h) { W = lado; H = (int)(lado * h / w + 0.5); } else { H = lado; W = (int)(lado * w / h + 0.5); }
        W = imax(W, 1); H = imax(H, 1);
        const double k = uu * e; Mat m;
        switch (giro) {
        case 0: m = (Mat){k, 0, 0, -k, -r[0] * k, r[3] * k}; break;
        case 90: m = (Mat){0, k, k, 0, -r[1] * k, -r[0] * k}; break;
        case 180: m = (Mat){-k, 0, 0, k, r[2] * k, -r[1] * k}; break;
        default: m = (Mat){0, -k, -k, 0, r[3] * k, r[2] * k}; break;
        }
        pdf_obj *res = her[3];
        Lista L = {.w = W, .h = H};
        const Lexico *lx = contenido_de(M, pdf_dict_get(ctx, pag, PDF_NAME(Contents)));
        const double t1 = ahora_s();
        interpreta(M, &L, lx, res, m, NULL, -1);
        const double t2 = ahora_s();
        float *lz = pide0(&M->M, (size_t)W * (size_t)H * 16);
        // Sin /Group, la página se mezcla directamente sobre el papel; con él, es un grupo aislado que se pone sobre blanco al final.
        if (!pdf_dict_get(ctx, pag, PDF_NAME(Group))) reparte(H, blanco, &(Papel){lz, W});
        pinta(M, &L, lz);
        const double t3 = ahora_s();
        Sal s = {lz, d->rgb, W, H}; reparte((H + 31) / 32, sal, &s);
        im->w = W; im->h = H; im->wpt = w; im->hpt = h; im->quien = "propio";
        cronica("página %d: leer %.2f, interpretar %.2f, pintar %.2f ms; %zu dibujos", n, (t1 - t0) * 1e3, (t2 - t1) * 1e3, (t3 - t2) * 1e3, L.d.n);
        bien = 1;
    }
    fz_always(ctx) motor_suelta(M);
    fz_catch(ctx) { cronica("página %d a la reserva: %s", n, fz_caught_message(ctx)); fz_ignore_error(ctx); bien = 0; }
    free(M);
    return bien;
}
int documento_pagina(Documento *d, int n, int lado, Imagen *im, char *err, int nerr) {
    fz_context *ctx = d->ctx; fz_page *p = NULL; int bien = 0;
    if (n < 1 || n > d->n) { snprintf(err, (size_t)nerr, "la página no existe"); return 0; }
    if (lado < 1 || lado > 30000) { snprintf(err, (size_t)nerr, "tamaño fuera de rango"); return 0; }
    const size_t nb = (size_t)lado * (size_t)lado * 3;
    if (nb > d->nrgb) { free(d->rgb); d->nrgb = 0; if (!(d->rgb = malloc(nb))) { snprintf(err, (size_t)nerr, "sin memoria"); return 0; } d->nrgb = nb; }
    im->rgb = d->rgb;
    if (propio(d, n, lado, im)) return 1;
    fz_var(p); fz_var(bien);
    fz_try(ctx) {
        p = fz_load_page(ctx, d->doc, n - 1);
        const fz_rect r = fz_bound_page(ctx, p); const double w = r.x1 - r.x0, h = r.y1 - r.y0;
        if (!(w > 0) || !(h > 0) || !isfinite(w) || !isfinite(h)) fz_throw(ctx, FZ_ERROR_LIMIT, "página sin tamaño");
        const float e = (float)(lado / dmax(w, h));
        if (w >= h) { im->w = lado; im->h = (int)(lado * h / w + 0.5); } else { im->h = lado; im->w = (int)(lado * w / h + 0.5); }
        im->w = imax(im->w, 1); im->h = imax(im->h, 1); im->wpt = w; im->hpt = h; im->quien = "reserva";
        const fz_matrix m = fz_concat(fz_translate(-r.x0, -r.y0), fz_scale(e, e));
        if (!reserva_dibuja(ctx, p, m, im->w, im->h, d->rgb)) fz_throw(ctx, FZ_ERROR_GENERIC, "no se puede dibujar");
        bien = 1;
    }
    fz_always(ctx) fz_drop_page(ctx, p);
    fz_catch(ctx) { snprintf(err, (size_t)nerr, "%s", fz_caught_message(ctx)); fz_report_error(ctx); }
    return bien;
}
