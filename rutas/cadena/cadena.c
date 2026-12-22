// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `cadena`: árbol de páginas en el que cada nodo es una página y el nodo siguiente. En vez de bajar nivel a nivel, se leen a la
// vez todos los flujos de objetos, se comprueba cada nodo contra su hijo y la página k sale de una tabla de /Count (Cadena.directo).
#include "../../motor/motor.h"
#include "../../motor/inflar.h"
#include "../../gen/cadena.h"

enum { TIENE_NODO = 1, ES_PAGINA = 2, H0 = 16 };          // H0 << i: define el atributo heredable i
static const char *const HEREDA[4] = {"MediaBox", "CropBox", "Rotate", "Resources"};
typedef struct { int32_t pag, sig, count; uint8_t marca; } Nodo1;
typedef struct { const uint8_t *z; size_t nz; int num, n, primero; } Flujo;
typedef struct { Flujo *f; const int32_t *en; Nodo1 *t; int nx, total; _Atomic int32_t *por_count; atomic_int mal; uint8_t **bf; size_t *cap; } Obra;

static const uint8_t *salta(const uint8_t *p, const uint8_t *fin) { for (;;) { while (p < fin && es_blanco(*p)) p++; if (p < fin && *p == '%') { while (p < fin && *p != '\n' && *p != '\r') p++; } else return p; } }
static const uint8_t *entero_de(const uint8_t *p, const uint8_t *fin, int64_t *v) { p = salta(p, fin); int64_t r = 0; const uint8_t *q = p; while (q < fin && (uint8_t)(*q - '0') < 10 && r < 100000000000) r = r * 10 + (*q++ - '0'); *v = r; return q > p && (q == fin || es_blanco(*q) || es_delim(*q)) ? q : NULL; }
// Salta un valor cualquiera. NULL si no lo entiende.
static const uint8_t *valor(const uint8_t *p, const uint8_t *fin) {
    int d = 0;
    do {
        p = salta(p, fin); if (p >= fin) return NULL;
        if (*p == '(') { int k = 0; for (; p < fin; p++) { if (*p == '\\') p++; else if (*p == '(') k++; else if (*p == ')' && !--k) break; } if (p >= fin) return NULL; p++; }
        else if (*p == '[') { d++; p++; } else if (*p == ']') { d--; p++; }
        else if (*p == '<' && p + 1 < fin && p[1] == '<') { d++; p += 2; } else if (*p == '>' && p + 1 < fin && p[1] == '>') { d--; p += 2; }
        else if (*p == '<') { while (p < fin && *p != '>') p++; if (p >= fin) return NULL; p++; }
        else if (*p == '/') { p++; while (p < fin && !es_blanco(*p) && !es_delim(*p)) p++; }
        else if (es_delim(*p)) return NULL;
        else while (p < fin && !es_blanco(*p) && !es_delim(*p)) p++;
        if (d < 0) return NULL;
    } while (d);
    return p;
}
// Una referencia `n g R`. NULL si no lo es.
static const uint8_t *refer(const uint8_t *p, const uint8_t *fin, int64_t *n) { int64_t g; if (!(p = entero_de(p, fin, n)) || !(p = entero_de(p, fin, &g))) return NULL; p = salta(p, fin); return p < fin && *p == 'R' ? p + 1 : NULL; }

