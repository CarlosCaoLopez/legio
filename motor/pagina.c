// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Abre el documento y decide quién dibuja cada página: el motor propio si la entiende entera; si no, la reserva.
#include "motor.h"
#include "pagina.h"
#include "reserva.h"
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

struct Documento { fz_context *ctx; fz_document *doc; pdf_document *pdf; uint8_t *f; size_t nf; int n; uint8_t *rgb; size_t nrgb; Motor *fijo; };
static fz_context *ctx0;
void motor_prepara(void) {
    const char *h = getenv("MOTOR_HILOS");
    hilos_empieza(h ? atoi(h) : 0);
    ctx0 = reserva_contexto();
}
static void lanza(void *ctx, const char *m) { fz_throw(ctx, FZ_ERROR_GENERIC, "motor: %s", m); }

// El flujo en memoria de MuPDF 1.28.7 salta con un int: en un fichero de más de 2 GiB acaba leyendo fuera de él.
static void salta(fz_context *ctx, fz_stream *s, int64_t a, int desde) {
    const int64_t ya = s->pos - (s->wp - s->rp); (void)ctx;
    if (desde == 1) a += ya; else if (desde == 2) a += s->pos;
    a = a < 0 ? 0 : a > s->pos ? s->pos : a;
    s->rp += a - ya;
}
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
        s = fz_open_memory(ctx, d->f, d->nf); s->seek = salta;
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
    if (d->fijo) { motor_suelta(d->fijo); free(d->fijo); }
    fz_drop_document(d->ctx, d->doc);
    if (d->f) munmap(d->f, d->nf);
    free(d->rgb); free(d);
}

