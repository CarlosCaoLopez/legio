# Leer más deprisa

Inflar, separar las órdenes y convertir los números de una página de 122,7 MB comprimidos: 521,5 MB de texto, 24,8 millones de órdenes y 50,4 millones de números. Medido en un Ryzen 7 4800HS con Linux y gcc 13.3, no en un M1: lo que se diga de un M1 es una hipótesis.

## Dónde se iba el tiempo

Un binario aparte, con cronómetros en `motor/inflar.c` y `motor/orden.c`. Media de los hilos, en ms; la mediana de cinco tomas. «Tirar» infla y no lee.

| | total | buscar comienzos | inflar con marcas | esperar la ventana | resolver marcas | copiar al lector | leer | fallos de página |
|---|---|---|---|---|---|---|---|---|
| tirar, 1 hilo | 954,5 | 192,1 | 574,2 | 0,3 | 172,4 | | | 4.945 |
| tirar, 8 hilos | 192,5 | 31,6 | 105,1 | 9,9 | 34,0 | | | 25.729 |
| leer, 8 hilos | 388,1 | 33,3 | 103,6 | 11,6 | 31,5 | 3,2 | 176,7 | 39.398 |
| leer, 16 hilos | 331,1 | 19,5 | 86,3 | 5,3 | 24,6 | 2,7 | 155,7 | 61.760 |

Lo que más pesa es el lector; después, inflar. Las columnas no suman el total: falta empezar, soltar la memoria y el desequilibrio entre hilos.

## Lo que se quedó

Total de la página a 1008 px con `banco/tiempos.py`: 11 tomas alternadas, un proceso por toma, mínimo / mediana en ms. Cada cambio, contra el anterior.

### Leer por palabras

`lee_tramo` iba byte a byte y fallaba un salto en casi cada palabra. Ahora marca de una vez los blancos de 64 bytes y va de palabra en palabra; los números de hasta 7 cifras a cada lado del punto se convierten sin bucle y los operadores salen de una tabla sin choques. Con cualquier otra cosa (texto, listas, comentarios, un signo raro), sigue el camino de siempre. En 8 MB de texto, el programa entero ejecuta entre un 16 y un 21 % menos de instrucciones y falla entre un 56 y un 65 % menos de saltos (cachegrind).

| hilos | antes | después | |
|---|---|---|---|
| 8 | 862,5 / 877,3 | 829,8 / 838,7 | 1,05× |
| 8, repetida (carga 2,1) | 857,9 / 863,0 | 827,7 / 835,9 | 1,03× |
| 16 | 769,0 / 781,5 | 746,0 / 846,0 | 0,92× |
| 16, repetida | 773,1 / 786,6 | 744,6 / 852,6 | 0,92× |
| 16, tercera (carga 3,0) | 771,0 / 782,5 | 748,5 / 753,8 | 1,04× |

Las dos primeras tandas con 16 hilos salieron mal: buen mínimo y mala mediana. Toma a toma, en otras dos tandas de 11, no volvió a pasar (784,5 → 754,3 y 786,3 → 762,8) y «leer» bajó en las once, de 349 a 317. No sé qué frenó aquellas.

### Descartar comienzos falsos de 44 en 44 bits

Para inflar por trozos hay que encontrar dónde empieza un bloque, y se miraba bit a bit. Ahora las condiciones sencillas se miran a la vez en 44 posiciones, y a las que quedan se les suman los largos del primer código con una tabla: solo 1 de cada 84 llega a leer la cabecera entera. Es un filtro de sugerencias: si se equivocara, se perdería un comienzo y no la corrección, porque los trozos tienen que coser igual. Contra mirar una a una 32,5 millones de posiciones, no se pierde ninguno de los 941 comienzos.

| hilos | antes | después | |
|---|---|---|---|
| 8, 21 tomas | 824,5 / 829,0 | 796,2 / 804,3 | 1,03× |
| 16, 21 tomas | 743,1 / 749,5 | 729,6 / 734,6 | 1,02× |
