// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Ruta `agujas`: un relleno con cientos de miles de aristas largas y piezas mucho más finas que un píxel. En vez de ordenar los
// cruces de cada línea se cuentan: COL columnas por píxel y LIN líneas por fila, sumando vueltas. No es un estimador.
#include "../../motor/motor.h"
enum { NL = 16, GRUPO = 32, TROZO = 8192, COLMAX = 256 };   // NL líneas a la vez; GRUPO tandas de esas por tarea
typedef struct { float x, m; int16_t a, b; int32_t d; } Arista;   // líneas [a, b) de la tanda; x en columnas en la línea 0
typedef struct { float x, m; } Entera;                    // cruza las NL líneas: es lo normal, y ocupa la mitad
typedef struct { int16_t *dif; Entera *e[2], *ord; Arista *ar; uint32_t *de; } Taller;
typedef struct { const Seg *s; size_t n; int x0, y0, w, h; float *cob; Taller *t; } Obra;
// Con cientos de cruces por píxel bastan 4 líneas por fila; con pocos hacen falta 16, y salen baratas (medidas/agujas.md).
#define LIN 4
#define COL 256
#define NOMBRE(f) f##_4
#include "cuenta.h"
#define LIN 16
#define COL 64
#define NOMBRE(f) f##_16
#include "cuenta.h"
int ruta_agujas(Motor *M, const Geo *g, int w, int h, float *cob, int x0, int y0, int cw, int ch) {
    (void)w; (void)h; const Seg *s = g->v; double alto = 0; if (g->n > 30000000) return 0;
    for (size_t i = 0; i < g->n; i += 16) alto += fabsf(s[i].y1 - s[i].y0);
    if (alto * 16 / (double)g->n < 8) return 0;           // aristas cortas: el camino normal es exacto y no sale más caro
    // Las cuentas son de 16 bits y vuelven al pasarse, pero la suma de vueltas también: solo importa que |vueltas| < 32768 en cada columna,
    // y en complemento a dos la suma final es la buena aunque una casilla se desborde por el camino. `vu` es de 32: se comprueba el total.
    Obra o = {s, g->n, x0, y0, cw, ch, cob, NULL}; const int nh = hilos_cuantos(); o.t = pide(&M->M, (size_t)nh * sizeof *o.t);
    for (int i = 0; i < nh; i++) o.t[i] = (Taller){pide0(&M->M, ((size_t)cw * COLMAX + 64) * 2 * NL), {pide(&M->M, g->n * 8 + 64), pide(&M->M, g->n * 8 + 64)}, pide(&M->M, g->n * 8 + 64), pide(&M->M, g->n * sizeof(Arista) + 64), pide(&M->M, (g->n + (size_t)cw + 64) * 4)};
    const double cruces = alto * 16 / ((double)cw * ch); const int lin = cruces >= 64 ? 4 : 16, t = GRUPO * NL / lin;
    reparte((ch + t - 1) / t, lin == 4 ? banda_4 : banda_16, &o); cronica("agujas: %zu aristas, %.0f cruces por píxel, %d líneas", g->n, cruces, lin);
    return 1;
}
