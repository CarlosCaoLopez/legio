// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// De órdenes a una lista de dibujos. Lo que no conoce no lo adivina: falla() y dibuja la reserva.
#include "motor.h"

#define FALLA(t) falla(&M->M, t)
static pdf_obj *da(Motor *M, pdf_obj *d, const char *k) { return pdf_dict_gets(M->ctx, d, k); }

double num_de(Motor *M, pdf_obj *o) {
    if (pdf_is_int(M->ctx, o)) return (double)pdf_to_int64(M->ctx, o);
    if (pdf_is_real(M->ctx, o)) return (double)pdf_to_real(M->ctx, o);
    FALLA("se esperaba un número");
}
Mat matriz_de(Motor *M, pdf_obj *o) {
    if (!o) return IDENTIDAD;
    if (pdf_array_len(M->ctx, o) != 6) FALLA("matriz rara");
    double v[6]; for (int i = 0; i < 6; i++) v[i] = num_de(M, pdf_array_get(M->ctx, o, i));
    return (Mat){v[0], v[1], v[2], v[3], v[4], v[5]};
}
int flujo_flate(Motor *M, pdf_obj *o, const uint8_t **z, size_t *n, pdf_obj **parms) {
    fz_context *ctx = M->ctx; const int num = pdf_to_num(ctx, o);
    if (!M->fich || !num || M->doc->crypt || da(M, o, "DP") || da(M, o, "F")) return 0;
    pdf_obj *f = da(M, o, "Filter");
    if (pdf_is_array(ctx, f)) { if (pdf_array_len(ctx, f) != 1) return 0; f = pdf_array_get(ctx, f, 0); }
    if (!pdf_name_eq(ctx, f, PDF_NAME(FlateDecode))) return 0;
    pdf_obj *p = da(M, o, "DecodeParms"); if (pdf_is_array(ctx, p)) { if (pdf_array_len(ctx, p) != 1) return 0; p = pdf_array_get(ctx, p, 0); }
    if (p && !pdf_is_null(ctx, p) && !pdf_is_dict(ctx, p)) return 0;
    *parms = pdf_is_dict(ctx, p) ? p : NULL;
    const pdf_xref_entry *e = pdf_get_xref_entry_no_null(ctx, M->doc, num);
    const int64_t l = pdf_to_int64(ctx, da(M, o, "Length"));
    if (e->stm_buf || e->stm_ofs <= 0 || l <= 0 || (uint64_t)e->stm_ofs > M->nfich || (uint64_t)l > M->nfich - (uint64_t)e->stm_ofs) return 0;
    *z = M->fich + e->stm_ofs; *n = (size_t)l;
    // El /Length tiene que ser verdad: detrás, `endstream`. Si no, que lo repare la reserva.
    const uint8_t *q = *z + l, *fin = M->fich + M->nfich;
    while (q < fin && es_blanco(*q)) q++;
    return fin - q >= 9 && !memcmp(q, "endstream", 9);
}
int flujo_crudo(Motor *M, pdf_obj *o, const uint8_t **z, size_t *n) { pdf_obj *p; return !da(M, o, "DecodeParms") && flujo_flate(M, o, z, n, &p); }
// Los bytes de un flujo. *m se suelta con inflar_suelta si *ns >= 0; si no, son de un fz_buffer guardado en M->bufs.
#include "inflar.h"
static const uint8_t *bytes_de(Motor *M, pdf_obj *o, size_t *n, uint8_t **m, int64_t *ns) {
    const uint8_t *z; size_t nz; *m = NULL; *ns = -1;
    if (!pdf_is_stream(M->ctx, o)) FALLA("el contenido no es un flujo");
    if (flujo_crudo(M, o, &z, &nz) && nz > 1u << 16) {
        const double ti = ahora_s(); *ns = inflar_todo(z, nz, m, UINT64_C(4) << 30); if (nz > 1u << 22) cronica("  inflar %.1f MB: %.1f ms", (double)*ns / 1e6, (ahora_s() - ti) * 1e3);
        if (*ns >= 0) { *n = (size_t)*ns; return *m; }
        *m = NULL; cronica("flujo %d: no se deja inflar por trozos", pdf_to_num(M->ctx, o));
    }
    fz_buffer *b = pdf_load_stream(M->ctx, o);
    EMPUJA(&M->M, M->bufs) = b;
    fz_terminate_buffer(M->ctx, b);
    unsigned char *p; *n = fz_buffer_storage(M->ctx, b, &p);
    return p;
}
const uint8_t *bytes_flujo(Motor *M, pdf_obj *o, size_t *n) {
    const int num = pdf_to_num(M->ctx, o); struct Bytes b = {.num = num};
    for (size_t i = 0; num && i < M->bytes.n; i++) if (M->bytes.v[i].num == num) { *n = M->bytes.v[i].n; return M->bytes.v[i].p; }
    b.p = bytes_de(M, o, &b.n, &b.suelta, &b.ns); size_t i = M->bytes.n; (void)EMPUJA(&M->M, M->bytes); M->bytes.v[i] = b; *n = b.n;
    return b.p;
}
// Si algún flujo es grande, se leen todos según se inflan, sin escribir el texto entero. 0: que siga el camino normal.
static size_t corrido(void) { const char *s = getenv("MOTOR_CORRIDO"); return s ? (size_t)strtoull(s, NULL, 10) : (size_t)4 << 20; }   // desde cuántos bytes comprimidos; la variable es para las pruebas
static int principio(Motor *M, const Parte *p, int k) {   // los primeros 64 KB de texto, a la ruta vuelo
    enum { MIRA = 1 << 16 }; fz_context *ctx = M->ctx; uint8_t *t = pide(&M->M, MIRA + 64); size_t n = 0; fz_stream *z = NULL, *s = NULL; fz_var(z); fz_var(s);
    for (int i = 0; i < k && n < MIRA; i++) {
        if (!p[i].z) { const size_t m = p[i].n < MIRA - n ? p[i].n : MIRA - n; if (m) memcpy(t + n, p[i].p, m); n += m; }
        else {
            fz_try(ctx) { s = fz_open_memory(ctx, p[i].p, p[i].n); z = fz_open_flated(ctx, s, 15); n += fz_read(ctx, z, t + n, MIRA - n); }
            fz_always(ctx) { fz_drop_stream(ctx, z); fz_drop_stream(ctx, s); z = s = NULL; }
            fz_catch(ctx) { fz_ignore_error(ctx); return 0; }
        }
        if (n < MIRA) t[n++] = '\n';
    }
    memset(t + n, 0, 64); return vuelo_mira(M->vuelo, t, n);
}
static void letras_listas(Motor *M);
static int de_corrido(Motor *M, pdf_obj *o, struct Leido *L) {
    fz_context *ctx = M->ctx; if (!(M->rutas & R_CORRIDO)) return 0;
    const size_t gordo = corrido();
    const int lista = pdf_is_array(ctx, o), k = lista ? pdf_array_len(ctx, o) : 1; int hay = 0; const double t = ahora_s(); const uint8_t *z; size_t nz;
    for (int i = 0; i < k && !hay; i++) { pdf_obj *f = lista ? pdf_array_get(ctx, o, i) : o; hay = pdf_is_stream(ctx, f) && flujo_crudo(M, f, &z, &nz) && nz >= gordo; }
    if (!hay) return 0;
    Parte *p = pide(&M->M, (size_t)k * sizeof *p + 8);
    for (int i = 0; i < k; i++) {
        pdf_obj *f = lista ? pdf_array_get(ctx, o, i) : o;
        if (pdf_is_stream(ctx, f) && flujo_crudo(M, f, &z, &nz) && nz >= gordo) p[i] = (Parte){z, nz, 1};
        else { p[i].z = 0; p[i].p = bytes_flujo(M, f, &p[i].n); }
    }
    Cocina co; const int cuece = M->cuece && M->vuelo && principio(M, p, k) && (letras_listas(M), co = vuelo_cocina(M, M->vuelo), 1);
    const int64_t r = lee_partes(p, k, UINT64_C(4) << 30, &L->l, &L->suelta, cuece ? &co : NULL); if (r < 0) return 0;
    L->ns = r; cronica("  inflar y leer %.1f MB: %.1f ms, %zu órdenes", (double)L->l.n / 1e6, (ahora_s() - t) * 1e3, L->l.ops);
    if (cuece) { size_t mo = 0, he = 0; for (int i = 0; i < L->l.ntr; i++) { const Tramo *T = &L->l.tr[i]; mo += T->nmo; for (int j = 0; j < T->nhe; j++) he += T->he[j].subs; } if (mo + he) cronica("vuelo: %zu motas, %zu hebras", mo, he); }
    return 1;
}
// Los flujos pequeños de una lista, inflados a la vez. Al que no quepa en lo previsto o no cuadre lo inflará MuPDF, que además lo repara.
typedef struct { const uint8_t *z; uint8_t *sal; size_t nz, cap; int64_t n; } Chico;
static void infla_chico(void *v, int i, int h) { Chico *c = (Chico *)v + i; (void)h; if (c->z) c->n = inflar_serie(c->z, c->nz, c->sal, c->cap); if (c->n >= 0 && c->z) memset(c->sal + c->n, 0, 64); }
static Chico *chicos(Motor *M, pdf_obj *o, int k) {
    Chico *c = pide0(&M->M, (size_t)k * sizeof *c + 8); int hay = 0; size_t tot = 0;
    for (int i = 0; i < k; i++) c[i].n = -1;               // todos: al que no entre en el tope de abajo también hay que inflarlo
    for (int i = 0; i < k; i++) {
        pdf_obj *f = pdf_array_get(M->ctx, o, i); const uint8_t *z; size_t nz;
        if (!pdf_is_stream(M->ctx, f) || !flujo_crudo(M, f, &z, &nz) || nz > 1u << 16) continue;
        c[i].cap = nz * 8 + 4096; if ((tot += c[i].cap) > 64u << 20) break;   // el mismo flujo puede salir cien mil veces en la lista
        c[i].sal = pide(&M->M, c[i].cap + 64); c[i].z = z; c[i].nz = nz; hay++;
    }
    if (hay) reparte(k, infla_chico, c);
    return c;
}
const Lexico *contenido_de(Motor *M, pdf_obj *o) {
    fz_context *ctx = M->ctx; const int num = pdf_to_num(ctx, o);
    for (size_t i = 0; num && i < M->leidos.n; i++) if (M->leidos.v[i].num == num) return &M->leidos.v[i].l;
    struct Leido *L = &EMPUJA(&M->M, M->leidos); memset(L, 0, sizeof *L); L->ns = -1; L->num = num;
    const uint8_t *t; size_t n = 0;
    if (pdf_is_array(ctx, o)) {
        const int k = pdf_array_len(ctx, o);
        if (k > 100000) FALLA("demasiados flujos");
        if (de_corrido(M, o, L)) return &L->l;
        if (k == 1) t = bytes_de(M, pdf_array_get(ctx, o, 0), &n, &L->suelta, &L->ns);
        else {
            const uint8_t **p = pide(&M->M, (size_t)k * sizeof *p + 8); size_t *tam = pide(&M->M, (size_t)k * 8 + 8); uint8_t **s = pide(&M->M, (size_t)k * 8 + 8); int64_t *ns = pide(&M->M, (size_t)k * 8 + 8);
            int gordo = -1; size_t antes = 0, detras = 0; const uint8_t *z = NULL; size_t nz = 0;   // uno muy grande se infla ya en su sitio: copiarlo cuesta un tercio de inflarlo
            const Chico *ch = chicos(M, o, k);
            for (int i = 0; i < k; i++) {
                pdf_obj *f = pdf_array_get(ctx, o, i); const uint8_t *a; size_t na; s[i] = NULL; ns[i] = -1;
                if (gordo < 0 && pdf_is_stream(ctx, f) && flujo_crudo(M, f, &a, &na) && na > 4u << 20) { gordo = i; z = a; nz = na; tam[i] = 0; continue; }
                if (ch[i].n >= 0) { p[i] = ch[i].sal; tam[i] = (size_t)ch[i].n; } else p[i] = bytes_de(M, f, &tam[i], &s[i], &ns[i]);
                n += tam[i] + 1; if (gordo < 0) antes += tam[i] + 1; else detras += tam[i] + 1;
            }
            uint8_t *d = NULL, *q;
            if (gordo >= 0) {
                const int64_t r = inflar_entre(z, nz, &d, UINT64_C(4) << 30, antes, detras + 1);
                if (r >= 0) { tam[gordo] = (size_t)r; n += (size_t)r + 1; L->suelta = d; L->ns = (int64_t)n; }
                else { d = NULL; p[gordo] = bytes_de(M, pdf_array_get(ctx, o, gordo), &tam[gordo], &s[gordo], &ns[gordo]); n += tam[gordo] + 1; }
            }
            if (!d) { d = pide(&M->M, n + 64); gordo = -1; }
            q = d;
            for (int i = 0; i < k; i++) { if (i != gordo) memcpy(q, p[i], tam[i]); q += tam[i]; *q++ = '\n'; if (s[i]) inflar_suelta(s[i], ns[i]); }
            memset(q, 0, 64); t = d;
        }
    } else if (!o) { static const uint8_t vacio[64]; t = vacio; }
    else { if (de_corrido(M, o, L)) return &L->l; t = bytes_de(M, o, &n, &L->suelta, &L->ns); }
    const double t0 = ahora_s();
    // fz_terminate_buffer deja un cero detrás; los números se leen con el final a mano, así que basta
    if (!lee_contenido(t, n, &L->l)) FALLA("contenido que no entiende");
    if (n > 1u << 20) cronica("  leer %.1f MB: %.1f ms, %zu órdenes", (double)n / 1e6, (ahora_s() - t0) * 1e3, L->l.ops);
    return &L->l;
}

// ---- texto
typedef struct { int hay; float ancho, area, x0, y0, x1, y1; int n; uint8_t *c; Pt *p; } Glifo;   // contorno en unidades de em
struct Fuente { Motor *de; int num;                       // de: quien la guarda; con número, sirve para las demás páginas
    pdf_font_desc *f; Glifo *uno; VEC(struct { int gid; Glifo g; }) otros; };
typedef struct { Motor *M; VEC(uint8_t) c; VEC(Pt) p; Pt a; } Camino;
static void g_m(fz_context *ctx, void *a, float x, float y) { Camino *k = a; (void)ctx; EMPUJA(&k->M->M, k->c) = 'm'; EMPUJA(&k->M->M, k->p) = k->a = (Pt){x, y}; }
static void g_l(fz_context *ctx, void *a, float x, float y) { Camino *k = a; (void)ctx; EMPUJA(&k->M->M, k->c) = 'l'; EMPUJA(&k->M->M, k->p) = k->a = (Pt){x, y}; }
static void g_c(fz_context *ctx, void *a, float x1, float y1, float x2, float y2, float x3, float y3) {
    Camino *k = a; (void)ctx; EMPUJA(&k->M->M, k->c) = 'c';
    EMPUJA(&k->M->M, k->p) = (Pt){x1, y1}; EMPUJA(&k->M->M, k->p) = (Pt){x2, y2}; EMPUJA(&k->M->M, k->p) = k->a = (Pt){x3, y3};
}
static void g_h(fz_context *ctx, void *a) { Camino *k = a; (void)ctx; EMPUJA(&k->M->M, k->c) = 'h'; }

