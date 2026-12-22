/* GENERADO por lean/Emisor.lean a partir de Oclusion: no tocar. */
#ifndef NUCLEO_H
#define NUCLEO_H
#include <stddef.h>
#include <stdint.h>
typedef struct { int32_t x0, y0, x1, y1; } Rect;
typedef struct { Rect r; uint32_t color; uint8_t opaco; } Op;
typedef void (*Relleno)(void *ctx, Rect r, const Op *o);

static inline int cubre(Rect t, const Op *o) { return (o->opaco && (((o->r.x0 <= t.x0) && (o->r.y0 <= t.y0)) && ((t.x1 <= o->r.x1) && (t.y1 <= o->r.y1)))); }
static inline int toca(Rect t, const Op *o) { return (((o->r.x0 < t.x1) && (t.x0 < o->r.x1)) && ((o->r.y0 < t.y1) && (t.y0 < o->r.y1))); }
static inline Rect recorta(Rect t, const Op *o) {
  return (Rect){ (o->r.x0 < t.x0 ? t.x0 : o->r.x0), (o->r.y0 < t.y0 ? t.y0 : o->r.y0),
                 (o->r.x1 < t.x1 ? o->r.x1 : t.x1), (o->r.y1 < t.y1 ? o->r.y1 : t.y1) };
}

/* inicio(): última operación opaca que tapa la tesela, o 0 */
static inline size_t inicio(Rect t, const Op *ops, size_t n) {
  while (n > 0) { n--; if (cubre(t, &ops[n])) return n; }
  return 0;
}

/* rapido(): dibuja una tesela */
static inline void tesela(Rect t, const Op *ops, size_t n, Relleno f, void *ctx) {
  for (size_t i = inicio(t, ops, n); i < n; i++)
    if (toca(t, &ops[i])) f(ctx, recorta(t, &ops[i]), &ops[i]);
}
#endif
