// SPDX-FileCopyrightText: 2026 CarlosCaoLopez
// SPDX-License-Identifier: AGPL-3.0-only
// El motor propio: interpreta un contenido, saca una lista de dibujos y la pinta por bandas. Solo acepta lo que sabe
// dibujar bien; ante cualquier otra cosa llama a falla() y la página la dibuja el motor de reserva (reserva.c).
#pragma once
#include "comun.h"
#include "orden.h"
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

// ---- geometría, siempre en píxeles del lienzo (y hacia abajo)
typedef struct { double x, y; } Pt;
typedef struct { float x0, y0, x1, y1; } Seg;
typedef struct { float x0, y0, x1, y1, dens; } Caja;      // rectángulo con su densidad de tinta
enum { G_TODO, G_CAJAS, G_AREA, G_NOCERO, G_PARIMPAR, G_CIRCULO, G_PUNTOS, G_COB, G_MOTAS };
typedef struct { const float *p; size_t n; } Racha;       // puntos sueltos en coordenadas de usuario
typedef struct {
    uint8_t tipo; float factor;                           // la cobertura se multiplica por `factor` (guiones finísimos)
    float x0, y0, x1, y1;                                 // caja que lo contiene
    size_t n; const void *v;                              // las piezas; NULL si es una sola caja, que va en `una`
    union {                                               // en una página puede haber millones: que quepa en 64 bytes
        const float *filas;                               // [y0, y1) de cada grupo de 64 piezas, solo si n > 256
        Caja una;
        struct { double cx, cy, r; };                     // círculo
        const Mat *pm;                                    // puntos: su matriz (en el sitio de cx); el radio, en r
        struct { const float *cob; int cw; };             // cobertura ya calculada (G_COB), fila a fila desde (x0, y0)
    };
} Geo;
_Static_assert(sizeof(Geo) == 64, "Geo");
EN_LINEA const Caja *cajas_de(const Geo *g) { return g->v ? g->v : &g->una; }
typedef struct { int32_t padre, prof, suma; Geo g; } Recorte;   // suma: celda de un mosaico sin huecos; en el borde se suma a sus vecinas, no las tapa
typedef struct { Mat m, inv; double r[4]; } Celda;

typedef struct { int x0, y0, w, h; float *p; } Capa;      // RGBA premultiplicado, en su sitio del lienzo
enum { P_COLOR, P_CAPA, P_SOMBRA, P_PATRON, P_IMAGEN, P_GRUPO };
typedef struct { uint8_t tipo; pdf_obj *obj, *res; Mat m; Capa capa; int nivel; const void *gs; } Pintura;   // gs: el estado que hereda un grupo
enum { M_NORMAL, M_MULTIPLY, M_SCREEN, M_OVERLAY, M_DARKEN, M_LIGHTEN, M_DODGE, M_BURN, M_HARD, M_SOFT, M_DIFFERENCE, M_EXCLUSION, M_HUE, M_SATURATION, M_COLOR, M_LUMINOSITY };
typedef struct { uint32_t geo; int32_t clip, pint, masc; float rgb[3], alfa; uint8_t modo, lista; } Dib;   // lista: 0, la geometría está en L->g; k, en L->ajenas[k - 1]
typedef struct { pdf_obj *grupo; Mat m; float fondo[3]; float *p; } Mascara;   // p: w*h, calculada al preparar

typedef struct {
    int w, h, nivel; size_t trabajo, cobs; const Celda *celda;   // cobs: bytes en coberturas de puntos; celda: la que se está interpretando, si el mosaico no deja huecos
    VEC(Dib) d; VEC(Geo) g; VEC(Recorte) c; VEC(Pintura) p; VEC(Mascara) m;
    Geo *ajenas[65]; int najenas;                         // las geometrías que sacó cada hilo, donde las dejó (por_trozos)
} Lista;
EN_LINEA Geo *geo_de(const Lista *L, const Dib *d) { return (d->lista ? L->ajenas[d->lista - 1] : L->g.v) + d->geo; }

