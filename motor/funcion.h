// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Funciones de PDF. Las de tipo 4 se compilan a trozos sin saltos: cada trozo es una lista de operaciones sobre la pila.
#pragma once
#include "motor.h"
enum { LOTE = 64 };
enum { F_CONST, F_ENT, F_ADD, F_MUL, F_NEG, F_DIV, F_IDIV, F_MOD, F_LT, F_LE, F_EQ, F_NOT, F_Y, F_O, F_XO, F_INOT, F_IY, F_IO, F_IXO, F_DESP,
       F_SEL, F_ABS, F_SQRT, F_SIN, F_COS, F_ATAN, F_EXP, F_LN, F_LOG, F_TRUNC, F_SUELO, F_TECHO, F_REDON };
typedef struct { uint8_t op, logico; int32_t a, b, c; double k; } Nodo;   // forma normal: grafo sin repetidos
typedef struct { uint8_t op; int32_t d, a, b, c; } Ins;
typedef struct {
    int nent, nsal, nreg; size_t ni; Ins *ins; int32_t *sal; uint8_t *logica;   // sal: registro de cada casilla de la pila al acabar
    size_t nk; double *k; int32_t rk;                     // constantes: registros rk..rk+nk-1
    size_t nn; Nodo *n; int32_t *raiz; int igual;         // la forma normal, para comparar trozos; igual: índice del primero con la misma
} Trozo;
typedef struct { int ini, per; int64_t veces; uint8_t cont[64]; int hay_cont; } Vuelta;   // trozos [ini, ini+per) repetidos
typedef struct Rondas Rondas;
struct Funcion {
    int tipo, nent, nsal; double dom[4], ran[16]; int hay_ran;
    double c0[4], c1[4], N;                               // tipo 2
    int k; Funcion **sub; double *lim, *cod;              // tipo 3
    int nt; Trozo **t; int nv; Vuelta *v; size_t ops; int maxreg, maxpila, bucles, fijas, nd; Trozo **dis;   // tipo 4
    Rondas *rondas;
};
// Órdenes de PostScript ya leídas, para las rutas que miran la función entera.
enum { PS_NUM, PS_ABRE, PS_CIERRA, PS_abs, PS_add, PS_and, PS_atan, PS_bitshift, PS_ceiling, PS_copy, PS_cos, PS_cvi, PS_cvr, PS_div, PS_dup, PS_eq, PS_exch, PS_exp,
       PS_false, PS_floor, PS_ge, PS_gt, PS_idiv, PS_if, PS_ifelse, PS_index, PS_le, PS_ln, PS_log, PS_lt, PS_mod, PS_mul, PS_ne, PS_neg, PS_not, PS_or, PS_pop,
       PS_roll, PS_round, PS_sin, PS_sqrt, PS_sub, PS_true, PS_truncate, PS_xor, PS_FIN };
typedef struct { uint8_t op, ent; double v; } Ps;         // ent: el número está escrito como entero
Rondas *busca_rondas(Motor *M, const Ps *p, size_t n, const Funcion *f);   // NULL si la función no cumple la condición
void evalua_rondas(const Rondas *r, int n, const double *x, const double *y, double *sal);   // sal: la pila al acabar las rondas, de 2 en 2
size_t rondas_fin(const Rondas *r);                       // dónde sigue el resto de la función
