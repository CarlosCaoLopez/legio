# Leer según se infla, y lo que vino detrás

Ryzen 7 4800HS, Linux, tomas alternadas, un proceso por toma, ms de la página (mínimo / mediana). Cada fila se compara con la anterior.

| Cambio | Caso | Antes | Después | |
|---|---|---|---|---|
| Leer según se infla, vectores con `realloc` | abismo | 898 / 918 | 892 / 900 | leer baja 80 ms y soltar la memoria sube 78 |
| | helipuerto | 779 / 782 | 451 / 464 | |
| Los vectores, en losas del hilo | abismo | 896 / 902 | 804 / 812 | la primera columna es la versión sin la ruta |
| Trozos de 512 KB comprimidos en vez de 1 MB | abismo | 797 / 805 | 767 / 776 | |
| | helipuerto | 450 / 455 | 439 / 446 | |
| Vaciar los bloques en piezas iguales | abismo | 765 / 782 | 732 / 741 | |
| Trazos enormes por lotes de 4.096 órdenes | abismo | 738 / 750 | 711 / 721 | sus puntos y lados ya no salen de la L2 |

Paso de página (pergamino, mediana de 12 páginas; 41 tomas alternadas, mínimo / mediana):

| Cambio | Antes | Después |
|---|---|---|
| Los flujos pequeños de una lista, inflados a la vez | 2,07 / 2,22 | 1,92 / 2,00 |
| Fuentes y glifos, entre páginas | 1,92 / 2,02 | 1,92 / 1,99 |
| Curvas y lados con el sitio pedido de una vez | 1,92 / 1,99 | 1,78 / 1,86 |

Por qué costaba tanto soltar: con `realloc`, glibc le daba un `mmap` a cada vector, y devolverlos eran 92 ms en vez de 14.

Lo que no hace falta escribir: inflar el `abismo` y tirarlo cuesta 162 ms con 8 hilos; a memoria, 223.
Con más de 8 hilos inflar no mejora: los dos hilos de cada núcleo comparten la L2.
