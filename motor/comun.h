// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Lo que comparten todos los módulos: tipos, memoria por página, reparto de trabajo y tiempo.
#pragma once
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#define RARO(c) __builtin_expect(!!(c), 0)
#define EN_LINEA static inline __attribute__((always_inline))
#define LINEA_CACHE 128                                   // Apple Silicon: 128 bytes, no 64

EN_LINEA double dmin(double a, double b) { return a < b ? a : b; }
EN_LINEA double dmax(double a, double b) { return a > b ? a : b; }
EN_LINEA float fmin2(float a, float b) { return a < b ? a : b; }
EN_LINEA float fmax2(float a, float b) { return a > b ? a : b; }
EN_LINEA int imin(int a, int b) { return a < b ? a : b; }
EN_LINEA int imax(int a, int b) { return a > b ? a : b; }
EN_LINEA float acota01(float v) { return v > 0 ? (v < 1 ? v : 1) : 0; }   // NaN -> 0
EN_LINEA int entero(double v, int lo, int hi) { return v > lo ? (v < hi ? (int)v : hi) : lo; }   // NaN -> lo

// ---- matrices de PDF: (x, y) -> (a x + c y + e, b x + d y + f)
typedef struct { double a, b, c, d, e, f; } Mat;
#define IDENTIDAD ((Mat){1, 0, 0, 1, 0, 0})
EN_LINEA Mat por(Mat p, Mat q) {                          // primero p, después q
    return (Mat){p.a * q.a + p.b * q.c, p.a * q.b + p.b * q.d, p.c * q.a + p.d * q.c, p.c * q.b + p.d * q.d,
                 p.e * q.a + p.f * q.c + q.e, p.e * q.b + p.f * q.d + q.f};
}
EN_LINEA double det(Mat m) { return m.a * m.d - m.b * m.c; }
EN_LINEA int inversa(Mat m, Mat *r) {
    const double k = det(m);
    if (!(fabs(k) > 0) || !isfinite(1 / k)) return 0;
    *r = (Mat){m.d / k, -m.b / k, -m.c / k, m.a / k, (m.c * m.f - m.d * m.e) / k, (m.b * m.e - m.a * m.f) / k};
    return 1;
}
EN_LINEA void aplica(const Mat *m, double x, double y, double *u, double *v) {
    *u = m->a * x + m->c * y + m->e; *v = m->b * x + m->d * y + m->f;
}
EN_LINEA double escala_de(Mat m) { return sqrt(fabs(det(m))); }

// ---- memoria de una página: se pide a trozos y se suelta toda junta
typedef struct Bloque Bloque;
typedef struct { Bloque *lista; char *p, *fin; size_t total, tope, paso; atomic_size_t *comun; void (*lanza)(void *, const char *); void *quien; } Memoria;   // `lanza` no vuelve; paso: cuánto se pide al núcleo cada vez (0: 4 MB); comun: lo que llevan entre varios, que tampoco pasa del tope
void *pide(Memoria *m, size_t n);                         // alineada a 64, sin poner a cero; si no hay, falla()
void *pide0(Memoria *m, size_t n);
void *pide_entre(Memoria *m, size_t n);                   // para que la escriban varios hilos a la vez
void estrena_entre(void *p, size_t n);                    // la primera escritura de cada página grande, un hilo por página; borra: solo memoria nueva
void suelta_todo(Memoria *m);
void devuelve(void *p, size_t n);                         // munmap; lo muy grande, entre todos los hilos
void hereda(Memoria *m, Memoria *de);                    // todo lo de `de` pasa a soltarse con `m`
_Noreturn void falla(Memoria *m, const char *motivo);     // abandona el motor propio: sigue el de reserva

// Vector que crece. Solo desde el hilo principal.
#define VEC(...) struct { __VA_ARGS__ *v; size_t n, cap; }
#define EMPUJA(M, V) (*((V).n < (V).cap ? &(V).v[(V).n++] : (crece_vec((M), (void **)&(V).v, &(V).cap, (V).n, sizeof *(V).v), &(V).v[(V).n++])))
void crece_vec(Memoria *m, void **v, size_t *cap, size_t n, size_t tam);
// Sitio para k más, sin contarlos.
#define HUECO(M, V, k) do { while ((V).cap - (V).n < (k)) crece_vec((M), (void **)&(V).v, &(V).cap, (V).n, sizeof *(V).v); } while (0)

// ---- hilos: se crean una vez, antes de abrir nada
typedef void (*Tarea)(void *ctx, int i, int hilo);
void hilos_empieza(int cuantos);
int hilos_cuantos(void);
void reparte(int n, Tarea f, void *ctx);                  // f(ctx, 0..n-1), cada índice una vez; vuelve al acabar todas

double ahora_s(void);
void cronica(const char *fmt, ...) __attribute__((format(printf, 1, 2)));   // solo con MOTOR_CRONICA=1