static void saca_glifo(Motor *M, Fuente *F, int gid, int cid, Glifo *g) {
    static const fz_path_walker W = {g_m, g_l, g_c, g_h, NULL, NULL, NULL, NULL};
    fz_context *ctx = M->ctx; memset(g, 0, sizeof *g); g->hay = 1;
    g->ancho = (float)pdf_lookup_hmtx(ctx, F->f, cid).w / 1000.f;
    fz_path *p = fz_outline_glyph(ctx, F->f->font, gid, fz_identity);
    if (!p) return;
    Camino k = {.M = M};
    fz_walk_path(ctx, p, &W, &k); fz_drop_path(ctx, p);
    g->n = (int)k.c.n; g->c = k.c.v; g->p = k.p.v;
    // área con signo del contorno aplanado y su caja
    double s = 0, x0 = 1e9, y0 = 1e9, x1 = -1e9, y1 = -1e9; Pt a = {0, 0}, ini = {0, 0}; const Pt *q = k.p.v;
    for (size_t i = 0; i <= k.c.n; i++) {
        const uint8_t c = i < k.c.n ? k.c.v[i] : 'm';
        if (c == 'm' || c == 'h') { s += a.x * ini.y - ini.x * a.y; a = ini; if (c == 'm' && i < k.c.n) a = ini = *q++; continue; }
        const int pasos = c == 'c' ? 8 : 1; Pt b = a;
        for (int j = 1; j <= pasos; j++) {
            Pt r;
            if (c == 'l') r = q[0];
            else { const double t = j / 8., u = 1 - t; r = (Pt){u * u * u * a.x + 3 * u * u * t * q[0].x + 3 * u * t * t * q[1].x + t * t * t * q[2].x, u * u * u * a.y + 3 * u * u * t * q[0].y + 3 * u * t * t * q[1].y + t * t * t * q[2].y}; }
            s += b.x * r.y - r.x * b.y; b = r;
            x0 = dmin(x0, r.x); y0 = dmin(y0, r.y); x1 = dmax(x1, r.x); y1 = dmax(y1, r.y);
        }
        x0 = dmin(x0, a.x); y0 = dmin(y0, a.y); x1 = dmax(x1, a.x); y1 = dmax(y1, a.y);
        q += c == 'c' ? 3 : 1; a = b;
    }
    g->area = (float)fabs(s / 2);
    if (x1 > x0) { g->x0 = (float)x0; g->y0 = (float)y0; g->x1 = (float)x1; g->y1 = (float)y1; }
}
static Fuente *fuente(Motor *M, pdf_obj *res, const char *nombre) {
    fz_context *ctx = M->ctx; pdf_obj *o = pdf_dict_gets(ctx, da(M, res, "Font"), nombre);
    const int num = pdf_to_num(ctx, o);
    if (!pdf_is_dict(ctx, o)) FALLA("fuente que no está");
    if (num && M->fijo) M = M->fijo;
    for (size_t i = 0; num && i < M->fuentes.n; i++) if (M->fuentes.v[i]->num == num) { if (!M->fuentes.v[i]->uno) FALLA("fuente que dibuja la reserva"); return M->fuentes.v[i]; }
    if (pdf_name_eq(ctx, pdf_dict_get(ctx, o, PDF_NAME(Subtype)), PDF_NAME(Type3))) FALLA("fuente Type3");
    Fuente *F = pide0(&M->M, sizeof *F); F->num = num; F->de = M;
    pdf_resource_stack rs = {NULL, res};
    F->f = pdf_load_font(ctx, M->doc, &rs, o);
    EMPUJA(&M->M, M->fuentes) = F;
    fz_font *f = F->f->font; const fz_font_flags_t *fl = fz_font_flags(f);
    if (!f || F->f->wmode || fl->fake_bold || fl->fake_italic || fl->ft_stretch || (fl->ft_substitute && strcmp(pdf_to_name(ctx, pdf_dict_get(ctx, o, PDF_NAME(BaseFont))), "Helvetica"))) FALLA("fuente que dibuja la reserva");
    F->uno = pide0(&M->M, 256 * sizeof(Glifo));
    return F;
}

// Un código de la cadena. En un hilo que no puede tocar MuPDF, solo los que ya se han sacado.
static Glifo *glifo(Motor *M, int suelto, Fuente *F, const uint8_t *b, const uint8_t *fin, int *pk, int *pcorto) {
    fz_context *ctx = M->ctx; unsigned cod = 0; const int k = *pk = pdf_decode_cmap(F->f->encoding, (unsigned char *)(uintptr_t)b, (unsigned char *)(uintptr_t)fin, &cod);
    if (k <= 0) FALLA("código de texto raro");
    const int corto = *pcorto = k == 1 && cod < 256; Glifo *G = NULL;
    if (corto && F->uno[cod].hay) return &F->uno[cod];
    if (suelto) FALLA("glifo sin sacar");
    const int cid = pdf_lookup_cmap(F->f->encoding, cod); if (cid < 0) FALLA("código sin glifo");
    const int gid = pdf_font_cid_to_gid(ctx, F->f, cid); if (gid < 0) FALLA("código sin glifo");
    if (corto) { saca_glifo(F->de, F, gid, cid, G = &F->uno[cod]); return G; }
    for (size_t j = 0; j < F->otros.n; j++) if (F->otros.v[j].gid == gid) return &F->otros.v[j].g;
    if (F->otros.n > 4096) FALLA("demasiados glifos");
    const size_t j = F->otros.n; (void)EMPUJA(&F->de->M, F->otros); F->otros.v[j].gid = gid; saca_glifo(F->de, F, gid, cid, G = &F->otros.v[j].g); return G;
}
int letras_de(const Fuente *F, const Letra *t, double cuerpo, Mat *tm, const Mat *m, const uint8_t *b, size_t n, int w, int h, Mota *o) {
    if (t->tr) return 0;
    enum { TINTAS = 64 }; struct { double x0, y0, x1, y1, d; } c[TINTAS]; int nc = 0;
    const Mat B = por(*tm, *m), A = por((Mat){cuerpo * t->tz, 0, 0, cuerpo, 0, t->ts}, B); const double dA = fabs(det(A)); double u = 0, x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30, tinta = 0;
    for (size_t i = 0; i < n; i++) {
        const Glifo *G = &F->uno[b[i]]; if (!G->hay) return -1;
        if (G->n && G->area > 0) {
            const double e = A.e + u * B.a, f = A.f + u * B.b, ax = A.a * G->x0, bx = A.a * G->x1, cx = A.c * G->y0, dx = A.c * G->y1, ay = A.b * G->x0, by = A.b * G->x1, cy = A.d * G->y0, dy = A.d * G->y1;
            const double p = e + dmin(ax, bx) + dmin(cx, dx), q = e + dmax(ax, bx) + dmax(cx, dx), r = f + dmin(ay, by) + dmin(cy, dy), s = f + dmax(ay, by) + dmax(cy, dy);
            x0 = dmin(x0, p); x1 = dmax(x1, q); y0 = dmin(y0, r); y1 = dmax(y1, s); if (nc == TINTAS || !(q - p < 1.5 && s - r < 1.5 && x1 - x0 <= 2 && y1 - y0 <= 2)) return 0;
            const double a = G->area * dA, k = dmax((q - p) * (s - r), 1e-30); tinta += dmin(a, k); c[nc].x0 = p; c[nc].y0 = r; c[nc].x1 = q; c[nc].y1 = s; c[nc++].d = dmin(1, a / k);
        }
        u += (G->ancho * cuerpo + t->tc + (b[i] == 32 ? t->tw : 0)) * t->tz;
    }
    o->w = o->h = 0; o->pad = 0;
    if (nc && !(x1 <= 0 || y1 <= 0 || x0 >= w || y0 >= h)) {   // si no, vacía o fuera
        if (!(x0 >= 0 && y0 >= 0 && x1 <= w && y1 <= h && isfinite(tinta))) return 0;
        const int x = (int)x0, y = (int)y0; double v[4] = {0}; if (x1 > x + 2 || y1 > y + 2) return 0;
        if (dmax(x1 - x0, y1 - y0) < 0.5) { nc = 1; c[0].x0 = x0; c[0].y0 = y0; c[0].x1 = x1; c[0].y1 = y1; c[0].d = dmin(1, tinta / dmax((x1 - x0) * (y1 - y0), 1e-30)); }   // como hace escribe()
        for (int i = 0; i < nc; i++) {
            const double X[2] = {dmax(dmin(c[i].x1, x + 1) - c[i].x0, 0), dmax(c[i].x1 - dmax(c[i].x0, x + 1), 0)}, Y[2] = {dmax(dmin(c[i].y1, y + 1) - c[i].y0, 0), dmax(c[i].y1 - dmax(c[i].y0, y + 1), 0)};
            for (int k = 0; k < 4; k++) v[k] += c[i].d * X[k & 1] * Y[k >> 1];
        }
        o->x = (int16_t)x; o->y = (int16_t)y; o->w = (uint8_t)(x + 1 < w ? 2 : 1); o->h = (uint8_t)(y + 1 < h ? 2 : 1);
        for (int k = 0; k < 4; k++) { const float z = (float)v[k]; o->c[k] = z < 2e-5f ? 0 : z > 1 - 2e-5f ? 1 : z; }
    }
    *tm = por((Mat){1, 0, 0, 1, u, 0}, *tm); return 1;
}
static void letras_listas(Motor *M) {                     // las fuentes de la página con los códigos de un byte, para usarlas desde los hilos
    fz_context *ctx = M->ctx; pdf_obj *d = da(M, M->res, "Font"); const int n = pdf_dict_len(ctx, d); const double t = ahora_s(); int k = 0; if (n > 8) return;
    for (int i = 0; i < n; i++) {
        const char *nom = pdf_to_name(ctx, pdf_dict_get_key(ctx, d, i)); Fuente *F = NULL; fz_var(F);
        fz_try(ctx) {
            F = fuente(M, M->res, nom);
            for (int c = 0; c < 256; c++) {               // los que fallan se quedan sin sacar: quien los use irá por el camino normal
                const uint8_t b = (uint8_t)c; unsigned cod = 0; if (F->uno[c].hay || pdf_decode_cmap(F->f->encoding, (unsigned char *)(uintptr_t)&b, (unsigned char *)(uintptr_t)&b + 1, &cod) != 1 || cod != (unsigned)c) continue;
                const int cid = pdf_lookup_cmap(F->f->encoding, cod), gid = cid < 0 ? -1 : pdf_font_cid_to_gid(ctx, F->f, cid); if (gid >= 0) saca_glifo(F->de, F, gid, cid, &F->uno[c]);
            }
        }
        fz_catch(ctx) { fz_ignore_error(ctx); F = NULL; }
        if (F) { vuelo_fuente(M->vuelo, nom, F); k++; }
    }
    if (n) cronica("  %d fuentes de %d preparadas: %.1f ms", k, n, (ahora_s() - t) * 1e3);
}

// ---- estado gráfico
typedef struct {
    Mat m; float rgb[2][3]; int32_t patron[2]; uint8_t cs[2];   // [0] relleno, [1] trazo; cs: 1 gris, 3 rgb, 9 patrón
    double w, fase; const double *guion; int ng, cap, join; double inglete;
    float ca[2]; uint8_t modo; int32_t masc, clip;
    Fuente *f; double cuerpo, tc, tw, tz, tl, ts; int tr;
} Gs;
typedef struct { int n; struct { char nom[64]; Fuente *f; } v[32]; } Fuentes;   // las que ya se han buscado por su nombre en estos recursos
typedef struct { int it; size_t io, iv, ip; } Sitio;      // una orden: tramo, orden, y por dónde van sus números y sus puntos
typedef struct {
    int suelto; uint8_t *let; Fuentes *nom;                             // suelto: en un hilo que no puede tocar MuPDF
    Motor *M; Lista *L; pdf_obj *res; Mat base; Gs g; VEC(Gs) pila;
    VEC(uint8_t) c; VEC(Pt) p, pb; Pt a, ini, ul;                 // path a medias, en píxeles
    int recorte, bt; Mat tm, tlm;
    VEC(Pt) q; VEC(struct Sub { size_t i, n; int cerrado; }) s;   // aplanado
    VEC(Seg) seg; VEC(Caja) caj;
    VEC(const Malla *) heb; size_t nheb; Metrica mk;      // los cerrados del path que ya vienen sumados, y cuántos son
    Plano *tin, pl;                                       // tin: si no es NULL, las piezas del trazo van a esa rejilla y no a caj ni a seg
    Lexico const *l;
} Int;

static void caja_de(Geo *g, double x0, double y0, double x1, double y1) {
    // un pelo de margen: de double a float se redondea
    g->x0 = (float)x0 - 1e-3f; g->y0 = (float)y0 - 1e-3f; g->x1 = (float)x1 + 1e-3f; g->y1 = (float)y1 + 1e-3f;
}
static void curva(Int *I, Pt a, Pt b, Pt c, Pt d) {
    Motor *M = I->M;
    const double ux = d.x - a.x, uy = d.y - a.y, l2 = ux * ux + uy * uy;
    // con los puntos de control sobre la cuerda y en orden, es una recta
    if (l2 > 0) {
        const double k = 1 / l2, e1 = fabs((b.x - a.x) * uy - (b.y - a.y) * ux), e2 = fabs((c.x - a.x) * uy - (c.y - a.y) * ux);
        const double t1 = ((b.x - a.x) * ux + (b.y - a.y) * uy) * k, t2 = ((c.x - a.x) * ux + (c.y - a.y) * uy) * k;
        if (e1 * e1 < 1e-6 * l2 && e2 * e2 < 1e-6 * l2 && t1 > -1e-6 && t1 < 1 + 1e-6 && t2 > -1e-6 && t2 < 1 + 1e-6) { EMPUJA(&M->M, I->q) = d; return; }
    }
    const double d1 = hypot(a.x - 2 * b.x + c.x, a.y - 2 * b.y + c.y), d2 = hypot(b.x - 2 * c.x + d.x, b.y - 2 * c.y + d.y);
    const int n = entero(ceil(sqrt(0.75 * dmax(d1, d2) / 0.03)), 1, 500);
    HUECO(&M->M, I->q, (size_t)n); Pt *restrict q = I->q.v + I->q.n; I->q.n += (size_t)n;   // sitio de una vez: así el bucle se vectoriza
    for (int i = 1; i < n; i++) {
        const double t = (double)i / n, u = 1 - t, A = u * u * u, B = 3 * u * u * t, C = 3 * u * t * t, D = t * t * t;
        q[i - 1] = (Pt){A * a.x + B * b.x + C * c.x + D * d.x, A * a.y + B * b.y + C * c.y + D * d.y};
    }
    q[n - 1] = d;
}
// Aplana un path en subcaminos (I->q, I->s).
static void aplana(Int *I, const uint8_t *c, size_t nc, const Pt *p) {
    Motor *M = I->M; I->q.n = I->s.n = 0; Pt a = {0, 0};
    for (size_t i = 0; i < nc; i++) {
        struct Sub *s = I->s.n ? &I->s.v[I->s.n - 1] : NULL;
        if (c[i] == 'm') { if (s && s->n == 1 && !s->cerrado && I->q.n == s->i + 1) { I->q.n--; I->s.n--; } a = *p++; EMPUJA(&M->M, I->s) = (struct Sub){I->q.n, 1, 0}; EMPUJA(&M->M, I->q) = a; continue; }
        if (!s) FALLA("path sin punto inicial");
        if (c[i] == 'h') { s->cerrado = 1; a = I->q.v[s->i]; continue; }
        if (s->cerrado) { EMPUJA(&M->M, I->s) = (struct Sub){I->q.n, 1, 0}; EMPUJA(&M->M, I->q) = a; }
        if (c[i] == 'l') { a = *p++; EMPUJA(&M->M, I->q) = a; }
        else { curva(I, a, p[0], p[1], p[2]); a = p[2]; p += 3; }
        s = &I->s.v[I->s.n - 1]; s->n = I->q.n - s->i;
    }
    if (I->s.n) { struct Sub *s = &I->s.v[I->s.n - 1]; if (s->n == 1 && !s->cerrado) I->s.n--; }
}
// ¿Es un rectángulo con los lados paralelos a los ejes? Admite vértices de más en los lados.
static int es_caja(const Pt *q, size_t n, double r[4]) {
    if (n < 4 || n > 12) return 0;
    double x0 = q[0].x, x1 = x0, y0 = q[0].y, y1 = y0;
    for (size_t i = 1; i < n; i++) { x0 = dmin(x0, q[i].x); x1 = dmax(x1, q[i].x); y0 = dmin(y0, q[i].y); y1 = dmax(y1, q[i].y); }
    const double e = 1e-9 * (fabs(x0) + fabs(x1) + fabs(y0) + fabs(y1)) + 1e-12;
    int esq = 0; double lx = 0, ly = 0;
    for (size_t i = 0; i < n; i++) {
        const Pt a = q[i], b = q[(i + 1) % n];
        const int bx = fabs(a.x - x0) <= e || fabs(a.x - x1) <= e, by = fabs(a.y - y0) <= e || fabs(a.y - y1) <= e;
        if (!bx && !by) return 0;
        if (fabs(a.x - b.x) > e && fabs(a.y - b.y) > e) return 0;
        if (fabs(a.x - b.x) > e && !(fabs(a.y - y0) <= e || fabs(a.y - y1) <= e)) return 0;
        if (fabs(a.y - b.y) > e && !(fabs(a.x - x0) <= e || fabs(a.x - x1) <= e)) return 0;
        esq += bx && by; lx += fabs(a.x - b.x); ly += fabs(a.y - b.y);
    }
    if (esq < 4 || fabs(lx - 2 * (x1 - x0)) > 8 * e || fabs(ly - 2 * (y1 - y0)) > 8 * e) return 0;   // una vuelta justa
    r[0] = x0; r[1] = y0; r[2] = x1; r[3] = y1;
    return 1;
}
static int es_convexo(const Pt *q, size_t n) {
    int s = 0; double giro = 0;
    for (size_t i = 0; i < n; i++) {
        const Pt a = q[i], b = q[(i + 1) % n], c = q[(i + 2) % n];
        const double k = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x), d = (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y);
        if (k > 0) { if (s < 0) return 0; s = 1; } else if (k < 0) { if (s > 0) return 0; s = -1; } else if (d < 0) return 0;
        giro += atan2(k, d);
    }
    return fabs(fabs(giro) - 2 * M_PI) < 0.1;             // una sola vuelta: ni estrellas ni pasadas dobles
}
// ¿Son curvas de un círculo? Se mira cada curva en cuatro puntos: a menos de 0,01 px del radio y girando siempre igual.
static int es_circulo(Int *I, double *cx, double *cy, double *r) {
    const size_t n = I->c.n; const uint8_t *c = I->c.v; const Pt *p = I->p.v;
    size_t k = 0; if (n < 4 || n > 40 || c[0] != 'm') return 0;
    for (size_t i = 1; i < n; i++) { if (c[i] == 'c') k++; else if (c[i] != 'h' || i != n - 1) return 0; }
    if (k < 3 || hypot(p[0].x - p[3 * k].x, p[0].y - p[3 * k].y) > 2e-3) return 0;
    double sx = 0, sy = 0;
    for (size_t i = 0; i < k; i++) { sx += p[3 * i].x; sy += p[3 * i].y; }
    sx /= (double)k; sy /= (double)k; double sr = 0;
    for (size_t i = 0; i < k; i++) sr += hypot(p[3 * i].x - sx, p[3 * i].y - sy);
    sr /= (double)k; double giro = 0, ant = atan2(p[0].y - sy, p[0].x - sx); int s = 0;
    for (size_t i = 0; i < k; i++) for (int j = 1; j <= 4; j++) {
        const double t = j / 4., u = 1 - t, A = u * u * u, B = 3 * u * u * t, C = 3 * u * t * t, D = t * t * t; const Pt *q = p + 3 * i;
        const double x = A * q[0].x + B * q[1].x + C * q[2].x + D * q[3].x - sx, y = A * q[0].y + B * q[1].y + C * q[2].y + D * q[3].y - sy;
        if (!(fabs(hypot(x, y) - sr) < 0.01)) return 0;
        double d = atan2(y, x) - ant; ant += d; if (d > M_PI) d -= 2 * M_PI; if (d < -M_PI) d += 2 * M_PI;
        if (d == 0 || (s && (d > 0) != (s > 0))) return 0;
        s = d > 0 ? 1 : -1; giro += d;
    }
    if (fabs(fabs(giro) - 2 * M_PI) > 1e-3) return 0;
    *cx = sx; *cy = sy; *r = sr;
    return 1;
}
static const void *guarda(Motor *M, const void *v, size_t b) { void *p = pide(&M->M, b); memcpy(p, v, b); return p; }

