// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// Adaptador de pdf-arena: ADAPTADOR FICHERO.pdf LADO_PX PREFIJO PAGINA [PAGINA...]   (protocolo en medir/adaptadores/comun.h)
// Antes del reloj solo se crean los hilos y los contextos; el PDF se abre ya con el reloj en marcha.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../motor/pagina.h"
#include "../motor/reserva.h"
#include <unistd.h>
#ifndef VERSION
#define VERSION "0.2.1"
#endif

static double ahora(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (double)t.tv_sec + (double)t.tv_nsec / 1e9; }
static void cadena(const char *s) {
    putchar('"');
    for (; *s; s++) { const unsigned char c = (unsigned char)*s; if (c == '"' || c == '\\') { putchar('\\'); putchar(c); } else if (c < 32) printf("\\u%04x", c); else putchar(c); }
    putchar('"');
}
static void error(const char *paso, int n, const char *m) { printf("{\"paso\":\"%s\"", paso); if (n > 0) printf(",\"n\":%d", n); printf(",\"error\":"); cadena(m); puts("}"); fflush(stdout); }

static int en_curso;
static void colgada(void) { error(en_curso ? "pagina" : "abrir", en_curso, "se acaba el plazo"); _exit(1); }

int main(int argc, char **argv) {
    if (argc < 5) { fprintf(stderr, "uso: %s FICHERO LADO_PX PREFIJO PAGINA [PAGINA...]\n", argv[0]); return 2; }
    char err[512] = ""; int n = 0, fallos = 0; const int lado = atoi(argv[2]);
    puts("{\"paso\":\"motor\",\"nombre\":\"Legio\",\"version\":\"" VERSION "\"}"); fflush(stdout);
    reserva_colgada = colgada; motor_prepara();
    double t = ahora();
    Documento *d = documento_abre(argv[1], &n, err, sizeof err);
    if (!d) { error("abrir", 0, err); return 1; }
    printf("{\"paso\":\"abrir\",\"s\":%.6f,\"paginas\":%d}\n", ahora() - t, n); fflush(stdout);
    for (int i = 4; i < argc; i++) {
        const int p = atoi(argv[i]); Imagen im; en_curso = p;
        t = ahora();
        if (!documento_pagina(d, p, lado, &im, err, sizeof err)) { error("pagina", p, err); fallos++; continue; }
        printf("{\"paso\":\"pagina\",\"n\":%d,\"s\":%.6f,\"pt\":[%.3f,%.3f],\"px\":[%d,%d]}\n", p, ahora() - t, im.wpt, im.hpt, im.w, im.h); fflush(stdout);
        char ruta[4096]; snprintf(ruta, sizeof ruta, "%s_p%d.ppm", argv[3], p);
        FILE *f = fopen(ruta, "wb"); const size_t nb = (size_t)im.w * (size_t)im.h * 3; int bien = f != NULL;
        if (f) { bien = fprintf(f, "P6\n%d %d\n255\n", im.w, im.h) > 0 && fwrite(im.rgb, 1, nb, f) == nb; bien = !fclose(f) && bien; }
        if (!bien) { fprintf(stderr, "no se pudo escribir %s\n", ruta); fallos++; }
    }
    documento_cierra(d);
    return fallos ? 1 : 0;
}
