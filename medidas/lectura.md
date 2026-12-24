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

### Guardar las copias, no lo inflado

Un trozo se inflaba entero en valores de 16 bits, de 4 a 9 MB que iban a la memoria y volvían cuando llegaba su ventana. Ahora eso da vueltas en un anillo de 256 KB y se guardan los literales y una ficha de 4 bytes por copia; con la ventana delante se repiten las copias, ya con bytes de verdad.

| hilos | antes | después | |
|---|---|---|---|
| 8 (carga 4,6) | 804,4 / 812,9 | 780,6 / 782,8 | 1,04× |
| 16 (carga 2,2) | 735,3 / 740,7 | 694,6 / 697,8 | 1,06× |

Inflando y leyendo con 8 hilos, los fallos de página bajan de 37.674 a 16.812 y la memoria, de 756 a 675 MB; con 16, de 859 a 711 MB. Un M1 tiene más ancho de banda, así que allí puede ganar menos: sin medir.

Al revisarlo salió una escritura fuera del búfer: con más de unos 134 MB seguidos de bloques sin comprimir, la primera copia apuntaba de golpe más fichas de las que cabían. Corregido, y con su caso en `pruebas/inflar_prueba.c`. Además, una copia que se sale del principio se busca antes de pasar el testigo: después, un trozo ya no puede fallar. No cuesta tiempo (11 tomas, con carga de 4,3 y 5,1): 774,7 → 773,0 con 8 hilos y 694,2 → 687,4 con 16.

## Los tres juntos

| hilos | antes | después | |
|---|---|---|---|
| 8 | 860,2 / 870,1 | 777,7 / 782,8 | 1,11× |
| 16 | 766,1 / 778,3 | 690,1 / 694,5 | 1,12× |

Solo «leer», con el binario de cronómetros, 11 tomas alternadas, mediana en ms:

| | 8 hilos | 16 hilos | buscar (8) | resolver (8) | lector (8) |
|---|---|---|---|---|---|
| antes | 368,7 | 318,9 | 33,2 | 30,2 | 172,6 |
| por palabras | 338,3 | 293,2 | 32,3 | 31,7 | 142,1 |
| y comienzos | 314,8 | 285,5 | 4,5 | 32,7 | 143,9 |
| y fichas | 285,9 | 240,1 | 4,3 | 19,6 | 142,5 |

## Los demás casos

Antes contra los tres juntos, 16 hilos, 11 tomas, medianas en ms: helipuerto, 4.265,9 → 4.071,9 (1,05×); malla, 995,6 → 995,7; pergamino, 5,5 → 5,5; ovillo, 767,9 → 772,8; babel, 51,1 → 51,4; guiones, 14,0 → 14,2; fractal, 335,8 → 332,6.

La cebolla empeora: 8.983 → 9.289 (0,97×), y repitiendo por etapas, entre un 4 y un 7 % más. Leer baja de 49 a 41, pero pintar sube, con el mismo código máquina y en otra dirección:

| binario | `banda` empieza, módulo 64, en | pintar, mediana de 3 |
|---|---|---|
| antes | 32 | 9.554 |
| por palabras | 16 | 9.869 |
| y comienzos | 0 | 8.786 |
| y fichas | 16 | 9.857 |

Son pocas tomas y con dispersión, pero encajan: importa dónde caen los bucles de `pinta.c`, y cualquier cambio en un fichero de antes los mueve. Alinearlos en el Makefile (`-falign-functions=64`) es lo que habría que probar; toca a todas las rutas y no se ha hecho aquí.

## Lo que no

- **Números en 4 bytes** (signo, decimales y cifras, y dividir al interpretar): la mitad de memoria, pero «leer» casi no baja (258,3 → 256,8 con 8 hilos y 217,5 → 214,0 con 16) y el total empeora con 8 hilos: 783,7 → 800,5 (0,98×, carga 2,7); con 16, 700,5 → 708,4 (0,99×). Lo que se ahorra al escribir se paga dividiendo después. Quitado.
- **Pasar a bytes en cuanto haya 32 KB sin marcas:** solo le ocurre a 1 de 234 trozos. No se escribió.

## Lo que queda

Con 8 hilos, el lector son 142 ms e inflar, 103. Sin probar: empezar a interpretar mientras se lee, no guardar los números de las rachas de trazos finos e inflar dos trozos entrelazados por hilo.
