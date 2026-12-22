// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Lo que ve el adaptador: abrir un documento y dibujar páginas.
#pragma once
#include <stdint.h>
typedef struct Documento Documento;
typedef struct { int w, h; double wpt, hpt; const char *quien; uint8_t *rgb; } Imagen;   // rgb es del documento: vale hasta la página siguiente
void motor_prepara(void);                                 // hilos, contextos y tablas: antes de abrir nada
Documento *documento_abre(const char *ruta, int *paginas, char *err, int nerr);
int documento_pagina(Documento *d, int n, int lado, Imagen *im, char *err, int nerr);   // n desde 1; 0 si no se puede
void documento_cierra(Documento *d);
