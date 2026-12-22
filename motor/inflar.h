// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Descomprimir un flujo zlib o Deflate en paralelo, por trozos que se comprueban (lean/Flate.lean).
#pragma once
#include "comun.h"

// Recibe la salida a trozos, desde cualquier hilo y en cualquier orden; `pos` dice dónde va.
typedef void (*Destino)(void *ctx, uint64_t pos, const uint8_t *b, size_t n, int hilo);

// Todo a memoria: *sal queda con `n` bytes y 64 ceros detrás; se suelta con inflar_suelta(). -1 si está mal.
int64_t inflar_todo(const uint8_t *z, size_t n, uint8_t **sal, uint64_t tope);
// Lo mismo con sitio libre delante y detrás. *sal es el principio de todo y se suelta con antes + n + detras.
int64_t inflar_entre(const uint8_t *z, size_t n, uint8_t **sal, uint64_t tope, size_t antes, size_t detras);
void inflar_suelta(uint8_t *sal, int64_t n);
// Sin guardar la salida. Devuelve los bytes o -1.
int64_t inflar_a(const uint8_t *z, size_t n, Destino d, void *ctx, uint64_t tope, size_t trozo);   // trozo: bytes comprimidos de cada uno
// En serie, a un búfer de quien llama (para muchos flujos pequeños a la vez). Devuelve los bytes o -1 si no cabe o está mal.
int64_t inflar_serie(const uint8_t *z, size_t n, uint8_t *sal, size_t cap);
extern size_t INFLAR_TROZO;                              // bytes comprimidos por trozo; para texto que se lee al vuelo va mejor la mitad (medidas/corrido.md)