typedef struct Fuente Fuente;
typedef struct Funcion Funcion;
int letras_de(const Fuente *F, const Letra *t, double cuerpo, Mat *tm, const Mat *m, const uint8_t *b, size_t n, int w, int h, Mota *o);   // una cadena que cabe en 2x2 píxeles: 1 si lo es (o->w = 0 si no pinta nada) y avanza tm; 0 si no; -1 si falta algún glifo
typedef struct Motor { Memoria M; fz_context *ctx; pdf_document *doc; const uint8_t *fich; size_t nfich; int prof;
    VEC(fz_buffer *) bufs; VEC(pdf_obj *) objs; VEC(Fuente *) fuentes;
    VEC(struct Leido { int num; Lexico l; uint8_t *suelta; int64_t ns; }) leidos;
    VEC(struct Textura { int num, lado; uint64_t clave; pdf_obj *res; float *p; }) texturas;
    VEC(struct Hecha { int num, w, h; Mat m; float fondo[3]; const float *p; }) mascaras;
    VEC(struct Bytes { int num; const uint8_t *p; size_t n; uint8_t *suelta; int64_t ns; }) bytes;
    VEC(struct Coste { int num; double c; }) costes;
    VEC(struct FunG { int num; pdf_obj *o; Funcion *f; }) funs;
    struct Motor *fijo;                                   // lo que sirve para otras páginas del documento (los formularios ya leídos), o NULL
    struct Vuelo *vuelo; int cuece, desdice; pdf_obj *res;             // vuelo: con qué se cocina el contenido de la página, o NULL; cuece: ahora, al leer; desdice: lo supuesto no era, hay que repetir sin ello
    double gasto; int rutas; } Motor;                     // rutas: máscara de las activas (MOTOR_SIN_RUTAS)
enum { R_PUNTOS = 1, R_RONDAS = 2, R_RECORTES = 4, R_CADENA = 8, R_AGUJAS = 16, R_BUCLE = 32, R_TEXTURAS = 64, R_TROZOS = 128, R_CORRIDO = 256, R_TINTA = 512, R_VUELO = 1024, R_TODAS = 2047 };

// escena.c
void interpreta(Motor *M, Lista *L, const Lexico *l, pdf_obj *res, Mat m, const void *gs, int32_t clip);   // gs: estado heredado, o NULL
uint64_t clave_gs(const void *gs);                        // todo lo que un grupo hereda y puede cambiar su dibujo
const Lexico *contenido_de(Motor *M, pdf_obj *flujo);     // de un flujo o de una lista de flujos
Mat matriz_de(Motor *M, pdf_obj *o);                      // una /Matrix, o la identidad
double num_de(Motor *M, pdf_obj *o);                      // un número con toda su precisión
void recorta_caja(Motor *M, Lista *L, int32_t *clip, Mat m, const double r[4]);
void motor_suelta(Motor *M);
// pinta.c
void pinta(Motor *M, Lista *L, float *lienzo);            // lienzo: w*h*4, premultiplicado; pinta encima de lo que haya
void pinta_pagina(Motor *M, Lista *L, int papel, uint8_t *rgb);   // papel: se parte de blanco opaco; si no, transparente y al final sobre blanco
void cobertura_aparte(Motor *M, const Geo *g, int w, int h, float *cob, int x0, int y0, int cw, int ch);
void prepara_filas(Motor *M, Geo *g);
// capas.c
void prepara_pintura(Motor *M, Lista *L, Pintura *p, const int caja[4]);
int patron_aqui(Motor *M, Lista *L, int32_t pint);       // las celdas grandes de un patrón, al final de la lista; 0 si son pequeñas
void prepara_mascara(Motor *M, Lista *L, Mascara *m);
// funcion.c: funciones de PDF de tipos 2, 3 y 4
Funcion *carga_funcion(Motor *M, pdf_obj *o, int nent, int nsal);
void evalua(const Funcion *f, int n, const double *x, const double *y, float *sal);   // sal: n * salidas
// rutas/
void ruta_puntos(Motor *M, Lista *L, Geo *g);             // G_PUNTOS -> G_COB
void ruta_recortes(Motor *M, Lista *L);                   // cadenas largas de recortes -> una sola capa
int ruta_agujas(Motor *M, const Geo *g, int w, int h, float *cob, int x0, int y0, int cw, int ch);
// Ruta tinta. La rejilla de un hilo: diferencias de cobertura por fila, w + 2 columnas, en unidades de 2^-32 y módulo 2^64.
typedef struct Plano { uint64_t *d; uint8_t *viva; int w, h, mal; size_t n; Malla *ma; } Plano;   // viva: filas ya puestas a cero; n: piezas; ma: si no es NULL, los cerrados van ahí sin grosor (ruta vuelo)
int tinta_cabe(const Lista *L, size_t subs);
void tinta_empieza(Memoria *m, Plano *P, int w, int h);
void tinta_pieza(Plano *P, const Pt *q, int n);            // un polígono convexo
void tinta_marco(Plano *P, const double R[4], double hx, double hy);   // el trazo de un rectángulo recto
int tinta_cerrado(Plano *P, const Pt *q, size_t n, Mat m, Mat inv, double hw);   // el trazo de cada lado; 0 si ninguno mide nada
int tinta_acaba(Memoria *m, const Plano *p, int n, const Malla *const *ma, int nma, double grosor, int w, int h, Geo *g);   // ma: mallas que sumar, con el grosor en píxeles
     // -> G_COB. 0: nada que dibujar; -1: no se puede fiar
