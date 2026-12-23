// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Deshacer el predictor de una imagen de 8 bits según sale de inflar, a tramos y desde varios hilos (lean/Predictor.lean).
#pragma once
#include "../../motor/inflar.h"

typedef struct Filas Filas;
// ancho: bytes de una fila, sin el del filtro; nc: bytes por píxel. png: cada fila lleva delante su filtro; si no, TIFF.
// `d` recibe los bytes ya deshechos, con la posición que tienen en la imagen. NULL si no hay memoria.
Filas *filas_crea(int hilos, int nc, uint64_t ancho, uint64_t alto, int png, Destino d, void *ctx);
void filas_llega(void *f, uint64_t pos, const uint8_t *b, size_t n, int hilo);   // Destino de inflar_a_tramos
void filas_acaba(void *f, uint64_t pos, int hilo);                               // y su Acaba
int filas_suelta(Filas *f);                               // 0 si algún filtro no existe o faltó memoria
