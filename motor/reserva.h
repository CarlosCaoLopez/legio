// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// El motor de reserva: MuPDF, con la página en una lista de dibujo y las bandas repartidas entre los hilos.
#pragma once
#include <mupdf/fitz.h>
fz_context *reserva_contexto(void);                       // con cerrojos y tope de memoria
int reserva_dibuja(fz_context *ctx, fz_page *page, fz_matrix m, int w, int h, uint8_t *rgb);   // lanza si no puede
void reserva_suelta(void);
extern void (*reserva_colgada)(void);                     // se llama desde otro hilo si la reserva no vuelve tras el plazo; no debe volver a usar el motor