static int objeto(const uint8_t *p, const uint8_t *fin, Nodo1 *N) {   // 0: es un nodo del árbol y no tiene la forma esperada
    p = salta(p, fin); if (fin - p < 4 || p[0] != '<' || p[1] != '<') return 1;
    p += 2; int tipo = 0, kids = 0; int64_t a = 0, b = 0, c = -1; uint8_t marca = 0;
    for (;;) {
        p = salta(p, fin); if (p >= fin || *p != '/') break;
        const uint8_t *k = ++p; while (p < fin && !es_blanco(*p) && !es_delim(*p)) p++;
        const size_t l = (size_t)(p - k); const uint8_t *v = salta(p, fin);
        #define ES(s) (l == sizeof s - 1 && !memcmp(k, s, sizeof s - 1))
        if (ES("Type")) { if (fin - v > 6 && !memcmp(v, "/Pages", 6) && (es_blanco(v[6]) || es_delim(v[6]))) tipo = 2; else if (fin - v > 5 && !memcmp(v, "/Page", 5) && (es_blanco(v[5]) || es_delim(v[5]))) tipo = 1; else return 1; }
        else if (ES("Kids")) { const uint8_t *q = v < fin && *v == '[' ? refer(v + 1, fin, &a) : NULL; if (q) { kids = 1; q = salta(q, fin); if (q < fin && *q != ']') { q = refer(q, fin, &b); if (q) { kids = 2; q = salta(q, fin); } } if (!q || q >= fin || *q != ']') kids = 0; } }
        else if (ES("Count")) { if (!entero_de(v, fin, &c)) c = -1; }
        else for (int i = 0; i < 4; i++) if (l == strlen(HEREDA[i]) && !memcmp(k, HEREDA[i], l)) marca |= (uint8_t)(H0 << i);
        if (memchr(k, '#', l)) return 0;                  // nombre escrito con códigos: que lo mire otro
        const uint8_t *q = refer(v, fin, &(int64_t){0}); if (!q) q = valor(v, fin); if (!q) return !tipo && !kids; p = q;
    }
    if (tipo == 1) { N->marca = marca | ES_PAGINA; return 1; }
    if (tipo != 2) return !kids;
    if (!kids || c < 1 || c > INT32_MAX || a > INT32_MAX || b > INT32_MAX) return 0;
    *N = (Nodo1){(int32_t)a, kids == 2 ? (int32_t)b : 0, (int32_t)c, marca | TIENE_NODO};
    return 1;
}
static void lee(void *v, int i, int hilo) {
    Obra *o = v; const Flujo *f = &o->f[i]; int64_t n; if (atomic_load_explicit(&o->mal, memory_order_relaxed)) return;
    for (;;) {
        n = o->bf[hilo] ? inflar_serie(f->z, f->nz, o->bf[hilo], o->cap[hilo]) : -1; if (n >= 0) break;
        const size_t c = o->cap[hilo] ? o->cap[hilo] * 4 : (size_t)1 << 20; free(o->bf[hilo]); o->bf[hilo] = c > (size_t)1 << 28 ? NULL : malloc(c); o->cap[hilo] = o->bf[hilo] ? c : 0;
        if (!o->bf[hilo]) { atomic_store(&o->mal, 1); return; }
    }
    const uint8_t *b = o->bf[hilo], *fin = b + n, *p = b; if (f->primero > n) { atomic_store(&o->mal, 1); return; }
    int64_t num, pos, sn, sp; if (f->n < 1 || !(p = entero_de(p, b + f->primero, &num)) || !(p = entero_de(p, b + f->primero, &pos))) { atomic_store(&o->mal, 1); return; }
    for (int k = 0; k < f->n; k++) {
        const int hay = k + 1 < f->n; if (hay && (!(p = entero_de(p, b + f->primero, &sn)) || !(p = entero_de(p, b + f->primero, &sp)))) { atomic_store(&o->mal, 1); return; }
        const int64_t e = hay && sp > pos ? f->primero + sp : n, a = f->primero + pos;
        if (num > 0 && num < o->nx && o->en[num] == f->num && a < e && e <= n && !objeto(b + a, fin < b + e ? fin : b + e, &o->t[num])) { atomic_store(&o->mal, 1); return; }
        if (hay) { num = sn; pos = sp; }
    }
}
enum { PASO = 4096 };
static void comprueba(void *v, int i, int hilo) {         // Cadena.Local y Cadena.Unico, nodo a nodo y sin orden
    Obra *o = v; (void)hilo;
    for (int k = i * PASO; k < imin(o->nx, (i + 1) * PASO); k++) {
        const Nodo1 *n = &o->t[k]; if (!(n->marca & TIENE_NODO)) continue;
        const int hijo = n->sig > 0 && n->sig < o->nx && (o->t[n->sig].marca & TIENE_NODO); int bien = n->pag > 0 && n->pag < o->nx && (o->t[n->pag].marca & ES_PAGINA) && (!n->sig || hijo);
        bien = bien && n->count <= o->total && cadena_local(n->sig != 0, n->count, hijo ? o->t[n->sig].count : 0) && !atomic_exchange_explicit(&o->por_count[n->count], k, memory_order_relaxed);
        if (!bien) { atomic_store(&o->mal, 1); return; }
    }
}
int ruta_cadena(Motor *M, int pagina, pdf_obj **pag, pdf_obj *hereda[4]) {
    fz_context *ctx = M->ctx; pdf_obj *raiz = pdf_dict_gets(ctx, pdf_dict_gets(ctx, pdf_trailer(ctx, M->doc), "Root"), "Pages"), *x = raiz; const int total = pdf_to_int(ctx, pdf_dict_gets(ctx, raiz, "Count")), nr = pdf_to_num(ctx, raiz);
    if (!nr || total < 1000 || M->doc->crypt || !M->fich) return 0;
    for (int i = 0; i < 12; i++) { pdf_obj *k = pdf_dict_gets(ctx, x, "Kids"); if (pdf_array_len(ctx, k) != 2 || pdf_to_int(ctx, pdf_dict_gets(ctx, x, "Count")) != total - i) return 0; x = pdf_array_get(ctx, k, 1); }   // ¿tiene pinta?
    const int nx = pdf_xref_len(ctx, M->doc); const double t0 = ahora_s(); if (nx > 1 << 28) return 0;
    Obra o = {.nx = nx, .total = total}; int32_t *en = pide0(&M->M, (size_t)nx * 4 + 4); uint8_t *visto = pide0(&M->M, (size_t)nx + 1); VEC(Flujo) f = {0}; o.en = en;
    for (int i = 1; i < nx; i++) { const pdf_xref_entry *e = pdf_get_xref_entry_no_null(ctx, M->doc, i); if (e->type == 'o' && e->ofs > 0 && e->ofs < nx) { en[i] = (int32_t)e->ofs; if (!visto[e->ofs]) { visto[e->ofs] = 1; EMPUJA(&M->M, f) = (Flujo){.num = (int)e->ofs}; } } }
    for (size_t i = 0; i < f.n; i++) {
        pdf_obj *s = pdf_load_object(ctx, M->doc, f.v[i].num); int bien = 0; EMPUJA(&M->M, M->objs) = s;
        pdf_obj *r = pdf_new_indirect(ctx, M->doc, f.v[i].num, 0); EMPUJA(&M->M, M->objs) = r;
        bien = flujo_crudo(M, r, &f.v[i].z, &f.v[i].nz); f.v[i].n = pdf_to_int(ctx, pdf_dict_gets(ctx, s, "N")); f.v[i].primero = pdf_to_int(ctx, pdf_dict_gets(ctx, s, "First")); if (!bien || f.v[i].primero < 0) return 0;
    }
    const double t1 = ahora_s(); const int nh = hilos_cuantos(); o.f = f.v; o.t = pide0(&M->M, (size_t)nx * sizeof(Nodo1) + 64); o.bf = pide0(&M->M, (size_t)nh * 8); o.cap = pide0(&M->M, (size_t)nh * 8);
    int32_t *pc = pide0(&M->M, ((size_t)total + 1) * 4); o.por_count = (_Atomic int32_t *)pc;
    reparte((int)f.n, lee, &o); for (int i = 0; i < nh; i++) free(o.bf[i]);
    const double t2 = ahora_s();
    if (!atomic_load(&o.mal)) reparte((nx + PASO - 1) / PASO, comprueba, &o);
    if (atomic_load(&o.mal) || nr >= nx || o.t[nr].count != total) { cronica("cadena: no se cumple la condición; se baja nivel a nivel"); return 0; }
    const int c = total - pagina, n = pc[c]; if (pagina < 0 || c < 1 || !n) return 0;
    pdf_obj *p = pdf_new_indirect(ctx, M->doc, o.t[n].pag, 0); EMPUJA(&M->M, M->objs) = p; if (!pdf_name_eq(ctx, pdf_dict_gets(ctx, p, "Type"), PDF_NAME(Page))) return 0;
    for (int i = 0; i < 4; i++) {                         // lo heredado: el nodo más cercano por encima que lo defina
        hereda[i] = pdf_dict_gets(ctx, p, HEREDA[i]); if (hereda[i]) continue;
        for (int k = c; k <= total; k++) if (pc[k] && (o.t[pc[k]].marca & (H0 << i))) { pdf_obj *d = pdf_new_indirect(ctx, M->doc, pc[k], 0); EMPUJA(&M->M, M->objs) = d; hereda[i] = pdf_dict_gets(ctx, d, HEREDA[i]); break; }
    }
    *pag = p; cronica("cadena: %d niveles, %zu flujos; preparar %.1f, leer %.1f, comprobar %.1f ms", total, f.n, (t1 - t0) * 1e3, (t2 - t1) * 1e3, (ahora_s() - t2) * 1e3);
    return 1;
}