static uint32_t rutas_activas(void) {                     // MOTOR_SIN=puntos,rondas,... apaga rutas: para las pruebas
    static const struct { const char *n; uint32_t r; } R[] = {{"puntos", R_PUNTOS}, {"rondas", R_RONDAS}, {"recortes", R_RECORTES}, {"cadena", R_CADENA}, {"agujas", R_AGUJAS}, {"bucle", R_BUCLE}, {"texturas", R_TEXTURAS}, {"trozos", R_TROZOS}, {"corrido", R_CORRIDO}, {"tinta", R_TINTA}, {"vuelo", R_VUELO}};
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
// Baja por /Count hasta la página, sin cargar el resto del árbol. En cada nodo visitado, los hijos tienen que sumar lo que él dice y ser
// páginas o nodos con todas las letras; si no, NULL, y la página la busca MuPDF recorriendo el árbol entero.
static pdf_obj *baja(fz_context *ctx, pdf_document *doc, int k) {
    pdf_obj *n = pdf_dict_get(ctx, pdf_dict_get(ctx, pdf_trailer(ctx, doc), PDF_NAME(Root)), PDF_NAME(Pages));
    if (doc->fwd_page_map || k < 0 || !pdf_is_int(ctx, pdf_dict_get(ctx, n, PDF_NAME(Count))) || k >= pdf_to_int(ctx, pdf_dict_get(ctx, n, PDF_NAME(Count)))) return NULL;
    for (int hondo = 0; hondo < 32; hondo++) {
        pdf_obj *kids = pdf_dict_get(ctx, n, PDF_NAME(Kids)), *sig = NULL; const int len = pdf_array_len(ctx, kids); int64_t suma = 0; int hoja = 0, resto = 0;
        if (len < 1 || len > 64) return NULL;
        for (int i = 0; i < len; i++) {
            pdf_obj *h = pdf_array_get(ctx, kids, i), *t = pdf_dict_get(ctx, h, PDF_NAME(Type)), *c = pdf_dict_get(ctx, h, PDF_NAME(Count)); const int es = pdf_name_eq(ctx, t, PDF_NAME(Page));
            if (!es && (!pdf_name_eq(ctx, t, PDF_NAME(Pages)) || !pdf_is_int(ctx, c) || pdf_to_int64(ctx, c) < 0 || pdf_to_int64(ctx, c) > INT32_MAX)) return NULL;
            if (es && pdf_dict_get(ctx, h, PDF_NAME(Kids))) return NULL;
            if (pdf_dict_get(ctx, h, PDF_NAME(Parent)) && pdf_to_num(ctx, pdf_dict_get(ctx, h, PDF_NAME(Parent))) != pdf_to_num(ctx, n)) return NULL;
            const int64_t v = es ? 1 : pdf_to_int64(ctx, c); if (!sig && k >= suma && k < suma + v) { sig = h; hoja = es; resto = (int)(k - suma); }
            suma += v;
        }
        if (!sig || suma != pdf_to_int64(ctx, pdf_dict_get(ctx, n, PDF_NAME(Count)))) return NULL;
        if (hoja) return sig;
        n = sig; k = resto;
    }
    return NULL;
}
static int propio(Documento *d, int n, int lado, Imagen *im, int otra) {                           // otra: segunda vez, sin suponer nada al leer
    fz_context *ctx = d->ctx; Motor *M = calloc(1, sizeof *M); int bien = 0; const double t0 = ahora_s();
    if (!M || !d->pdf || getenv("MOTOR_RESERVA")) { free(M); return 0; }
    M->M.tope = (size_t)14 << 30; M->M.lanza = lanza; M->M.quien = ctx; M->ctx = ctx; M->doc = d->pdf; M->fich = d->f; M->nfich = d->nf; M->rutas = (int)rutas_activas(); int repite = 0;
    if (!d->fijo && (d->fijo = calloc(1, sizeof *d->fijo))) *d->fijo = *M;
    M->fijo = d->fijo;
    fz_var(bien);
    fz_try(ctx) {
        pdf_obj *pag = NULL, *her[4]; double r[4], uu; int giro;
        if (!(M->rutas & R_CADENA) || !ruta_cadena(M, n - 1, &pag, her)) {
            static pdf_obj *const H[4] = {PDF_NAME(MediaBox), PDF_NAME(CropBox), PDF_NAME(Rotate), PDF_NAME(Resources)};
            pag = baja(ctx, d->pdf, n - 1); if (!pag) pag = pdf_lookup_page_obj(ctx, d->pdf, n - 1);
            for (int i = 0; pag && i < 4; i++) her[i] = pdf_dict_get_inheritable(ctx, pag, H[i]);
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
        M->vuelo = otra ? NULL : vuelo_prepara(M, m, W, H); M->res = res; M->cuece = 1;
        const Lexico *lx = contenido_de(M, pdf_dict_get(ctx, pag, PDF_NAME(Contents))); M->cuece = 0;
        const double t1 = ahora_s();
        interpreta(M, &L, lx, res, m, NULL, -1);
        const double t2 = ahora_s();
        // Sin /Group, la página se mezcla directamente sobre el papel; con él, es un grupo aislado que se pone sobre blanco al final.
        pinta_pagina(M, &L, !pdf_dict_get(ctx, pag, PDF_NAME(Group)), d->rgb);
        const double t3 = ahora_s();
        im->w = W; im->h = H; im->wpt = w; im->hpt = h; im->quien = "propio";
        cronica("página %d: leer %.2f, interpretar %.2f, pintar %.2f ms; %zu dibujos", n, (t1 - t0) * 1e3, (t2 - t1) * 1e3, (t3 - t2) * 1e3, L.d.n);
        bien = 1;
    }
    fz_always(ctx) { repite = M->desdice; motor_suelta(M); }
    fz_catch(ctx) { cronica(repite && !otra ? "página %d, otra vez sin la ruta vuelo: %s" : "página %d a la reserva: %s", n, fz_caught_message(ctx)); fz_ignore_error(ctx); bien = 0; }
    if (d->fijo && (!bien || d->fijo->M.total > (size_t)256 << 20 || d->fijo->fuentes.n > 64)) { motor_suelta(d->fijo); free(d->fijo); d->fijo = NULL; }   // a medias, o demasiado
    free(M);
    return !bien && repite && !otra ? propio(d, n, lado, im, 1) : bien;
}
int documento_pagina(Documento *d, int n, int lado, Imagen *im, char *err, int nerr) {
    fz_context *ctx = d->ctx; fz_page *p = NULL; int bien = 0;
    if (n < 1 || n > d->n) { snprintf(err, (size_t)nerr, "la página no existe"); return 0; }
    if (lado < 1 || lado > 30000) { snprintf(err, (size_t)nerr, "tamaño fuera de rango"); return 0; }
    const size_t nb = (size_t)lado * (size_t)lado * 3;
    if (nb > d->nrgb) { free(d->rgb); d->nrgb = 0; if (!(d->rgb = malloc(nb))) { snprintf(err, (size_t)nerr, "sin memoria"); return 0; } d->nrgb = nb; }
    im->rgb = d->rgb;
    if (propio(d, n, lado, im, 0)) return 1;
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