// Un millón de piezas: su caja y sus filas, a trozos, y sin copiarlas (el vector pasa a ser de la geometría).
enum { MUCHAS = 1 << 18, TANDA = 1 << 16 };
typedef struct { Geo *g; float *f, (*c)[4]; } Mide;
static void mide1(void *v, int i, int hilo) {
    const Mide *m = v; const Geo *g = m->g; (void)hilo; float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (size_t a = (size_t)i * TANDA, e = a + TANDA < g->n ? a + TANDA : g->n; a < e; a += 64) {
        float ya = 1e30f, yb = -1e30f;
        for (size_t j = a; j < a + 64 && j < e; j++) {
            if (g->tipo == G_CAJAS) { const Caja *c = (const Caja *)g->v + j; x0 = fmin2(x0, c->x0); x1 = fmax2(x1, c->x1); ya = fmin2(ya, c->y0); yb = fmax2(yb, c->y1); }
            else { const Seg *c = (const Seg *)g->v + j; x0 = fmin2(x0, fmin2(c->x0, c->x1)); x1 = fmax2(x1, fmax2(c->x0, c->x1)); ya = fmin2(ya, fmin2(c->y0, c->y1)); yb = fmax2(yb, fmax2(c->y0, c->y1)); }
        }
        m->f[a / 64 * 2] = ya; m->f[a / 64 * 2 + 1] = yb; y0 = fmin2(y0, ya); y1 = fmax2(y1, yb);
    }
    memcpy(m->c[i], (float[]){x0, y0, x1, y1}, 16);
}
static Geo geo_muchas(Motor *M, int tipo, const void *v, size_t n) {
    Geo g = {.tipo = (uint8_t)tipo, .factor = 1, .n = n, .v = v}; const int k = (int)((n + TANDA - 1) / TANDA);
    Mide m = {&g, pide(&M->M, (n + 63) / 64 * 8), pide(&M->M, (size_t)k * 16)}; reparte(k, mide1, &m);
    float c[4] = {1e30f, 1e30f, -1e30f, -1e30f}; for (int i = 0; i < k; i++) { c[0] = fmin2(c[0], m.c[i][0]); c[1] = fmin2(c[1], m.c[i][1]); c[2] = fmax2(c[2], m.c[i][2]); c[3] = fmax2(c[3], m.c[i][3]); }
    caja_de(&g, c[0], c[1], c[2], c[3]); g.filas = m.f;
    return g;
}
static Geo geo_cajas(Int *I) {
    if (I->caj.n > MUCHAS) { const Geo g = geo_muchas(I->M, G_CAJAS, I->caj.v, I->caj.n); memset(&I->caj, 0, sizeof I->caj); return g; }
    Geo g = {.tipo = G_CAJAS, .factor = 1, .n = I->caj.n}; double x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30;
    for (size_t i = 0; i < I->caj.n; i++) { const Caja *c = &I->caj.v[i]; x0 = dmin(x0, c->x0); y0 = dmin(y0, c->y0); x1 = dmax(x1, c->x1); y1 = dmax(y1, c->y1); }
    if (g.n == 1) g.una = I->caj.v[0]; else g.v = guarda(I->M, I->caj.v, I->caj.n * sizeof(Caja));
    caja_de(&g, x0, y0, x1, y1); prepara_filas(I->M, &g);
    return g;
}
static Geo geo_segs(Int *I, int tipo) {
    if (I->seg.n > MUCHAS) { const Geo g = geo_muchas(I->M, tipo, I->seg.v, I->seg.n); memset(&I->seg, 0, sizeof I->seg); return g; }
    Geo g = {.tipo = (uint8_t)tipo, .factor = 1, .n = I->seg.n}; float x0 = 1e30f, y0 = 1e30f, x1 = -1e30f, y1 = -1e30f;
    for (size_t i = 0; i < I->seg.n; i++) { const Seg *c = &I->seg.v[i]; x0 = fmin2(x0, fmin2(c->x0, c->x1)); y0 = fmin2(y0, fmin2(c->y0, c->y1)); x1 = fmax2(x1, fmax2(c->x0, c->x1)); y1 = fmax2(y1, fmax2(c->y0, c->y1)); }
    g.v = guarda(I->M, I->seg.v, I->seg.n * sizeof(Seg)); caja_de(&g, x0, y0, x1, y1); prepara_filas(I->M, &g);
    return g;
}
static void lado(Int *I, Pt a, Pt b) { if (a.y != b.y) EMPUJA(&I->M->M, I->seg) = (Seg){(float)a.x, (float)a.y, (float)b.x, (float)b.y}; }
static void lados(Int *I) {                               // los de todos los subcaminos, cerrados
    HUECO(&I->M->M, I->seg, I->q.n); Seg *g = I->seg.v + I->seg.n;
    for (size_t i = 0; i < I->s.n; i++) {
        const struct Sub *s = &I->s.v[i]; const Pt *q = I->q.v + s->i; if (!s->n) continue;
        Pt a = q[s->n - 1], b = q[0]; const Pt cierre[2] = {a, b};
        for (size_t k = 1; k < s->n; k++) { a = b; b = q[k]; *g = (Seg){(float)a.x, (float)a.y, (float)b.x, (float)b.y}; g += a.y != b.y; }
        a = cierre[0]; b = cierre[1]; if (a.y != b.y) *g++ = (Seg){(float)a.x, (float)a.y, (float)b.x, (float)b.y};
    }
    I->seg.n = (size_t)(g - I->seg.v);
}
// El relleno del path que hay. 0 si no pinta nada.
static int relleno(Int *I, int parimpar, Geo *g) {
    double cx, cy, r, R[4];
    if (es_circulo(I, &cx, &cy, &r)) { *g = (Geo){.tipo = G_CIRCULO, .factor = 1, .cx = cx, .cy = cy, .r = r}; caja_de(g, cx - r, cy - r, cx + r, cy + r); return 1; }
    aplana(I, I->c.v, I->c.n, I->p.v);
    if (!I->s.n) return 0;
    I->caj.n = I->seg.n = 0;
    if (I->s.n <= 64) {                                   // cajas sueltas que no se pisan
        int bien = 1;
        for (size_t i = 0; i < I->s.n && bien; i++) {
            bien = es_caja(I->q.v + I->s.v[i].i, I->s.v[i].n, R);
            for (size_t j = 0; j < I->caj.n && bien; j++) { const Caja *c = &I->caj.v[j]; bien = R[2] <= c->x0 || R[0] >= c->x1 || R[3] <= c->y0 || R[1] >= c->y1; }
            if (bien) EMPUJA(&I->M->M, I->caj) = (Caja){(float)R[0], (float)R[1], (float)R[2], (float)R[3], 1};
        }
        if (bien) { *g = geo_cajas(I); return 1; }
        I->caj.n = 0;
    }
    lados(I);
    if (!I->seg.n) return 0;
    *g = geo_segs(I, I->s.n == 1 && es_convexo(I->q.v, I->s.v[0].n) ? G_AREA : parimpar ? G_PARIMPAR : G_NOCERO);
    return 1;
}
// ---- trazo: cada pieza, un polígono en sentido positivo; la unión es el trazo
// Lo que llega justo al borde de una celda sin huecos sigue en la de al lado. Con su cobertura a medias y el recorte también a medias, en ese
// píxel asomaría el fondo: se prolonga 2 px fuera, y el recorte lo corta en su sitio. Solo formas de lados paralelos a los de la celda.
static int prolonga(const Celda *C, const Pt *p, Pt *q, size_t n) {   // 0: q no vale. p y q, cerrados
    const double det = fabs(C->m.a * C->m.d - C->m.b * C->m.c), ex = 2 * hypot(C->m.c, C->m.d) / det, ey = 2 * hypot(C->m.a, C->m.b) / det, tx = 1e-6 * (C->r[2] - C->r[0]), ty = 1e-6 * (C->r[3] - C->r[1]); int toca = 0;
    for (size_t i = 0; i < n; i++) { aplica(&C->inv, p[i].x, p[i].y, &q[i].x, &q[i].y); if (i && fabs(q[i].x - q[i - 1].x) > tx && fabs(q[i].y - q[i - 1].y) > ty) return 0; }
    if (fabs(q[0].x - q[n - 1].x) > tx && fabs(q[0].y - q[n - 1].y) > ty) return 0;
    for (size_t i = 0; i < n; i++) {
        const double x = fabs(q[i].x - C->r[0]) <= tx ? C->r[0] - ex : fabs(q[i].x - C->r[2]) <= tx ? C->r[2] + ex : q[i].x, y = fabs(q[i].y - C->r[1]) <= ty ? C->r[1] - ey : fabs(q[i].y - C->r[3]) <= ty ? C->r[3] + ey : q[i].y;
        if (x == q[i].x && y == q[i].y) q[i] = p[i]; else { toca = 1; aplica(&C->m, x, y, &q[i].x, &q[i].y); }
    }
    return toca;
}
static int prolonga_path(Int *I) {                        // deja el path prolongado en I->p y el suyo en I->pb: acaba() los devuelve a su sitio
    Motor *M = I->M; const Celda *C = I->L->celda; const size_t n = I->p.n; int toca = 0; if (!C || n < 4 || n > 4096) return 0;
    for (size_t i = 0; i < I->c.n; i++) if (I->c.v[i] == 'c') return 0;
    I->pb.n = 0; for (size_t i = 0; i < n; i++) EMPUJA(&M->M, I->pb) = I->p.v[i];
    for (size_t i = 0, k = 0; i < I->c.n;) {
        size_t m = 0; do m += I->c.v[i] != 'h'; while (++i < I->c.n && I->c.v[i] != 'm');
        if (k + m > n) return 0;
        if (m) { if (prolonga(C, I->p.v + k, I->pb.v + k, m)) toca = 1; else memcpy(I->pb.v + k, I->p.v + k, m * sizeof(Pt)); }
        k += m;
    }
    if (!toca) return 0;
    Pt *p = I->p.v; I->p.v = I->pb.v; I->pb.v = p; const size_t cap = I->p.cap; I->p.cap = I->pb.cap; I->pb.cap = cap;
    return 1;
}
static void pieza(Int *I, const Pt *q, int n) {
    if (I->tin) { tinta_pieza(I->tin, q, n); return; }
    double s = 0; Pt t[4]; if (I->L->celda && n == 4 && prolonga(I->L->celda, q, t, 4)) q = t;
    for (int i = 0; i < n; i++) { const Pt a = q[i], b = q[(i + 1) % n]; s += a.x * b.y - b.x * a.y; }
    for (int i = 0; i < n; i++) { if (s >= 0) lado(I, q[i], q[(i + 1) % n]); else lado(I, q[(i + 1) % n], q[i]); }
}
static void pon_caja(Int *I, double x0, double y0, double x1, double y1) {
    Pt t[4]; if (I->L->celda && prolonga(I->L->celda, (Pt[]){{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}, t, 4)) { x0 = dmin(t[0].x, t[2].x); x1 = dmax(t[0].x, t[2].x); y0 = dmin(t[0].y, t[2].y); y1 = dmax(t[0].y, t[2].y); }
    EMPUJA(&I->M->M, I->caj) = (Caja){(float)x0, (float)y0, (float)x1, (float)y1, 1};
}
static void disco(Int *I, Pt c, Mat m, double hw) {
    Pt q[64]; const int n = entero(ceil(M_PI / acos(1 - dmin(0.03 / dmax(hw * escala_de(m), 0.031), 0.9))), 8, 64);
    for (int i = 0; i < n; i++) { const double a = 2 * M_PI * i / n, u = hw * cos(a), v = hw * sin(a); q[i] = (Pt){c.x + m.a * u + m.c * v, c.y + m.b * u + m.d * v}; }
    pieza(I, q, n);
}
static void trazo_linea(Int *I, const Pt *q, size_t n, int cerrado, Mat m, Mat inv, double hw, int fino) {
    const Gs *g = &I->g; Pt un = {0, 0}, uprim = {0, 0}; int hay = 0; Pt pa = q[0];
    #define OFF(ux, uy) (Pt){m.a * (ux) + m.c * (uy), m.b * (ux) + m.d * (uy)}
    if (!cerrado) while (n > 1 && q[n - 1].x == q[n - 2].x && q[n - 1].y == q[n - 2].y) n--;   // el remate del final va en el último lado con largo
    const size_t lados = cerrado ? n : n - 1;
    for (size_t i = 0; i <= lados; i++) {
        Pt b, u; const int ultimo = i == lados;
        if (ultimo) { if (!cerrado || !hay) break; b = pa; u = uprim; }
        else {
            b = q[(i + 1) % n]; const double dx = b.x - pa.x, dy = b.y - pa.y;
            u = (Pt){inv.a * dx + inv.c * dy, inv.b * dx + inv.d * dy}; const double l = hypot(u.x, u.y);
            if (!(l > 0)) continue;
            u.x /= l; u.y /= l;
        }
        if (hay && !fino) {                               // unión entre `un` (el lado anterior) y `u`, en pa
            const double k = un.x * u.y - un.y * u.x, d = un.x * u.x + un.y * u.y;
            if (g->join == 1) { if (fabs(k) > 1e-9 || d < 0) disco(I, pa, m, hw); }
            else if (fabs(k) > 1e-12) {
                const double s = k > 0 ? -1 : 1; const Pt n1 = OFF(-un.y * hw * s, un.x * hw * s), n2 = OFF(-u.y * hw * s, u.x * hw * s);
                Pt t[4] = {pa, {pa.x + n1.x, pa.y + n1.y}, {pa.x + n2.x, pa.y + n2.y}}; int nt = 3;
                if (g->join == 0 && 2 <= g->inglete * g->inglete * (1 + d)) {
                    const double f = hw * s / (1 + d); const Pt e = OFF((-un.y - u.y) * f, (un.x + u.x) * f);
                    t[3] = t[2]; t[2] = (Pt){pa.x + e.x, pa.y + e.y}; nt = 4;
                }
                pieza(I, t, nt);
            }
        }
        if (ultimo) break;
        if (!hay) uprim = u;
        Pt a = pa, z = b; const Pt o = OFF(-u.y * hw, u.x * hw);
        if (!cerrado && g->cap && (g->cap == 2 || fino)) { // tapa cuadrada, o su equivalente en área si es finísimo
            const Pt e = OFF(u.x * hw * (g->cap == 2 ? 1 : M_PI / 4), u.y * hw * (g->cap == 2 ? 1 : M_PI / 4));
            if (!hay) { a.x -= e.x; a.y -= e.y; }
            if (i == lados - 1) { z.x += e.x; z.y += e.y; }
        }
        pieza(I, (Pt[]){{a.x + o.x, a.y + o.y}, {z.x + o.x, z.y + o.y}, {z.x - o.x, z.y - o.y}, {a.x - o.x, a.y - o.y}}, 4);
        if (!cerrado && g->cap == 1 && !fino) { if (!hay) disco(I, pa, m, hw); if (i == lados - 1) disco(I, b, m, hw); }
        hay = 1; un = u; pa = b;
    }
    if (!hay && g->cap == 1) disco(I, pa, m, hw);         // longitud cero: con remate redondo, un punto; si no, nada
}
// Un guion. El de largo cero toma la dirección (dx, dy) de su línea: con remate cuadrado es un cuadrado orientado como ella.
static void un_guion(Int *I, const Pt *q, size_t n, double dx, double dy, Mat m, Mat inv, double hw, int fino) {
    size_t i = 1; while (i < n && q[i].x == q[0].x && q[i].y == q[0].y) i++;
    const double x = inv.a * dx + inv.c * dy, y = inv.b * dx + inv.d * dy, l = hypot(x, y);
    if (i < n || I->g.cap != 2 || !(l > 0)) { trazo_linea(I, q, n, 0, m, inv, hw, fino); return; }
    const double u = hw * x / l, v = hw * y / l; const Pt a = {m.a * u + m.c * v, m.b * u + m.d * v}, b = {m.c * u - m.a * v, m.d * u - m.b * v}, c = q[0];
    pieza(I, (Pt[]){{c.x + a.x + b.x, c.y + a.y + b.y}, {c.x + a.x - b.x, c.y + a.y - b.y}, {c.x - a.x - b.x, c.y - a.y - b.y}, {c.x - a.x + b.x, c.y - a.y + b.y}}, 4);
}
static int dibuja(Int *I, Geo *g, int trazo);
// El marco de un rectángulo recto: cuatro cajas, o una si no le queda hueco.
static void marco_recto(Int *I, const double R[4], double hx, double hy) {
    const double X0 = R[0] - hx, X1 = R[2] + hx, Y0 = R[1] - hy, Y1 = R[3] + hy, x0 = R[0] + hx, x1 = R[2] - hx, y0 = R[1] + hy, y1 = R[3] - hy;
    if (x0 >= x1 || y0 >= y1) pon_caja(I, X0, Y0, X1, Y1);
    else { pon_caja(I, X0, Y0, X1, y0); pon_caja(I, X0, y1, X1, Y1); pon_caja(I, X0, y0, x0, y1); pon_caja(I, x1, y0, X1, y1); }
}
// Un subcamino fino y cerrado a la rejilla. Lo llaman el camino en serie y el atajo de las tajadas: tienen que salir los mismos enteros.
static void cerrado_fino(Int *I, const Pt *q, size_t n, Mat m, Mat inv, double hw, double sx, double sy) {
    if (I->tin->ma && hebra_pon(I->tin->ma, q, n, &I->mk)) return;
    double R[4]; const int recta = (m.b == 0 && m.c == 0) || (m.a == 0 && m.d == 0);
    if (recta && es_caja(q, n, R)) tinta_marco(I->tin, R, hw * (m.b == 0 ? sx : sy), hw * (m.b == 0 ? sy : sx));
    else if (!tinta_cerrado(I->tin, q, n, m, inv, hw) && I->g.cap == 1) disco(I, q[0], m, hw);
}
static int trazo_piezas(Int *I, float *pfactor, int *pfino) {   // del path a I->caj e I->seg, detrás de lo que tengan. 0 si no hay nada que trazar
    Motor *M = I->M; const Gs *g = &I->g; Mat m = g->m, inv; m.e = m.f = 0;
    if (!inversa(m, &inv)) return 0;
    const double esc = escala_de(m), w = g->w > 0 ? g->w : 1 / esc, hw = w / 2;   // grosor 0: el más fino, un píxel
    const double sx = hypot(m.a, m.b), sy = hypot(m.c, m.d); const int recta = (m.b == 0 && m.c == 0) || (m.a == 0 && m.d == 0);
    const int fino = w * dmax(sx, sy) <= 0.75; float factor = 1; int guiones = 0; double P = 0;
    aplana(I, I->c.v, I->c.n, I->p.v);
    if (g->ng) {
        double tinta = 0; for (int i = 0; i < g->ng * (g->ng & 1 ? 2 : 1); i++) { P += g->guion[i % g->ng]; if (!(i & 1)) tinta += g->guion[i % g->ng]; }
        if (!(P > 0)) FALLA("guion de suma cero");
        // Guiones mucho menores que un píxel: el tono es la proporción de tinta (error <= P / (2 px)).
        if (P * dmax(sx, sy) < 0.05) { if (g->cap) FALLA("guiones diminutos con remate"); factor = (float)(tinta / P); }
        else guiones = 1;
    }
    for (size_t k = 0; k < I->s.n; k++) {
        const struct Sub *s = &I->s.v[k]; const Pt *q = I->q.v + s->i; double R[4]; size_t n = s->n;
        if (s->cerrado) while (n > 1 && q[n - 1].x == q[0].x && q[n - 1].y == q[0].y) n--;
        if (I->tin && !guiones && s->cerrado && n > 1) { cerrado_fino(I, q, n, m, inv, hw, sx, sy); continue; }
        if (!guiones && s->cerrado && recta && (fino || (g->join == 0 && g->inglete >= 1.415)) && es_caja(q, n, R)) {
            marco_recto(I, R, hw * (m.b == 0 ? sx : sy), hw * (m.b == 0 ? sy : sx)); continue;
        }
        if (!guiones) { trazo_linea(I, q, n, s->cerrado && n > 1, m, inv, hw, fino); continue; }
        // guion a guion. Si la fase cae justo donde hay un guion de largo cero, ese guion también se dibuja: es un punto
        double f = fmod(g->fase, P * (g->ng & 1 ? 1 : 1)); int e = 0; if (f < 0) f += P;
        while (f > 0 ? f >= g->guion[e % g->ng] : (e & 1) && !(g->guion[e % g->ng] > 0)) { f -= g->guion[e % g->ng]; e++; if (e > 4 * g->ng + 4) { f = 0; break; } }
        double queda = g->guion[e % g->ng] - f; VEC(Pt) t = {0}; const size_t lados = s->cerrado ? n : n - 1; size_t cuantos = 0;
        if (!(e & 1)) EMPUJA(&M->M, t) = q[0];
        for (size_t i = 0; i < lados; i++) {
            const Pt a = q[i], b = q[(i + 1) % n]; const double dx = b.x - a.x, dy = b.y - a.y, l = hypot(inv.a * dx + inv.c * dy, inv.b * dx + inv.d * dy);
            double u = 0;
            while (l - u > queda) {
                u += queda; const Pt c = {a.x + dx * u / l, a.y + dy * u / l};
                if (!(e & 1)) { EMPUJA(&M->M, t) = c; un_guion(I, t.v, t.n, dx, dy, m, inv, hw, fino); t.n = 0; } else { t.n = 0; EMPUJA(&M->M, t) = c; }
                e++; queda = g->guion[e % g->ng];
                if (++cuantos > 2000000) FALLA("demasiados guiones");
            }
            queda -= l - u; if (!(e & 1)) EMPUJA(&M->M, t) = b;
        }
        if (!(e & 1) && t.n > 1) trazo_linea(I, t.v, t.n, 0, m, inv, hw, fino);
    }
    *pfactor = factor; *pfino = fino; return 1;
}
static void trazo_fin(Int *I, float factor, int fino) {   // de las piezas, a la lista
    Motor *M = I->M; const Gs *g = &I->g; (void)M;
    if (I->caj.n && I->seg.n && (g->ca[1] < 1 || factor < 1 || g->modo || g->masc >= 0)) {   // juntos: que no se mezcle dos veces
        for (size_t i = 0; i < I->caj.n; i++) { const Caja c = I->caj.v[i]; pieza(I, (Pt[]){{c.x0, c.y0}, {c.x1, c.y0}, {c.x1, c.y1}, {c.x0, c.y1}}, 4); }
        I->caj.n = 0;
    }
    if (I->caj.n) { Geo G = geo_cajas(I); G.factor = factor; dibuja(I, &G, 1); }
    if (I->seg.n) { Geo G = geo_segs(I, fino ? G_AREA : G_NOCERO); G.factor = factor; dibuja(I, &G, 1); }
}
// ¿Va por la ruta tinta? Depende solo del estado, del tamaño y de cuántos subcaminos hay, para que salga igual con cualquier reparto.
static int con_tinta(const Int *I, size_t subs) {
    const Gs *g = &I->g; Mat inv; if (!(I->M->rutas & R_TINTA) || I->L->celda || !tinta_cabe(I->L, subs) || !inversa(g->m, &inv)) return 0;
    return (g->w > 0 ? g->w : 1 / escala_de(g->m)) * dmax(hypot(g->m.a, g->m.b), hypot(g->m.c, g->m.d)) <= 0.75;   // `fino` en trazo_piezas
}
// Más fino aún: los subcaminos cerrados se suman por su eje. También solo depende del estado, o los cortes entre hilos se notarían.
static int con_hebras(Int *I) { return (I->M->rutas & R_VUELO) && !I->g.ng && hebra_grosor(I->g.m, I->g.w) && hebra_metrica(I->g.m, &I->mk); }
static _Noreturn void desdice(Int *I, const char *t) { I->M->desdice = 1; falla(&I->M->M, t); }
static void *pide0_malla(void *m, size_t n) { return pide0(m, n); }
static void malla_de(Int *I, Memoria *m) { Malla *M = pide(m, sizeof *M); *M = malla_nueva(I->L->w, I->L->h, pide0_malla, &I->M->M); I->pl.ma = M; }
static void tinta_fin(Int *I, const Plano *p, int n, float factor, const Malla *const *ma, int nma) {
    Motor *M = I->M; Geo G; const int r = tinta_acaba(&M->M, p, n, ma, nma, I->g.w * escala_de(I->g.m), I->L->w, I->L->h, &G);
    if (r < 0) FALLA("coordenadas sin sentido");
    if (r) { G.factor = factor; dibuja(I, &G, 1); }
}
static void trazo(Int *I) {
    float f; int fino; size_t subs = 0; I->caj.n = I->seg.n = 0; I->tin = NULL;
    if (I->c.n >= 1u << 15 || I->heb.n) for (size_t i = 0; i < I->c.n; i++) subs += I->c.v[i] == 'm';
    subs += I->nheb; const int tinta = con_tinta(I, subs), hebras = tinta && con_hebras(I); if (I->heb.n && !hebras) desdice(I, "el trazo no era de hebras");
    if (!tinta) { if (trazo_piezas(I, &f, &fino)) trazo_fin(I, f, fino); return; }
    tinta_empieza(&I->M->M, &I->pl, I->L->w, I->L->h); I->tin = &I->pl; if (hebras) { malla_de(I, &I->M->M); EMPUJA(&I->M->M, I->heb) = I->pl.ma; }
    const int hay = trazo_piezas(I, &f, &fino); I->tin = NULL; if (hay) tinta_fin(I, &I->pl, 1, f, I->heb.v, (int)I->heb.n);
    I->heb.n = I->nheb = 0;
}
// ---- a la lista
static int fuera(const Lista *L, const Geo *g) { return g->tipo != G_TODO && (!(g->x1 > 0) || !(g->y1 > 0) || !(g->x0 < (float)L->w) || !(g->y0 < (float)L->h)); }
static int dibuja(Int *I, Geo *g, int t) {
    Lista *L = I->L; Motor *M = I->M;
    if (fuera(L, g)) return 0;
    if (g->tipo != G_TODO && !(isfinite(g->x0) && isfinite(g->y0) && isfinite(g->x1) && isfinite(g->y1))) FALLA("coordenadas sin sentido");
    EMPUJA(&M->M, L->g) = *g;
    Dib d = {.geo = (uint32_t)(L->g.n - 1), .clip = I->g.clip, .pint = -1, .masc = I->g.masc, .alfa = I->g.ca[t], .modo = I->g.modo};
    if (I->g.cs[t] == 9) { if (I->g.patron[t] < 0) FALLA("patrón sin elegir"); d.pint = I->g.patron[t]; }
    memcpy(d.rgb, I->g.rgb[t], 12);
    EMPUJA(&M->M, L->d) = d; L->trabajo += g->n + 1;
    if (L->d.n > 200000000) FALLA("demasiados dibujos");
    return 1;
}
static void recorta(Int *I, int32_t *clip, const Geo *g) {
    Lista *L = I->L; Motor *M = I->M;
    if (g->tipo == G_CAJAS && g->n == 1) { const Caja *c = cajas_de(g); if (c->x0 <= 0 && c->y0 <= 0 && c->x1 >= (float)L->w && c->y1 >= (float)L->h) return; }
    EMPUJA(&M->M, L->c) = (Recorte){*clip, *clip < 0 ? 1 : L->c.v[*clip].prof + 1, 0, *g};
    *clip = (int32_t)L->c.n - 1;
}
void recorta_caja(Motor *M, Lista *L, int32_t *clip, Mat m, const double r[4]) {
    Int I = {.M = M, .L = L}; Pt q[4]; Geo g;
    for (int i = 0; i < 4; i++) { aplica(&m, r[i == 1 || i == 2 ? 2 : 0], r[i > 1 ? 3 : 1], &q[i].x, &q[i].y); EMPUJA(&M->M, I.c) = i ? 'l' : 'm'; EMPUJA(&M->M, I.p) = q[i]; }
    EMPUJA(&M->M, I.c) = 'h';
    if (!relleno(&I, 0, &g)) { g = (Geo){.tipo = G_CAJAS, .factor = 1, .n = 1}; }
    recorta(&I, clip, &g);
}
static Fuente *fuente_de(Int *I, const char *nom) {
    Motor *M = I->M; Fuentes *N = I->nom;
    for (int i = 0; N && i < N->n; i++) if (!strcmp(N->v[i].nom, nom)) return N->v[i].f;
    if (I->suelto) FALLA("fuente sin buscar");
    Fuente *f = fuente(M, I->res, nom);
    if (N && N->n < 32 && strlen(nom) < 64) { strcpy(N->v[N->n].nom, nom); N->v[N->n++].f = f; }
    return f;
}
enum { LETRAS = 1 << 20 };
static uint8_t *letras(Int *I) { return I->let ? I->let : (I->let = pide(&I->M->M, LETRAS)); }   // solo si hay texto: en 16 hilos, estrenarlo siempre cuesta 3 ms
static void punto(Int *I, double x, double y, Pt *p) { aplica(&I->g.m, x, y, &p->x, &p->y); }
static void motas(Int *I, const Mota *q, size_t n) {
    Geo g = {.tipo = G_MOTAS, .factor = 1, .n = n, .v = q}; float *f = n > 64 ? pide(&I->M->M, (n + 63) / 64 * 8) : NULL; int x0 = INT32_MAX, y0 = INT32_MAX, x1 = 0, y1 = 0;
    for (size_t a = 0; a < n; a += 64) {
        int ya = INT32_MAX, yb = 0; for (size_t i = a; i < n && i < a + 64; i++) { x0 = imin(x0, q[i].x); x1 = imax(x1, q[i].x + q[i].w); ya = imin(ya, q[i].y); yb = imax(yb, q[i].y + q[i].h); }
        if (f) { f[a / 64 * 2] = (float)ya; f[a / 64 * 2 + 1] = (float)yb; }
        y0 = imin(y0, ya); y1 = imax(y1, yb);
    }
    g.filas = f; g.x0 = (float)x0; g.y0 = (float)y0; g.x1 = (float)x1; g.y1 = (float)y1; const uint8_t cs = I->g.cs[0]; I->g.cs[0] = 3; dibuja(I, &g, 0); I->g.cs[0] = cs;
}
static void acaba(Int *I, int rel, int tra, int parimpar) {
    if (RARO(I->heb.n) && (rel || !tra || I->recorte)) desdice(I, "el path no era un trazo de hebras");
    Geo g; int hay = -1;
    if (rel && !tra && !I->recorte && !I->L->celda && I->g.cs[0] != 9 && (I->M->rutas & R_VUELO) && I->L->w <= INT16_MAX && I->L->h <= INT16_MAX) {   // lo mismo que hace el cocinero, o el dibujo dependería de los cortes
        Mota *q, m; if (mota_de(I->c.v, I->c.n, I->p.v, I->L->w, I->L->h, &m)) { memcpy(m.rgb, I->g.rgb[0], 12); q = pide(&I->M->M, sizeof m); *q = m; motas(I, q, 1); I->c.n = I->p.n = 0; return; }
    }
    if (rel) { const int ex = prolonga_path(I); hay = relleno(I, parimpar, &g); if (ex) { Pt *p = I->p.v; I->p.v = I->pb.v; I->pb.v = p; const size_t cap = I->p.cap; I->p.cap = I->pb.cap; I->pb.cap = cap; } if (hay) dibuja(I, &g, 0); }
    if (tra) { if (rel && (I->g.ca[1] < 1 || I->g.modo)) falla(&I->M->M, "relleno y trazo transparentes"); trazo(I); }
    if (I->recorte) {
        const int pi = I->recorte == 2;
        if (!(rel && pi == parimpar)) hay = relleno(I, pi, &g);
        if (!hay) g = (Geo){.tipo = G_CAJAS, .factor = 1, .n = 1};
        recorta(I, &I->g.clip, &g); I->recorte = 0;
    }
    I->c.n = I->p.n = 0;
}

// ---- operandos que no son números: se leen aquí, del texto
typedef struct { const uint8_t *p, *fin; } Arg;
static void blancos(Arg *a) { for (;;) { while (a->p < a->fin && es_blanco(*a->p)) a->p++; if (a->p < a->fin && *a->p == '%') { while (a->p < a->fin && *a->p != '\n' && *a->p != '\r') a->p++; } else return; } }
static int hexa(int c) { return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1; }
static void arg_nombre(Motor *M, Arg *a, char b[128]) {
    blancos(a); int n = 0;
    if (a->p >= a->fin || *a->p != '/') FALLA("se esperaba un nombre");
    for (a->p++; a->p < a->fin && !es_blanco(*a->p) && !es_delim(*a->p); a->p++) {
        int c = *a->p;
        if (c == '#' && a->fin - a->p > 2 && hexa(a->p[1]) >= 0 && hexa(a->p[2]) >= 0) { c = hexa(a->p[1]) << 4 | hexa(a->p[2]); a->p += 2; }
        if (n >= 127 || !c) FALLA("nombre raro");
        b[n++] = (char)c;
    }
    b[n] = 0;
}
static double arg_num(Motor *M, Arg *a) { double v; blancos(a); const uint8_t *q = lee_numero(a->p, a->fin, &v); if (!q) FALLA("se esperaba un número"); a->p = q; return v; }
static size_t arg_cadena(Motor *M, Arg *a, uint8_t *b, size_t cap) {
    size_t n = 0; blancos(a);
    #define PON(c) do { if (n >= cap) FALLA("cadena larguísima"); b[n++] = (uint8_t)(c); } while (0)
    if (a->p < a->fin && *a->p == '<') {
        int alto = -1;
        for (a->p++; a->p < a->fin && *a->p != '>'; a->p++) { if (es_blanco(*a->p)) continue; const int h = hexa(*a->p); if (h < 0) FALLA("hexadecimal raro"); if (alto < 0) alto = h; else { PON(alto << 4 | h); alto = -1; } }
        if (alto >= 0) PON(alto << 4);
        a->p++; return n;
    }
    if (a->p >= a->fin || *a->p != '(') FALLA("se esperaba una cadena");
    int d = 1;
    for (a->p++; a->p < a->fin; a->p++) {
        int c = *a->p;
        if (c == '(') d++;
        else if (c == ')') { if (!--d) { a->p++; return n; } }
        else if (c == '\\' && a->p + 1 < a->fin) {
            c = *++a->p;
            if (c >= '0' && c <= '7') { int v = c - '0'; for (int k = 0; k < 2 && a->p + 1 < a->fin && a->p[1] >= '0' && a->p[1] <= '7'; k++) v = v * 8 + (*++a->p - '0'); c = v & 255; }
            else if (c == '\n') continue; else if (c == '\r') { if (a->p + 1 < a->fin && a->p[1] == '\n') a->p++; continue; }
            else c = c == 'n' ? '\n' : c == 'r' ? '\r' : c == 't' ? '\t' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
        }
        PON(c);
    }
    FALLA("cadena sin cerrar");
}
static void escribe(Int *I, const uint8_t *b, size_t n) {
    Motor *M = I->M; Gs *g = &I->g; Fuente *F = g->f;
    if (!F) FALLA("texto sin fuente");
    if (!I->bt) FALLA("texto fuera de BT");
    if (g->tr) FALLA("modo de texto");
    const Mat cm = {g->cuerpo * g->tz, 0, 0, g->cuerpo, 0, g->ts};
    I->caj.n = I->seg.n = 0; I->c.n = I->p.n = 0;
    if ((M->rutas & R_VUELO) && !I->L->celda && g->cs[0] != 9 && I->L->w <= INT16_MAX && I->L->h <= INT16_MAX) {   // lo mismo que hace el cocinero
        const Letra t = {g->tc, g->tw, g->tz, g->ts, 0}; Mota m; int r = letras_de(F, &t, g->cuerpo, &I->tm, &g->m, b, n, I->L->w, I->L->h, &m);
        if (r < 0) { for (size_t i = 0; i < n;) { int k, corto; glifo(M, I->suelto, F, b + i, b + n, &k, &corto); i += (size_t)k; } r = letras_de(F, &t, g->cuerpo, &I->tm, &g->m, b, n, I->L->w, I->L->h, &m); }
        if (r == 1) { if (m.w) { memcpy(m.rgb, g->rgb[0], 12); Mota *q = pide(&M->M, sizeof m); *q = m; motas(I, q, 1); } return; }
    }
    double mx0 = 1e30, my0 = 1e30, mx1 = -1e30, my1 = -1e30, mt = 0;   // si la cadena entera es menor que medio píxel
    for (size_t i = 0; i < n;) {
        int k, corto; Glifo *G = glifo(M, I->suelto, F, b + i, b + n, &k, &corto);
        if (G->n && G->area > 0) {
            const Mat t = por(por(cm, I->tm), g->m); double x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30;
            for (int j = 0; j < 4; j++) { double x, y; aplica(&t, j & 1 ? G->x1 : G->x0, j & 2 ? G->y1 : G->y0, &x, &y); x0 = dmin(x0, x); y0 = dmin(y0, y); x1 = dmax(x1, x); y1 = dmax(y1, y); }
            if (dmax(x1 - x0, y1 - y0) < 1.5) {           // menor que un píxel y pico: su tinta, repartida en su caja
                const double a = G->area * fabs(det(t)), c = dmax((x1 - x0) * (y1 - y0), 1e-30);
                EMPUJA(&M->M, I->caj) = (Caja){(float)x0, (float)y0, (float)x1, (float)y1, (float)dmin(1, a / c)};
                mx0 = dmin(mx0, x0); my0 = dmin(my0, y0); mx1 = dmax(mx1, x1); my1 = dmax(my1, y1); mt += dmin(a, c);
            } else if (x1 > 0 && y1 > 0 && x0 < I->L->w && y0 < I->L->h) {
                for (int j = 0, q = 0; j < G->n; j++) {
                    const int np = G->c[j] == 'c' ? 3 : G->c[j] == 'h' ? 0 : 1;
                    EMPUJA(&M->M, I->c) = G->c[j]; if (G->c[j] == 'm' && j && G->c[j - 1] != 'h') { I->c.v[I->c.n - 1] = 'h'; EMPUJA(&M->M, I->c) = 'm'; }
                    for (int r = 0; r < np; r++, q++) { Pt z; aplica(&t, G->p[q].x, G->p[q].y, &z.x, &z.y); EMPUJA(&M->M, I->p) = z; }
                }
            }
        }
        const double tx = (G->ancho * g->cuerpo + g->tc + (corto && b[i] == 32 ? g->tw : 0)) * g->tz;
        I->tm = por((Mat){1, 0, 0, 1, tx, 0}, I->tm);
        i += (size_t)k;
    }
    if (I->caj.n) {
        if (dmax(mx1 - mx0, my1 - my0) < 0.5) { I->caj.n = 0; const double c = dmax((mx1 - mx0) * (my1 - my0), 1e-30); EMPUJA(&M->M, I->caj) = (Caja){(float)mx0, (float)my0, (float)mx1, (float)my1, (float)dmin(1, mt / c)}; }
        Geo G = geo_cajas(I); dibuja(I, &G, 0);
    }
    if (I->c.n) {
        Geo G; aplana(I, I->c.v, I->c.n, I->p.v); I->seg.n = 0;
        lados(I);
        if (I->seg.n) { G = geo_segs(I, G_NOCERO); dibuja(I, &G, 0); }
        I->c.n = I->p.n = 0;
    }
}

// ---- recursos
static const char *const MODOS[] = {"Normal", "Multiply", "Screen", "Overlay", "Darken", "Lighten", "ColorDodge", "ColorBurn", "HardLight", "SoftLight", "Difference", "Exclusion", "Hue", "Saturation", "Color", "Luminosity"};
static void pon_gs(Int *I, const char *nombre) {
    Motor *M = I->M; fz_context *ctx = M->ctx; Gs *g = &I->g; pdf_obj *d = pdf_dict_gets(ctx, da(M, I->res, "ExtGState"), nombre);
    if (!pdf_is_dict(ctx, d)) FALLA("estado gráfico que no está");
    for (int i = 0, n = pdf_dict_len(ctx, d); i < n; i++) {
        const char *k = pdf_to_name(ctx, pdf_dict_get_key(ctx, d, i)); pdf_obj *v = pdf_dict_get_val(ctx, d, i);
        if (!strcmp(k, "ca")) g->ca[0] = acota01((float)num_de(M, v));
        else if (!strcmp(k, "CA")) g->ca[1] = acota01((float)num_de(M, v));
        else if (!strcmp(k, "BM")) {
            if (pdf_is_array(ctx, v)) { const int n = pdf_array_len(ctx, v); if (n != 1) FALLA("lista de modos de fusión"); v = pdf_array_get(ctx, v, 0); }
            const char *b = pdf_to_name(ctx, v); int m = -1;
            for (int j = 0; j < 16; j++) if (!strcmp(b, MODOS[j])) m = j;
            if (!strcmp(b, "Compatible")) m = 0;
            if (m < 0) FALLA("modo de fusión que no conoce");
            g->modo = (uint8_t)m;
        } else if (!strcmp(k, "SMask")) {
            if (pdf_name_eq(ctx, v, PDF_NAME(None))) { g->masc = -1; continue; }
            pdf_obj *G = da(M, v, "G"), *tr = da(M, v, "TR"), *bc = da(M, v, "BC"); Mascara m = {.grupo = G, .m = g->m};
            if (!pdf_is_stream(ctx, G) || strcmp(pdf_to_name(ctx, da(M, v, "S")), "Luminosity") || (tr && !pdf_name_eq(ctx, tr, PDF_NAME(Identity)))) FALLA("máscara que no conoce");
            if (bc) { const int nc = pdf_array_len(ctx, bc); if (nc != 1 && nc != 3) FALLA("fondo de máscara"); for (int j = 0; j < 3; j++) m.fondo[j] = (float)num_de(M, pdf_array_get(ctx, bc, nc == 1 ? 0 : j)); }
            EMPUJA(&M->M, I->L->m) = m; g->masc = (int32_t)I->L->m.n - 1;
        } else if (!strcmp(k, "OP") || !strcmp(k, "op") || !strcmp(k, "AIS") || !strcmp(k, "TK")) { if (pdf_to_bool(ctx, v) && strcmp(k, "TK")) FALLA("sobreimpresión o AIS"); }
        else if (!strcmp(k, "Type") || !strcmp(k, "OPM") || !strcmp(k, "SA") || !strcmp(k, "SM") || !strcmp(k, "FL") || !strcmp(k, "RI")) {}
        else FALLA("clave de estado gráfico");
    }
}
static void pon_cs(Int *I, int t, const char *n) {
    Motor *M = I->M; Gs *g = &I->g; g->patron[t] = -1; g->rgb[t][0] = g->rgb[t][1] = g->rgb[t][2] = 0;
    g->cs[t] = !strcmp(n, "DeviceRGB") ? 3 : !strcmp(n, "DeviceGray") ? 1 : !strcmp(n, "Pattern") ? 9 : 0;
    if (!g->cs[t]) FALLA("espacio de color");
    if (I->suelto) return;                                // lo de abajo ya se miró antes de repartir
    pdf_obj *cs = da(M, I->res, "ColorSpace");             // un /DefaultRGB cambia lo que significan los de dispositivo
    if (cs && (da(M, cs, "DefaultRGB") || da(M, cs, "DefaultGray"))) FALLA("espacio de color por defecto");
}
static void pon_color(Int *I, int t, const double *v, uint32_t n) {
    Motor *M = I->M; Gs *g = &I->g;
    if (g->cs[t] != n) FALLA("número de componentes");
    for (int k = 0; k < 3; k++) g->rgb[t][k] = acota01((float)v[n == 1 ? 0 : k]);
}
static int32_t pon_pintura(Int *I, Pintura p) { p.nivel = I->L->nivel; EMPUJA(&I->M->M, I->L->p) = p; return (int32_t)I->L->p.n - 1; }
static void pon_patron(Int *I, int t, const char *nombre) {
    Motor *M = I->M; pdf_obj *o = pdf_dict_gets(M->ctx, da(M, I->res, "Pattern"), nombre);
    if (I->g.cs[t] != 9 || !pdf_is_stream(M->ctx, o)) FALLA("patrón que no conoce");
    if (pdf_to_int(M->ctx, da(M, o, "PatternType")) != 1 || pdf_to_int(M->ctx, da(M, o, "PaintType")) != 1) FALLA("patrón que no conoce");
    I->g.patron[t] = pon_pintura(I, (Pintura){.tipo = P_PATRON, .obj = o, .m = por(matriz_de(M, da(M, o, "Matrix")), I->base)});
}
static int solo_normal(Motor *M, pdf_obj *res) {          // ¿ningún estado gráfico de aquí mezcla de otra forma?
    fz_context *ctx = M->ctx; pdf_obj *e = da(M, res, "ExtGState");
    for (int i = 0, n = pdf_dict_len(ctx, e); i < n; i++) { pdf_obj *b = da(M, pdf_dict_get_val(ctx, e, i), "BM"); if (b && !pdf_name_eq(ctx, b, PDF_NAME(Normal))) return 0; }
    return pdf_dict_len(ctx, da(M, res, "XObject")) == 0;
}
static void ejecuta_todo(Int *I);
static void con_objeto(Int *I, const char *nombre) {
    Motor *M = I->M; fz_context *ctx = M->ctx; pdf_obj *o = pdf_dict_gets(ctx, da(M, I->res, "XObject"), nombre);
    if (!pdf_is_stream(ctx, o) || da(M, o, "OC")) FALLA("XObject que no conoce");
    pdf_obj *st = pdf_dict_get(ctx, o, PDF_NAME(Subtype)); Geo todo = {.tipo = G_TODO, .factor = 1};
    if (pdf_name_eq(ctx, st, PDF_NAME(Image))) {
        const int32_t p = pon_pintura(I, (Pintura){.tipo = P_IMAGEN, .obj = o, .m = I->g.m});
        const uint8_t cs = I->g.cs[0]; const int32_t pt = I->g.patron[0]; I->g.cs[0] = 9; I->g.patron[0] = p;
        double x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30;
        for (int j = 0; j < 4; j++) { double x, y; aplica(&I->g.m, j & 1, j >> 1, &x, &y); x0 = dmin(x0, x); y0 = dmin(y0, y); x1 = dmax(x1, x); y1 = dmax(y1, y); }
        todo.tipo = G_CAJAS; todo.n = 1; Caja c = {(float)floor(x0), (float)floor(y0), (float)ceil(x1), (float)ceil(y1), 1}; todo.una = c; caja_de(&todo, c.x0, c.y0, c.x1, c.y1);
        dibuja(I, &todo, 0); I->g.cs[0] = cs; I->g.patron[0] = pt;
        return;
    }
    if (!pdf_name_eq(ctx, st, PDF_NAME(Form))) FALLA("XObject que no conoce");
    pdf_obj *res = da(M, o, "Resources"), *gr = da(M, o, "Group"); if (!res) res = I->res;
    const Mat m = por(matriz_de(M, da(M, o, "Matrix")), I->g.m);
    if (gr && !pdf_name_eq(ctx, da(M, gr, "S"), PDF_NAME(Transparency))) gr = NULL;
    if (gr) {
        if (pdf_to_bool(ctx, da(M, gr, "K"))) FALLA("grupo knockout");
        if (!pdf_to_bool(ctx, da(M, gr, "I")) && !solo_normal(M, res)) FALLA("grupo no aislado con fusión");
        pdf_obj *cs = da(M, gr, "CS"); if (cs && !pdf_name_eq(ctx, cs, PDF_NAME(DeviceRGB))) FALLA("espacio de color del grupo");
        const int32_t p = pon_pintura(I, (Pintura){.tipo = P_GRUPO, .obj = o, .res = res, .m = m, .gs = guarda(M, &I->g, sizeof(Gs))});
        const uint8_t cs0 = I->g.cs[0]; const int32_t pt = I->g.patron[0]; I->g.cs[0] = 9; I->g.patron[0] = p;
        pdf_obj *bb = da(M, o, "BBox"); double r[4], x0 = 1e30, y0 = 1e30, x1 = -1e30, y1 = -1e30;
        for (int i = 0; i < 4; i++) r[i] = num_de(M, pdf_array_get(ctx, bb, i));
        for (int j = 0; j < 4; j++) { double x, y; aplica(&m, r[j & 1 ? 2 : 0], r[j & 2 ? 3 : 1], &x, &y); x0 = dmin(x0, x); y0 = dmin(y0, y); x1 = dmax(x1, x); y1 = dmax(y1, y); }
        todo.tipo = G_CAJAS; todo.n = 1; Caja c = {(float)floor(x0), (float)floor(y0), (float)ceil(x1), (float)ceil(y1), 1}; todo.una = c; caja_de(&todo, c.x0, c.y0, c.x1, c.y1);
        dibuja(I, &todo, 0); I->g.cs[0] = cs0; I->g.patron[0] = pt;
        return;
    }
    if (++M->prof > 28) FALLA("formularios demasiado hondos");
    const Lexico *l = contenido_de(M->fijo ? M->fijo : M, o); M->gasto += (double)l->ops;
    if (M->gasto > 2e8) FALLA("demasiado trabajo");
    // Sin grupo: sus órdenes, aquí mismo y con el estado que hay.
    Int J = *I; memset(&J.heb, 0, sizeof J.heb); J.nheb = 0; J.tin = NULL; J.pl = (Plano){0}; J.res = res; J.base = m; J.g.m = m; memset(&J.pila, 0, sizeof J.pila); memset(&J.c, 0, sizeof J.c); memset(&J.p, 0, sizeof J.p);
    memset(&J.q, 0, sizeof J.q); memset(&J.s, 0, sizeof J.s); memset(&J.seg, 0, sizeof J.seg); memset(&J.caj, 0, sizeof J.caj); J.recorte = J.bt = 0; J.l = l; J.nom = NULL;
    double r[4]; pdf_obj *bb = da(M, o, "BBox"); if (pdf_array_len(ctx, bb) != 4) FALLA("formulario sin caja");
    for (int i = 0; i < 4; i++) r[i] = num_de(M, pdf_array_get(ctx, bb, i));
    recorta_caja(M, J.L, &J.g.clip, m, r);
    ejecuta_todo(&J);
    M->prof--;
}

// Trazos seguidos de longitud cero, en coordenadas de usuario.
static void racha(Int *I, const float *p0, uint32_t n) {
    Motor *M = I->M; Lista *L = I->L; Gs *g = &I->g; Pt a; const Racha R = {p0, n};
    if (g->ng) FALLA("puntos con guiones");
    if (g->cap != 1) return;                              // sin remate redondo: no pinta
    const double esc = escala_de(g->m), r = (g->w > 0 ? g->w : 1 / esc) / 2;
    if (fabs(hypot(g->m.a, g->m.b) - hypot(g->m.c, g->m.d)) > 1e-6 * esc || fabs(g->m.a * g->m.c + g->m.b * g->m.d) > 1e-6 * esc * esc || !(M->rutas & R_PUNTOS)) {
        for (uint32_t k = 0; k < n; k++) { punto(I, p0[2 * k], p0[2 * k + 1], &a); I->seg.n = 0; disco(I, a, g->m, r); if (I->seg.n) { Geo G = geo_segs(I, G_NOCERO); dibuja(I, &G, 1); } }
        return;
    }
    // Si lo último dibujado son puntos con el mismo estado, se añaden: mismo color opaco (Orden.mismo_color).
    if (L->d.n && geo_de(L, &L->d.v[L->d.n - 1])->tipo == G_PUNTOS) {
        Dib *d = &L->d.v[L->d.n - 1]; Geo *G = geo_de(L, d);
        if (d->clip == g->clip && d->masc == g->masc && d->masc < 0 && d->pint < 0 && g->cs[1] != 9 && d->alfa == 1 && g->ca[1] == 1 && !d->modo && !g->modo && G->r == r * esc && !memcmp(G->pm, &g->m, sizeof(Mat)) && !memcmp(d->rgb, g->rgb[1], 12)) {
            if (!(G->n & (G->n - 1))) { Racha *q = pide(&M->M, 2 * G->n * sizeof *q); memcpy(q, G->v, G->n * sizeof *q); G->v = q; }   // el sitio se dobla en cada potencia de dos
            ((Racha *)(uintptr_t)G->v)[G->n++] = R; return;
        }
    }
    Geo G = {.tipo = G_PUNTOS, .factor = 1, .n = 1, .v = guarda(M, &R, sizeof R), .pm = guarda(M, &g->m, sizeof(Mat))}; G.r = r * esc; caja_de(&G, 0, 0, L->w, L->h);
    if (g->ca[1] < 1 || g->modo || g->masc >= 0 || g->cs[1] == 9) {   // con transparencia, cada punto se mezcla: uno a uno
        if (n > 5000000) FALLA("demasiados puntos transparentes");
        for (uint32_t k = 0; k < n; k++) { Racha u = {p0 + 2 * k, 1}; punto(I, u.p[0], u.p[1], &a); G.v = guarda(M, &u, sizeof u); caja_de(&G, a.x - G.r, a.y - G.r, a.x + G.r, a.y + G.r); G.tipo = G_CIRCULO; G.cx = a.x; G.cy = a.y; dibuja(I, &G, 1); }
    } else dibuja(I, &G, 1);
}
// Un punto que el lector no ha visto como tal (partido entre dos tramos, o el primero de un tramo): si no entra en su racha, los dos trozos de
// racha se mezclarían como si se pisaran al azar, y lo macizo dejaría ver el fondo.
static int punto_suelto(Int *I) {
    if (I->c.n != 2 || I->heb.n || I->c.v[0] != 'm' || I->c.v[1] != 'l' || I->p.v[0].x != I->p.v[1].x || I->p.v[0].y != I->p.v[1].y || I->recorte || I->g.ng || I->g.cap != 1) return 0;
    const float x = (float)I->ul.x, y = (float)I->ul.y; if ((double)x != I->ul.x || (double)y != I->ul.y) return 0;
    I->c.n = I->p.n = 0; racha(I, guarda(I->M, (float[]){x, y}, 8), 1); return 1;
}
// ---- el bucle
static const double sin_num[1]; static const float sin_pt[1];   // un tramo sin números apunta aquí: sumar a un puntero nulo no vale, ni siquiera cero
static void ejecuta_(Int *I, Sitio de, Sitio a_) {        // las órdenes desde `de` hasta antes de `a_`
    Motor *M = I->M; const Lexico *l = I->l; char nom[128]; Gs *g = &I->g; int marcas = 0;
    #define PIDE(k) if (o.txt || o.n != (k)) FALLA("operandos")
    for (int it = de.it; it < l->ntr && it <= a_.it; it++) {
        const Tramo *T = &l->tr[it]; const int pri = it == de.it; const double *v = (T->num ? T->num : sin_num) + (pri ? de.iv : 0); const float *pt = (T->pt ? T->pt : sin_pt) + (pri ? de.ip : 0);
        const size_t hasta = it == a_.it ? a_.io : T->no;
        for (size_t io = pri ? de.io : 0; io < hasta; io++) {
            const Orden o = T->o[io]; Pt a; Arg A = {0};
            if (o.txt) A = (Arg){l->t + (size_t)v[0], l->t + (size_t)v[1]};
            switch (o.op) {
            case O_m: PIDE(2); punto(I, v[0], v[1], &a); EMPUJA(&M->M, I->c) = 'm'; EMPUJA(&M->M, I->p) = a; I->a = I->ini = a; break;
            case O_l: PIDE(2); if (!I->c.n) FALLA("path sin empezar"); punto(I, v[0], v[1], &a); EMPUJA(&M->M, I->c) = 'l'; EMPUJA(&M->M, I->p) = a; I->a = a; I->ul = (Pt){v[0], v[1]}; break;
            case O_c: case O_v: case O_y: {
                PIDE(o.op == O_c ? 6 : 4); if (!I->c.n) FALLA("path sin empezar");
                Pt q[3];
                if (o.op == O_c) { punto(I, v[0], v[1], &q[0]); punto(I, v[2], v[3], &q[1]); punto(I, v[4], v[5], &q[2]); }
                else if (o.op == O_v) { q[0] = I->a; punto(I, v[0], v[1], &q[1]); punto(I, v[2], v[3], &q[2]); }
                else { punto(I, v[0], v[1], &q[0]); punto(I, v[2], v[3], &q[1]); q[2] = q[1]; }
                EMPUJA(&M->M, I->c) = 'c'; for (int k = 0; k < 3; k++) EMPUJA(&M->M, I->p) = q[k];
                I->a = q[2]; break;
            }
            case O_h: PIDE(0); if (I->c.n) { EMPUJA(&M->M, I->c) = 'h'; I->a = I->ini; } break;
            case O_re: PIDE(4);
                for (int k = 0; k < 4; k++) { punto(I, v[0] + (k == 1 || k == 2 ? v[2] : 0), v[1] + (k > 1 ? v[3] : 0), &a); if (!k) I->ini = a; EMPUJA(&M->M, I->c) = k ? 'l' : 'm'; EMPUJA(&M->M, I->p) = a; }
                EMPUJA(&M->M, I->c) = 'h'; I->a = I->ini; break;
            case O_HEBRAS: {
                PIDE(1); const Hebras *H = T->he + (size_t)v[0]; if (!vuelo_vale(M->vuelo, I->L, g->m, H->m) || H->ma.mal) desdice(I, "los trozos no empezaban con la matriz supuesta, o no cabían");
                EMPUJA(&M->M, I->heb) = &H->ma; I->nheb += H->subs; break;
            }
            case O_W: I->recorte = 1; break;
            case O_Wx: I->recorte = 2; break;
            case O_n: acaba(I, 0, 0, 0); break;
            case O_f: acaba(I, 1, 0, 0); break;
            case O_fx: acaba(I, 1, 0, 1); break;
            case O_s: if (I->heb.n && I->c.n && I->c.v[I->c.n - 1] != 'h') desdice(I, "no se sabe qué subcamino se cierra"); if (I->c.n) EMPUJA(&M->M, I->c) = 'h'; /* sigue */ __attribute__((fallthrough));
            case O_S: if (o.op == O_s || !punto_suelto(I)) acaba(I, 0, 1, 0); break;
            case O_b: case O_bx: if (I->c.n) EMPUJA(&M->M, I->c) = 'h'; __attribute__((fallthrough));
            case O_B: case O_Bx: acaba(I, 1, 1, o.op == O_bx || o.op == O_Bx); break;
            case O_PUNTOS: { const float *p0 = pt; pt += 2 * (size_t)o.n; if (I->c.n || I->heb.n) FALLA("puntos en medio de un path"); racha(I, p0, o.n); break; }
            case O_MOTAS:
                PIDE(1); {
                    const Rachas *R = T->ra + (size_t)v[0]; Mota *q = T->mo + R->ini;
                    if (I->c.n || I->heb.n || (R->texto && I->bt) || (R->hereda && g->cs[0] == 9) || !vuelo_vale(M->vuelo, I->L, g->m, R->m)) desdice(I, "los trozos no empezaban con la matriz supuesta");
                    if (R->texto && !(R->t.tc == g->tc && R->t.tw == g->tw && R->t.tz == g->tz && R->t.ts == g->ts && R->t.tr == g->tr)) desdice(I, "los trozos no empezaban con el estado de texto supuesto");
                    if (R->hereda) for (size_t k = 0; k < R->n && q[k].pad; k++) memcpy(q[k].rgb, g->rgb[0], 12);   // las primeras; en cuanto se pone un color, ya se sabe
                    if (R->n) motas(I, q, R->n);
                }
                break;
            case O_q: PIDE(0); if (I->pila.n > 100000) FALLA("demasiados q"); EMPUJA(&M->M, I->pila) = *g; break;
            case O_Q: PIDE(0); if (!I->pila.n) FALLA("Q de más"); *g = I->pila.v[--I->pila.n]; break;
            case O_cm: PIDE(6); g->m = por((Mat){v[0], v[1], v[2], v[3], v[4], v[5]}, g->m); break;
            case O_w: PIDE(1); if (v[0] < 0) FALLA("grosor negativo"); g->w = v[0]; break;
            case O_J: PIDE(1); g->cap = entero(v[0], 0, 2); break;
            case O_j: PIDE(1); g->join = entero(v[0], 0, 2); break;
            case O_M: PIDE(1); g->inglete = v[0]; break;
            case O_d: {
                double t[64]; int n = 0; if (!o.txt) FALLA("operandos"); blancos(&A); if (A.p >= A.fin || *A.p++ != '[') FALLA("guion raro");
                for (;;) { blancos(&A); if (A.p < A.fin && *A.p == ']') { A.p++; break; } if (n >= 64) FALLA("guion larguísimo"); t[n] = arg_num(M, &A); if (t[n] < 0) FALLA("guion negativo"); n++; }
                g->fase = arg_num(M, &A); g->ng = n; g->guion = n ? guarda(M, t, (size_t)n * 8) : NULL; double s = 0; for (int k = 0; k < n; k++) s += t[k];
                if (n && s <= 0) g->ng = 0;
                break;
            }
            case O_i: case O_ri: break;
            case O_gs: arg_nombre(M, &A, nom); pon_gs(I, nom); break;
            case O_g: case O_G: PIDE(1); pon_cs(I, o.op == O_G, "DeviceGray"); pon_color(I, o.op == O_G, v, 1); break;
            case O_rg: case O_RG: PIDE(3); g->cs[o.op == O_RG] = 3; g->patron[o.op == O_RG] = -1; pon_color(I, o.op == O_RG, v, 3); break;
            case O_cs: case O_CS: arg_nombre(M, &A, nom); pon_cs(I, o.op == O_CS, nom); break;
            case O_sc: case O_SC: case O_scn: case O_SCN: {
                const int t = o.op == O_SC || o.op == O_SCN;
                if (o.txt) { arg_nombre(M, &A, nom); blancos(&A); if (A.p < A.fin) FALLA("patrón con color"); pon_patron(I, t, nom); } else pon_color(I, t, v, o.n);
                break;
            }
            case O_sh: {
                arg_nombre(M, &A, nom); pdf_obj *s = pdf_dict_gets(M->ctx, da(M, I->res, "Shading"), nom); Geo G = {.tipo = G_TODO, .factor = 1};
                if (!pdf_is_dict(M->ctx, s)) FALLA("sombreado que no está");
                const uint8_t cs = g->cs[0]; const int32_t p = g->patron[0];
                g->cs[0] = 9; g->patron[0] = pon_pintura(I, (Pintura){.tipo = P_SOMBRA, .obj = s, .m = g->m}); dibuja(I, &G, 0); g->cs[0] = cs; g->patron[0] = p;
                break;
            }
            case O_Do: arg_nombre(M, &A, nom); con_objeto(I, nom); break;
            case O_BT: if (I->bt) FALLA("BT dentro de BT"); I->bt = 1; I->tm = I->tlm = IDENTIDAD; break;
            case O_ET: I->bt = 0; break;
            case O_Td: case O_TD: PIDE(2); if (o.op == O_TD) g->tl = -v[1]; I->tm = I->tlm = por((Mat){1, 0, 0, 1, v[0], v[1]}, I->tlm); break;
            case O_Tm: PIDE(6); I->tm = I->tlm = (Mat){v[0], v[1], v[2], v[3], v[4], v[5]}; break;
            case O_Tx: I->tm = I->tlm = por((Mat){1, 0, 0, 1, 0, -g->tl}, I->tlm); break;
            case O_Tf: arg_nombre(M, &A, nom); g->cuerpo = arg_num(M, &A); g->f = fuente_de(I, nom); break;
            case O_Tc: PIDE(1); g->tc = v[0]; break;
            case O_Tw: PIDE(1); g->tw = v[0]; break;
            case O_Tz: PIDE(1); g->tz = v[0] / 100; break;
            case O_TL: PIDE(1); g->tl = v[0]; break;
            case O_Tr: PIDE(1); g->tr = entero(v[0], 0, 7); break;
            case O_Ts: PIDE(1); g->ts = v[0]; break;
            case O_Tq: case O_Tj: {
                uint8_t *const b = letras(I); if (!o.txt) FALLA("operandos");
                if (o.op == O_Tq) I->tm = I->tlm = por((Mat){1, 0, 0, 1, 0, -g->tl}, I->tlm);
                const size_t n = arg_cadena(M, &A, b, LETRAS); escribe(I, b, n); break;
            }
            case O_TJ: {
                uint8_t *const b = letras(I); if (!o.txt) FALLA("operandos"); blancos(&A); if (A.p >= A.fin || *A.p++ != '[') FALLA("TJ raro");
                for (;;) {
                    blancos(&A); if (A.p >= A.fin) FALLA("TJ raro"); if (*A.p == ']') break;
                    if (*A.p == '(' || *A.p == '<') { const size_t n = arg_cadena(M, &A, b, LETRAS); escribe(I, b, n); }
                    else { const double k = arg_num(M, &A); I->tm = por((Mat){1, 0, 0, 1, -k / 1000 * g->cuerpo * g->tz, 0}, I->tm); }
                }
                break;
            }
            case O_BMC: marcas++; break;
            case O_BDC: { marcas++; arg_nombre(M, &A, nom); if (!strcmp(nom, "OC")) FALLA("contenido opcional"); break; }
            case O_EMC: if (marcas) marcas--; break;
            case O_MP: case O_DP: break;
            default: FALLA("operador que dibuja la reserva");
            }
            v += o.n;
            if (o.op == O_PUNTOS) v -= o.n;
        }
    }
}

// ---- contenidos grandes, por trozos
// El estado al empezar un trozo depende de todo lo anterior. Cada hilo RESUME su trozo: cuántos niveles de `q` de fuera cierra
// y qué órdenes de estado sobreviven (las que un `Q` no deshace ni otra pisa). Ejecutar solo esas, en serie y con el intérprete
// de siempre, da el estado exacto de entrada de cada trozo (Trozos.resume_ok y Trozos.nivel). Luego cada hilo interpreta el suyo.
// Lo que un hilo no puede hacer (buscar una fuente, sacar un glifo) hace fallar ese trozo, y ese se repite en el hilo principal.
#include <setjmp.h>
enum { H_w, H_J, H_j, H_M, H_d, H_Tf, H_Tc, H_Tw, H_Tz, H_TL, H_Tr, H_Ts, H_cs, H_CS, H_sc, H_SC, HUECOS };
typedef struct { Sitio h[HUECOS]; uint32_t hay; size_t cm0; } Nivel_;   // de un nivel de la pila: la última orden de cada clase
typedef struct { Sitio ini, fin; int mal, hecho, hilo, firmado; const char *por; size_t quita, nn, ncm, pinta; Nivel_ *n; Sitio *cm; Gs g, *pila; size_t np, d0, d1; const Dib *dv; Sitio path; uint32_t subs; size_t heb; } Trozo;   // sus dibujos: dv[d0..d1); path: dónde empieza el último path; subs: sus comienzos de subcamino en el último tramo
typedef struct { Motor M; Lista L; Int I; jmp_buf salto; } Peon;
typedef struct { Int *I; const Lexico *l; Sitio *corte; Trozo *t; int *pend; Peon *peon; Dib *d; size_t *base; uint32_t *subs; } Faena;   // subs: comienzos de subcamino de cada tramo que cae entero en un trozo
enum { NIVELES = 128, CMS = 1024, HONDO = 1000 };

static int hueco_de(int op) {
    switch (op) {
    case O_w: return H_w; case O_J: return H_J; case O_j: return H_j; case O_M: return H_M; case O_d: return H_d; case O_Tf: return H_Tf;
    case O_Tc: return H_Tc; case O_Tw: return H_Tw; case O_Tz: return H_Tz; case O_TL: case O_TD: return H_TL; case O_Tr: return H_Tr; case O_Ts: return H_Ts;
    case O_cs: case O_g: case O_rg: return H_cs; case O_CS: case O_G: case O_RG: return H_CS;
    case O_sc: case O_scn: return H_sc; case O_SC: case O_SCN: return H_SC;
    }
    return -1;
}
EN_LINEA void sigue(Sitio *s, const Orden *o) { s->io++; s->iv += o->txt ? 2 : o->op == O_PUNTOS ? 0 : o->n; if (o->op == O_PUNTOS) s->ip += 2 * (size_t)o->n; }
static int de_path(int op) { return op == O_m || op == O_l || op == O_c || op == O_v || op == O_y || op == O_h || op == O_re || op == O_HEBRAS; }
static void corta(void *c, int i, int h) {                // el primer sitio del tramo donde no parece haber un path ni un texto a medias
    Faena *F = c; const Tramo *T = &F->l->tr[i]; Sitio s = {i, 0, 0, 0}; (void)h;
    while (s.io < T->no) { const Orden *o = &T->o[s.io]; sigue(&s, o); if (o->op == O_ET || o->op == O_MOTAS || (o->op >= O_n && o->op <= O_bx)) { F->corte[i] = s; return; } }
    F->corte[i].it = -1;
}
static void resume_trozo(void *c, int i, int h) {
    Faena *F = c; Trozo *t = &F->t[i]; (void)h; Nivel_ *n = &t->n[0]; n->hay = 0; n->cm0 = 0; t->nn = 1; size_t heb = 0; Sitio tras = t->ini; t->path = t->ini;
    for (int it = t->ini.it; it < F->l->ntr && it <= t->fin.it; it++) {
        const Tramo *T = &F->l->tr[it]; Sitio s = it == t->ini.it ? t->ini : (Sitio){it, 0, 0, 0}; const size_t hasta = it == t->fin.it ? t->fin.io : T->no; uint32_t subs = 0;
        while (s.io < hasta) {
            const Orden *o = &T->o[s.io]; const Sitio aqui = s; sigue(&s, o);
            const int op = o->op; if (op == O_HEBRAS) heb += T->he[(size_t)T->num[aqui.iv]].subs; if (de_path(op)) { subs += op == O_m || op == O_re; continue; }
            t->path = tras; tras = s; t->heb = heb; heb = 0; const int u = hueco_de(op); t->pinta += op == O_MOTAS || (op >= O_f && op <= O_bx) || op == O_Tj || op == O_TJ;
            if (u >= 0) {
                if ((u == H_sc || u == H_SC) && o->txt) goto mal;                     // un patrón: lo busca MuPDF
                n->h[u] = aqui; n->hay |= 1u << u; if (u == H_cs || u == H_CS) n->hay &= ~(1u << (u + 2));   // elegir espacio quita el color
            } else if (op == O_cm) { if (t->ncm >= CMS) goto mal; t->cm[t->ncm++] = aqui; }
            else if (op == O_q) { if (t->nn >= NIVELES) goto mal; n = &t->n[t->nn++]; n->hay = 0; n->cm0 = t->ncm; }
            else if (op == O_Q) {
                if (t->nn > 1) { t->ncm = n->cm0; t->nn--; n--; }
                else { t->quita++; t->ncm = 0; n->hay = 0; }
            } else if (op == O_W || op == O_Wx || op == O_gs || op == O_Do || op == O_sh || op == O_PUNTOS || op == O_OTRO) goto mal;
        }
        if (it == t->fin.it) t->subs = subs; else if (it > t->ini.it) F->subs[it] = subs;
    }
    return;
mal: t->mal = 1; t->por = t->nn >= NIVELES || t->ncm >= CMS ? "estado demasiado largo" : "orden que no se reparte";
}
static _Noreturn void lanza_peon(void *q, const char *m) { (void)m; longjmp(((Peon *)q)->salto, 1); }
static void faena(Faena *F, Peon *P, Trozo *t, int h) {   // interpreta un trozo entero en la lista de P
    Int *I = &P->I; t->hilo = h; t->d0 = P->L.d.n; I->g = t->g; I->pila.n = 0; I->c.n = I->p.n = I->heb.n = I->nheb = 0; I->recorte = I->bt = 0;
    for (size_t k = 0; k < t->np; k++) EMPUJA(&P->M.M, I->pila) = t->pila[k];
    ejecuta_(I, t->ini, t->fin);
    t->d1 = P->L.d.n; t->dv = P->L.d.v; t->hecho = 1;
    if (t->fin.it < F->l->ntr && (I->c.n || I->heb.n || I->bt || I->recorte)) t->mal = 1;          // el siguiente supuso lo que no era
}
static void en_hilo(void *c, int i, int h) {
    Faena *F = c; Trozo *t = &F->t[F->pend[i]]; Peon *P = &F->peon[h]; P->I.tin = NULL; P->L.d.v = F->d + F->base[F->pend[i]]; P->L.d.n = 0; P->L.d.cap = t->pinta;   // en su sitio de la lista; si no cabe, crece aparte
    const size_t nd = 0, ng = P->L.g.n;
    if (!setjmp(P->salto)) { faena(F, P, t, h); for (size_t k = 0; k < P->L.d.n; k++) P->L.d.v[k].lista = (uint8_t)(h + 1); t->firmado = 1; }   // aún en la caché
    else { P->L.d.n = nd; P->L.g.n = ng; }
}
static void junta(void *c, int i, int h) {
    Faena *F = c; const Trozo *t = &F->t[i]; const size_t n = t->d1 - t->d0, b = F->base[i]; (void)h;
    if (!n) return;
    if (F->d + b != t->dv + t->d0) memcpy(F->d + b, t->dv + t->d0, n * sizeof(Dib));
    if (!t->firmado) for (size_t k = 0; k < n; k++) F->d[b + k].lista = (uint8_t)(t->hilo + 1);
}
// Un path que ocupa varios tramos acaba siendo un trozo él solo, y los demás hilos lo esperarían. Si solo se traza, se parte donde empieza un
// subcamino: las piezas de cada uno no dependen de los otros, y pegadas en orden son las mismas que trazándolo entero.
typedef struct { Sitio a, b; Caja *caj; Seg *seg; size_t ncaj, nseg, icaj, iseg, cupo; float factor; int fino, bien; } Tajada;
typedef struct { Faena *F; const Gs *g; Tajada *t; int n, cierra, tinta, hebras; Caja *caj; Seg *seg; } Largo;
enum { LOTE = 4096 };                                     // órdenes de un lote: sus puntos, aplanados y todo, caben en la L2
static Sitio otro_lote(const Lexico *l, Sitio s, Sitio b) {   // el primer comienzo de subcamino a LOTE órdenes o más de `s`, o `b`
    for (size_t k = 0; s.it < b.it || (s.it == b.it && s.io < b.io);) {
        const Tramo *T = &l->tr[s.it]; const size_t hasta = s.it == b.it ? b.io : T->no;
        for (; s.io < hasta; k++) { const Orden *o = &T->o[s.io]; if (k >= LOTE && (o->op == O_m || o->op == O_re)) return s; sigue(&s, o); }
        if (s.it == b.it) break;
        s = (Sitio){s.it + 1, 0, 0, 0};
    }
    return b;
}
// Rectángulos seguidos, `re` o `m l … h`: a cajas sin pasar por el intérprete ni por los vectores del path, con las mismas cuentas. Devuelve dónde para.
static Sitio rectangulos(Int *I, const Lexico *l, Sitio s, Sitio b, float *factor, int *pfino) {
    const Gs *g = &I->g; Mat m = g->m, inv; m.e = m.f = 0; if (g->ng || I->c.n || I->L->celda || (!I->tin && (m.b != 0 || m.c != 0)) || !inversa(m, &inv)) return s;   // con la rejilla vale cualquier polígono y cualquier matriz
    const double w = g->w > 0 ? g->w : 1 / escala_de(m), hw = w / 2, sx = hypot(m.a, m.b), sy = hypot(m.c, m.d), hx = hw * sx, hy = hw * sy; const int fino = w * dmax(sx, sy) <= 0.75;   // como en trazo_piezas
    if (!fino && !(g->join == 0 && g->inglete >= 1.415)) return s;
    const Tramo *T = &l->tr[s.it]; const size_t hasta = s.it == b.it ? b.io : T->no; const Orden *o = T->o; const double *v = (T->num ? T->num : sin_num) + s.iv; size_t io = s.io; Caja *d = NULL; size_t libres = 0;
    while (io < hasta) {
        Pt q[14]; size_t n, k = io + 1;                   // un subcamino entero, y detrás otro o el final
        if (o[io].op == O_re && o[io].n == 4 && !o[io].txt) { n = 4; for (int j = 0; j < 4; j++) punto(I, v[0] + (j == 1 || j == 2 ? v[2] : 0), v[1] + (j > 1 ? v[3] : 0), &q[j]); v += 4; }
        else if (o[io].op == O_m && o[io].n == 2 && !o[io].txt) {
            punto(I, v[0], v[1], &q[0]); n = 1; const double *u = v + 2;
            for (; k < hasta && n < 14 && o[k].op == O_l && o[k].n == 2 && !o[k].txt; k++, u += 2) punto(I, u[0], u[1], &q[n++]);
            if (k >= hasta || o[k].op != O_h || o[k].n) break;
            k++; v = u;
        } else break;
        if (k < hasta ? o[k].op != O_m && o[k].op != O_re : s.it != b.it) break;
        while (n > 1 && q[n - 1].x == q[0].x && q[n - 1].y == q[0].y) n--;
        if (I->tin) { if (n < 2) break; cerrado_fino(I, q, n, m, inv, hw, sx, sy); s = (Sitio){s.it, k, (size_t)(v - T->num), s.ip}; io = k; *factor = 1; *pfino = fino; continue; }
        double R[4]; if (!es_caja(q, n, R)) break;
        const double X0 = R[0] - hx, X1 = R[2] + hx, Y0 = R[1] - hy, Y1 = R[3] + hy, x0 = R[0] + hx, x1 = R[2] - hx, y0 = R[1] + hy, y1 = R[3] - hy;
        const int una = x0 >= x1 || y0 >= y1;
        if (libres < (una ? 1u : 4u)) { if (d) I->caj.n = (size_t)(d - I->caj.v); HUECO(&I->M->M, I->caj, 4); d = I->caj.v + I->caj.n; libres = I->caj.cap - I->caj.n; }
        #define CAJA_(a, b, c, e) *d++ = (Caja){(float)(a), (float)(b), (float)(c), (float)(e), 1}
        if (una) { CAJA_(X0, Y0, X1, Y1); libres--; }
        else { CAJA_(X0, Y0, X1, y0); CAJA_(X0, y1, X1, Y1); CAJA_(X0, y0, x0, y1); CAJA_(x1, y0, X1, y1); libres -= 4; }
        s = (Sitio){s.it, k, (size_t)(v - T->num), s.ip}; io = k; *factor = 1; *pfino = fino;
    }
    if (d) I->caj.n = (size_t)(d - I->caj.v);
    return s;
}
static int mismo(Sitio a, Sitio b) { return a.it == b.it && a.io == b.io; }
static void taja(void *c, int i, int h) {
    Largo *G = c; Tajada *t = &G->t[i]; Peon *P = &G->F->peon[h]; Int *I = &P->I;
    if (setjmp(P->salto)) { I->tin = NULL; memset(&I->caj, 0, sizeof I->caj); memset(&I->seg, 0, sizeof I->seg); return; }
    I->g = *G->g; I->pila.n = 0; I->c.n = I->p.n = 0; I->recorte = I->bt = 0; I->seg.n = 0; I->caj.n = 0; I->tin = G->tinta ? &I->pl : NULL; I->mk = G->F->peon[hilos_cuantos()].I.mk;
    if (!G->tinta) { I->caj.v = G->caj + t->icaj; I->caj.cap = t->cupo; }   // en su sitio; si no cabe, crece aparte
    for (Sitio a = t->a;;) {
        a = rectangulos(I, G->F->l, a, t->b, &t->factor, &t->fino); if (mismo(a, t->b)) break;   // un `re` ya está cerrado: `s` no le añade nada
        const Sitio b = otro_lote(G->F->l, a, t->b); const int ult = mismo(b, t->b);
        ejecuta_(I, a, b); if (ult && i == G->n - 1 && G->cierra) EMPUJA(&P->M.M, I->c) = 'h';
        if (!trazo_piezas(I, &t->factor, &t->fino)) { I->tin = NULL; return; }
        I->c.n = I->p.n = 0; if (ult) break;
        a = b;
    }
    I->tin = NULL; t->ncaj = I->caj.n; t->nseg = I->seg.n; t->caj = I->caj.v; t->seg = I->seg.v; memset(&I->caj, 0, sizeof I->caj); memset(&I->seg, 0, sizeof I->seg); I->c.n = I->p.n = 0; t->bien = 1;
}
static void pega(void *c, int i, int h) { const Largo *G = c; const Tajada *t = &G->t[i]; (void)h; if (t->ncaj && t->caj != G->caj + t->icaj) memcpy(G->caj + t->icaj, t->caj, t->ncaj * sizeof(Caja)); if (t->nseg) memcpy(G->seg + t->iseg, t->seg, t->nseg * sizeof(Seg)); }
static int faena_larga(Faena *F, Peon *P, Trozo *t, int h) {   // 0: no es de esos, y no ha tocado nada
    const Lexico *l = F->l; Int *I = &P->I; Memoria *m = &P->I.M->M; if (t->fin.it >= l->ntr || t->fin.it - t->ini.it < 3) return 0;
    // El trozo acaba justo detrás de la orden que pinta. El path empieza detrás de la última orden, antes de ella, que no es de path.
    const int ult = l->tr[t->fin.it].o[t->fin.io - 1].op; if (ult != O_S && ult != O_s) return 0;
    Sitio a = t->path; if (a.io >= l->tr[a.it].no) a = (Sitio){a.it + 1, 0, 0, 0};
    if (t->fin.it - a.it < 3) return 0;                   // desde aquí hasta `fin`, todo es de path (resume_trozo)
    Largo G = {.F = F, .g = &I->g, .cierra = ult == O_s}; G.t = pide0(m, (size_t)(t->fin.it - a.it + 1) * sizeof(Tajada)); Sitio de = a; size_t cupo = 0, tot = 0;
    for (size_t k = a.io; k < l->tr[a.it].no; k++) { const int op = l->tr[a.it].o[k].op; cupo += op == O_m || op == O_re; }
    for (int it = a.it + 1; it <= t->fin.it; it++) {
        const Tramo *U = &l->tr[it]; const uint32_t subs = it == t->fin.it ? t->subs : F->subs[it]; if (!subs) continue;
        Sitio q = {it, 0, 0, 0}; while (U->o[q.io].op != O_m && U->o[q.io].op != O_re) sigue(&q, &U->o[q.io]);
        G.t[G.n++] = (Tajada){.a = de, .b = q, .icaj = tot, .cupo = cupo}; tot += cupo; cupo = subs; de = q;
    }
    Sitio fin = t->fin; fin.io--; G.t[G.n++] = (Tajada){.a = de, .b = fin, .icaj = tot, .cupo = cupo}; tot += cupo; if (G.n < 3 && !t->heb) return 0;   // S y s no llevan operandos
    const size_t nd = P->L.d.n, ng = P->L.g.n; t->hilo = h; t->d0 = nd; I->g = t->g; I->pila.n = 0; I->c.n = I->p.n = I->heb.n = I->nheb = 0; I->recorte = I->bt = 0;
    for (size_t k = 0; k < t->np; k++) EMPUJA(m, I->pila) = t->pila[k];
    ejecuta_(I, t->ini, a); int bien = !I->c.n && !I->heb.n && !I->recorte && !I->bt && !I->g.ng;
    if (bien && t->heb && !(con_tinta(I, tot + t->heb) && con_hebras(I))) desdice(I, "el trazo no era de hebras");
    if (bien && con_tinta(I, tot + t->heb)) {
        const int nh = hilos_cuantos(); Plano *p = pide(m, (size_t)nh * sizeof *p); G.tinta = 1; G.hebras = con_hebras(I); I->tin = NULL;
        for (int k = 0; k < nh; k++) { Int *J = &F->peon[k].I; tinta_empieza(m, &J->pl, I->L->w, I->L->h); J->heb.n = J->nheb = 0; if (G.hebras) malla_de(J, m); }
        reparte(G.n, taja, &G); for (int i = 0; i < G.n; i++) bien &= G.t[i].bien;
        if (!bien) { P->L.d.n = nd; P->L.g.n = ng; I->c.n = I->p.n = 0; return 0; }
        for (int k = 0; k < nh; k++) { Int *J = &F->peon[k].I; p[k] = J->pl; for (size_t i = 0; i < J->heb.n; i++) EMPUJA(m, I->heb) = J->heb.v[i]; if (G.hebras) EMPUJA(m, I->heb) = J->pl.ma; J->heb.n = J->nheb = 0; }
        tinta_fin(I, p, nh, G.t[0].factor, I->heb.v, (int)I->heb.n); I->heb.n = 0; t->d1 = P->L.d.n; t->dv = P->L.d.v; t->hecho = 1; cronica("  trazo de %zu subcaminos, en %d tajadas; ya sumados, %zu", tot + t->heb, G.n, t->heb); return 1;
    }
    // Un rectángulo trazado son cuatro cajas, o una si es fino: si todos son como el primero, cada tajada las deja ya en su sitio.
    { float f; int x; Sitio b = a; const Tramo *U = &l->tr[a.it]; do sigue(&b, &U->o[b.io]); while (b.io < U->no && U->o[b.io].op != O_m && U->o[b.io].op != O_re);
      I->caj.n = 0; if (bien && b.io < U->no) rectangulos(I, l, a, b, &f, &x); if (I->caj.n == 4) { tot *= 4; for (int i = 0; i < G.n; i++) { G.t[i].icaj *= 4; G.t[i].cupo *= 4; } } I->caj.n = 0; }
    G.caj = pide_entre(m, tot * sizeof(Caja) + 64);
    if (bien) { reparte(G.n, taja, &G); for (int i = 0; i < G.n; i++) bien &= G.t[i].bien; }
    if (!bien) { P->L.d.n = nd; P->L.g.n = ng; I->c.n = I->p.n = 0; return 0; }
    size_t nc = 0, ns = 0; int cuadra = 1; for (int i = 0; i < G.n; i++) { cuadra &= !G.t[i].ncaj || G.t[i].caj == G.caj + nc; G.t[i].icaj = nc; G.t[i].iseg = ns; nc += G.t[i].ncaj; ns += G.t[i].nseg; }
    if (!cuadra) G.caj = pide_entre(m, nc * sizeof(Caja) + 64);
    G.seg = pide_entre(m, ns * sizeof(Seg) + 64); if (!cuadra || ns) reparte(G.n, pega, &G);
    I->caj.v = G.caj; I->caj.n = I->caj.cap = nc; I->seg.v = G.seg; I->seg.n = I->seg.cap = ns; trazo_fin(I, G.t[0].factor, G.t[0].fino);
    memset(&I->caj, 0, sizeof I->caj); memset(&I->seg, 0, sizeof I->seg); I->c.n = I->p.n = 0;
    t->d1 = P->L.d.n; t->dv = P->L.d.v; t->hecho = 1; cronica("  trazo de %zu cajas y %zu lados, en %d tajadas", nc, ns, G.n);
    return 1;
}
static void vector(Peon *P, size_t n) {                   // sitio de sobra para sus geometrías: crecer copiando estrena el doble de memoria
    if (n > 20000000) return;
    Memoria *m = &P->M.M; P->L.g.v = pide(m, n * sizeof(Geo)); P->L.g.cap = n;
}
static int por_trozos(Int *I) {
    Motor *M = I->M; const Lexico *l = I->l; Lista *L = I->L; const int nh = hilos_cuantos();
    if (!(M->rutas & R_TROZOS) || nh == 1 || l->ntr < 8 || I->bt || I->c.n || I->heb.n || L->najenas) return 0;
    pdf_obj *cs = da(M, I->res, "ColorSpace"); if (cs && (da(M, cs, "DefaultRGB") || da(M, cs, "DefaultGray"))) return 0;
    const double t0 = ahora_s();
    Faena F = {.I = I, .l = l}; Memoria *mm = &M->M; F.corte = pide(mm, (size_t)l->ntr * sizeof(Sitio));
    reparte(l->ntr, corta, &F);
    F.t = pide0(mm, ((size_t)l->ntr + 1) * sizeof(Trozo)); int n = 1;
    for (int i = 1; i < l->ntr; i++) if (F.corte[i].it >= 0) { F.t[n - 1].fin = F.t[n].ini = F.corte[i]; n++; }
    F.t[n - 1].fin = (Sitio){l->ntr, 0, 0, 0};
    if (n < 4) return 0;
    for (int i = 0; i < n; i++) { F.t[i].n = pide(mm, NIVELES * sizeof(Nivel_)); F.t[i].cm = pide(mm, CMS * sizeof(Sitio)); }
    F.subs = pide(mm, (size_t)l->ntr * sizeof *F.subs + 4); reparte(n, resume_trozo, &F);
    // El estado de entrada de cada trozo, y de la pila solo lo que ese trozo va a cerrar.
    Fuentes nom = {0}; Int E = *I; E.nom = &nom; memset(&E.pila, 0, sizeof E.pila); for (size_t k = 0; k < I->pila.n; k++) EMPUJA(mm, E.pila) = I->pila.v[k];
    const int todos = n; const Sitio final = {l->ntr, 0, 0, 0}; Sitio resto = final;   // desde el primero que no se puede repartir, en serie
    for (int i = 0; i < n; i++) if (F.t[i].mal) { cronica("  en serie desde el trozo %d de %d: %s", i, n, F.t[i].por); resto = F.t[i].ini; n = i; }
    if (n < 4) return 0;
    for (int i = 0; i < n; i++) {
        Trozo *t = &F.t[i]; if (t->quita > E.pila.n || t->quita > HONDO) return 0;
        t->g = E.g; t->np = t->quita; t->pila = pide(mm, (t->np + 1) * sizeof(Gs)); if (t->np) memcpy(t->pila, E.pila.v + E.pila.n - t->np, t->np * sizeof(Gs));
        if (t->quita) { E.pila.n -= t->quita; E.g = E.pila.v[E.pila.n]; }
        for (size_t k = 0; k < t->nn; k++) {
            const Nivel_ *q = &t->n[k]; const size_t cm1 = k + 1 < t->nn ? q[1].cm0 : t->ncm;
            if (k) { if (E.pila.n > 100000) return 0; EMPUJA(mm, E.pila) = E.g; }
            for (size_t j = q->cm0; j < cm1; j++) { Sitio b = t->cm[j]; b.io++; ejecuta_(&E, t->cm[j], b); }
            for (int u = 0; u < HUECOS; u++) if (q->hay >> u & 1) { Sitio b = q->h[u]; b.io++; ejecuta_(&E, q->h[u], b); }
        }
    }
    const double t1 = ahora_s(); size_t pintan = 0; for (int i = 0; i < n; i++) pintan += F.t[i].pinta;
    atomic_size_t gastado; atomic_init(&gastado, 0);
    F.peon = pide0(mm, (size_t)(nh + 1) * sizeof(Peon)); F.pend = pide(mm, (size_t)n * sizeof(int)); int np = n, vueltas = 0, bien = 1;
    for (int h = 0; h <= nh; h++) {                       // el último es el hilo principal, con la memoria de la página y sus fallos de verdad
        Peon *P = &F.peon[h]; P->M = *M; P->L = (Lista){.w = L->w, .h = L->h, .nivel = L->nivel, .celda = L->celda}; P->I = *I; memset(&P->I.heb, 0, sizeof P->I.heb); P->I.nheb = 0; P->I.tin = NULL; P->I.pl = (Plano){0}; P->I.nom = &nom; P->I.let = NULL; memset(&P->I.pila, 0, sizeof P->I.pila);
        P->I.M = &P->M; P->I.L = &P->L; P->M.M.lista = NULL; P->M.M.p = P->M.M.fin = NULL; P->M.M.total = 0; P->M.M.paso = 32u << 20;
        if (h < nh) { P->I.suelto = 1; P->M.M.comun = &gastado; P->M.M.lanza = lanza_peon; P->M.M.quien = P; vector(P, pintan / (size_t)nh * 3 + 1024); }
        else P->I.M = M;
    }
    F.pend[0] = 0; int k = 1;                             // primero los que ocupan varios tramos: si no, el último en acabar iría solo
    for (int i = 1; i < n; i++) if (F.t[i].fin.it - F.t[i].ini.it > 2) F.pend[k++] = i;
    for (int i = 1; i < n; i++) if (F.t[i].fin.it - F.t[i].ini.it <= 2) F.pend[k++] = i;
    if (np > 1) {                                         // los paths larguísimos, primero y entre todos
        int q = 1; atomic_store(&gastado, mm->total);
        for (int i = 1; i < np; i++) if (!faena_larga(&F, &F.peon[nh], &F.t[F.pend[i]], nh)) F.pend[q++] = F.pend[i];
        np = q; for (int h = 0; h < nh; h++) hereda(mm, &F.peon[h].M.M);
    }
    F.base = pide(mm, (size_t)n * sizeof(size_t)); size_t cabe = 0; if (pintan > 100000000) FALLA("demasiados dibujos");
    while (np && bien) {                                  // el primero que falta, aquí: deja sacados los glifos que faltaban; los demás, a la vez
        faena(&F, &F.peon[nh], &F.t[F.pend[0]], nh); np--; memmove(F.pend, F.pend + 1, (size_t)np * sizeof(int));
        if (!vueltas) {                                   // con el primero hecho, se sabe dónde caerá cada uno si todos sacan un dibujo por orden de pintar
            size_t b = L->d.n; for (int i = 0; i < n; i++) { F.base[i] = b; b += F.t[i].hecho ? F.t[i].d1 - F.t[i].d0 : F.t[i].pinta; }
            cabe = b + b / 8 + 1024; F.d = pide_entre(mm, cabe * sizeof(Dib));   // sitio para lo que venga en serie: crecer sería copiarlo todo
        }
        if (vueltas++ < 24) { atomic_store(&gastado, mm->total); reparte(np, en_hilo, &F); for (int h = 0; h < nh; h++) hereda(mm, &F.peon[h].M.M); }   // ya, por si aquí falla algo de verdad
        int q = 0; for (int i = 0; i < np; i++) if (!F.t[F.pend[i]].hecho) F.pend[q++] = F.pend[i];
        np = q; for (int i = 0; i < n; i++) bien &= !F.t[i].mal;
    }
    if (!bien) { cronica("  interpretar en serie: un trozo no acaba donde se suponía"); return 0; }
    const double t2 = ahora_s(); 
    size_t tot = L->d.n; int cuadra = F.d != NULL; for (int i = 0; i < n; i++) { cuadra &= F.base[i] == tot; F.base[i] = tot; tot += F.t[i].d1 - F.t[i].d0; }
    if (tot > 200000000) FALLA("demasiados dibujos");
    if (!cuadra) { cabe = tot + tot / 8 + 1024; F.d = pide_entre(mm, cabe * sizeof(Dib)); }   // alguno sacó más o menos: a otra lista
    if (L->d.n) memcpy(F.d, L->d.v, L->d.n * sizeof(Dib));
    reparte(n, junta, &F);
    L->d.v = F.d; L->d.n = tot; L->d.cap = cabe; L->najenas = nh + 1;
    for (int h = 0; h <= nh; h++) { L->trabajo += F.peon[h].L.trabajo; L->ajenas[h] = F.peon[h].L.g.v; }
    if (n < todos) { E.L = L; ejecuta_(&E, resto, final); }
    cronica("  interpretar en %d trozos: estado %.1f, trozos %.1f (%d vueltas), juntar y resto %.1f ms", n, (t1 - t0) * 1e3, (t2 - t1) * 1e3, vueltas, (ahora_s() - t2) * 1e3);
    return 1;
}
static void ejecuta_todo(Int *I) {
    if (por_trozos(I)) return;
    Fuentes nom = {0}; I->nom = &nom;
    ejecuta_(I, (Sitio){0, 0, 0, 0}, (Sitio){I->l->ntr, 0, 0, 0});
}
void motor_suelta(Motor *M) {
    for (size_t i = 0; i < M->objs.n; i++) pdf_drop_obj(M->ctx, M->objs.v[i]);
    for (size_t i = 0; i < M->leidos.n; i++) { suelta_lexico(&M->leidos.v[i].l); if (M->leidos.v[i].suelta) inflar_suelta(M->leidos.v[i].suelta, M->leidos.v[i].ns); }
    for (size_t i = 0; i < M->bytes.n; i++) if (M->bytes.v[i].suelta) inflar_suelta(M->bytes.v[i].suelta, M->bytes.v[i].ns);
    for (size_t i = 0; i < M->bufs.n; i++) fz_drop_buffer(M->ctx, M->bufs.v[i]);
    for (size_t i = 0; i < M->fuentes.n; i++) pdf_drop_font(M->ctx, M->fuentes.v[i]->f);
    suelta_todo(&M->M);
}
uint64_t clave_gs(const void *v) {
    const Gs *g = v; uint64_t h = 1469598103934665603u; if (!g) return 0;
    #define SUMA(p, n) for (size_t i = 0; i < (n); i++) h = (h ^ ((const uint8_t *)(p))[i]) * 1099511628211u
    const double d[] = {g->w, g->fase, g->inglete, g->cuerpo, g->tc, g->tw, g->tz, g->tl, g->ts}; const int k[] = {g->ng, g->cap, g->join, g->tr, g->cs[0], g->cs[1]};
    SUMA(d, sizeof d); SUMA(k, sizeof k); SUMA(g->rgb, sizeof g->rgb); if (g->ng) SUMA(g->guion, (size_t)g->ng * 8); SUMA(&g->f, sizeof g->f);
    return h;
}
void interpreta(Motor *M, Lista *L, const Lexico *l, pdf_obj *res, Mat m, const void *gs, int32_t clip) {
    Int I = {.M = M, .L = L, .res = res, .base = m, .l = l};
    I.g = (Gs){.m = m, .patron = {-1, -1}, .cs = {1, 1}, .w = 1, .inglete = 10, .ca = {1, 1}, .masc = -1, .clip = -1, .tz = 1};
    if (gs) { I.g = *(const Gs *)gs; I.g.m = m; I.g.patron[0] = I.g.patron[1] = I.g.masc = -1; I.g.ca[0] = I.g.ca[1] = 1; I.g.modo = 0; }   // un grupo empieza opaco, Normal y sin máscara
    I.g.clip = clip;
    M->gasto += (double)l->ops;
    ejecuta_todo(&I);
}
