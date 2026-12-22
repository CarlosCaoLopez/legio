# Agujas: líneas por fila y columnas por píxel

La verdad es el camino general a 8 veces el tamaño, reducido. «Control» es `pruebas/rotos/agujas-control.pdf` (210.000 aristas a 400 px).

| Líneas × columnas | Control: error | ms | Ovillo: error | ms |
|---|---|---|---|---|
| 4 × 256 | 5,29 | 181 | 0,93 | 836 |
| 8 × 256 | 2,54 | 229 | 0,65 | 1340 |
| 8 × 128 | 2,57 | 151 | 0,96 | 964 |
| 16 × 128 | 1,08 | 227 | 0,66 | 1736 |
| 16 × 64 | 1,17 | 140 | 0,98 | 1377 |

Con pocas agujas, 4 líneas daban un dibujo peor que el de MuPDF (3,94). Se queda 16 × 64 con menos de 64 cruces por píxel y 4 × 256 con más.

El ovillo queda a 0,93 niveles de la verdad, sin sesgo (+0,003), y a 5,02 de la respuesta de la arena. Esa diferencia es del modelo de su
referencia, `1 − exp(−área)`. El plan dice que no se copie, y no se copia: cuesta unos 0,3 puntos en esa prueba.
