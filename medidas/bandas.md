# Altura de las bandas

Pergamino, página 1, solo pintar, con 16 hilos y una toma por casilla (ms). La banda en coma flotante ocupa ancho × alto × 16 bytes.

| Alto | 1000 px (mediana de 8 páginas) | 4000 px (3 tomas) |
|---|---|---|
| 32 | 2,9 | 71,4 · 70,4 · 70,7 |
| 16 | 2,3 | 55,2 · 53,4 · 53,5 |
| 8 | 2,2 | 17,1 · 17,2 · 18,1 |
| 4 | 1,9 | 17,2 · 17,2 · 26,3 |

A 4000 px y 32 filas, la banda (2 MB) no cabe en los 512 KB de L2 y más hilos iban **peor**: 37 ms con 4 hilos y 72 con 16. Se queda: la mitad de
filas hasta que la banda baje de 200 KB. Zoom del pergamino en el banco de la arena: 85 → 23 ms.

## Bloques lisos e hilos despiertos

Cada banda lleva, por cada 16 píxeles de una fila, si sigue en blanco, si es de un solo color o si está mezclado. Lo liso no se pasa a coma flotante.
Además, un hilo sin trabajo espera girando 5 ms (`GIRO_S`) antes de dormirse: despertarlo costaba más que pintar una página sencilla.

`banco/inter.py`, 15 procesos alternados por versión, mediana en ms:

| Versión | Pasar página | Saltar | Ampliar |
|---|---|---|---|
| Antes (`d5a02ec`) | 3,97 | 10,55 | 34,31 |
| Con los dos cambios | 2,27 | 6,92 | 11,77 |