// Ruta vuelo
typedef struct Vuelo Vuelo;
int mota_de(const uint8_t *c, size_t nc, const Pt *p, int w, int h, Mota *o);   // el path ya en píxeles; 0 si no es una mota. No pone el color
typedef struct { double a, b, c; } Metrica;                // el largo de (dx, dy) en el espacio del usuario, por la escala: sqrt(a dx^2 + b dx dy + c dy^2)
int hebra_metrica(Mat m, Metrica *k);                     // 0 si la matriz estira demasiado hacia un lado
int hebra_pon(Malla *M, const Pt *q, size_t n, const Metrica *k);   // la vuelta cerrada; 0, y no toca nada, si no mide nada o no se puede
int hebra_grosor(Mat m, double w);                        // ¿tan fino que da igual repartir su tinta por el eje?
Malla malla_nueva(int w, int h, void *(*pide)(void *, size_t), void *de);
Vuelo *vuelo_prepara(Motor *M, Mat m, int w, int h);      // NULL si no conviene
void vuelo_fuente(Vuelo *V, const char *nom, const Fuente *f);
int vuelo_mira(Vuelo *V, const uint8_t *t, size_t n);     // el principio del contenido: con qué matriz empezarán los trozos. 0: no conviene
Cocina vuelo_cocina(Motor *M, Vuelo *V);
int vuelo_vale(const Vuelo *V, const Lista *L, Mat m, const double *v);   // ¿se cocinó con esta matriz (v) y para esta lista?
void capa_imagen(Motor *M, const Pintura *p, Capa *c);
void capa_malla(Motor *M, const Pintura *p, Capa *c, int tipo);
int ruta_cadena(Motor *M, int pagina, pdf_obj **pag, pdf_obj *hereda[4]);   // MediaBox, CropBox, Rotate, Resources
// Bytes de un flujo Flate sin predictor ni cifrado, tal como están en el fichero. 0 si no es de esos.
const uint8_t *bytes_flujo(Motor *M, pdf_obj *o, size_t *n);   // descomprimidos; se guardan hasta acabar la página
int flujo_crudo(Motor *M, pdf_obj *o, const uint8_t **z, size_t *n);
int flujo_flate(Motor *M, pdf_obj *o, const uint8_t **z, size_t *n, pdf_obj **parms);   // lo mismo, y si trae /DecodeParms los deja en *parms (NULL si no)
