// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Lector de contenidos: de texto a órdenes compactas, en paralelo si el contenido es grande.
#pragma once
#include "comun.h"

enum Op {
    O_NADA, O_m, O_l, O_c, O_v, O_y, O_h, O_re, O_W, O_Wx, O_n, O_f, O_fx, O_S, O_s, O_B, O_Bx, O_b, O_bx,   // construir y pintar
    O_q, O_Q, O_cm, O_w, O_J, O_j, O_M, O_d, O_i, O_ri, O_gs, O_g, O_G, O_rg, O_RG, O_k, O_K, O_cs, O_CS, O_sc, O_SC, O_scn, O_SCN,
    O_sh, O_Do, O_BT, O_ET, O_Td, O_TD, O_Tm, O_Tx, O_Tj, O_TJ, O_Tq, O_Tqq, O_Tf, O_Tc, O_Tw, O_Tz, O_TL, O_Tr, O_Ts,
    O_BMC, O_BDC, O_EMC, O_MP, O_DP, O_PUNTOS, O_OTRO
};
// `txt`: algún operando no es un número; entonces num trae [desde, hasta) en el texto y no los valores.
// `n`: cuántos operandos, o cuántos puntos hay en O_PUNTOS. Son decenas de millones: 4 bytes cada una.
enum { ORDEN_MAX = (1 << 23) - 1 };
typedef struct { uint32_t op : 8, txt : 1, n : 23; } Orden;
typedef struct {
    Orden *o; size_t no, co; double *num; size_t nn, cn; float *pt; size_t np, cp;   // malloc
    size_t ini, fin; int mal, coment, sabe; const char *porque; uint8_t *dest, *texto; struct Vivero *viv;   // dest: si no es NULL, ahí se copian los operandos de texto
} Tramo;
typedef struct { const uint8_t *t; size_t n; Tramo *tr; int ntr; size_t ops; struct Losa *losa; int nlosa; } Lexico;   // losas: donde viven los tramos con `viv`

int lee_contenido(const uint8_t *t, size_t n, Lexico *l);   // 0 si algo se sale de lo que entiende; detrás de t[n] hay 32 blancos o ceros
// Varios flujos seguidos, sin escribirlos enteros: cada parte es texto o zlib/Deflate (`z`). Devuelve cuánto hay que soltar de *suelta, o -1 si no se puede.
typedef struct { const uint8_t *p; size_t n; int z; } Parte;
int64_t lee_partes(const Parte *p, int k, uint64_t tope, Lexico *l, uint8_t **suelta);
void suelta_lexico(Lexico *l);
// Un número suelto. Devuelve dónde acaba, o NULL.
const uint8_t *lee_numero(const uint8_t *p, const uint8_t *fin, double *v);
EN_LINEA int es_blanco(uint8_t c) { return c == ' ' || c == '\n' || c == '\r' || c == '\t' || c == '\f' || c == 0; }
EN_LINEA int es_delim(uint8_t c) { return c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' || c == '{' || c == '}' || c == '/' || c == '%'; }
extern size_t ORDEN_TROZO;
