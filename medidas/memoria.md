# Páginas de 2 MB (solo Linux)

`madvise(MADV_HUGEPAGE)` en los bloques grandes. Dos tomas alternadas por versión, ms de la página.

| Caso | Sin | Con, desde 4 MB | Con, desde 64 MB |
|---|---|---|---|
| abismo | 3230 · 3225 | 2165 · 2112 | 2388 · 2391 |
| helipuerto | 1952 · 1893 | 1827 · 1829 | 1836 · 1623 |
| ovillo | 847 · 885 | 753 · 748 | 838 · 873 |
| malla | 873 · 878 | **1001 · 1015** | 893 · 897 |
| infinito | 1511 · 1520 | **1650 · 1679** | 1490 · 1496 |
| fractal | 562 · 565 | **643 · 636** | 565 · 569 |

Desde 4 MB empeora los casos de capas medianas. Se queda desde 16 MB. En macOS no cambia nada: allí esa llamada no existe y la página es de 16 KB.

## Quién estrena una página de 2 MB

Con páginas de 2 MB, si varios hilos escriben a la vez por primera vez en la misma, el núcleo la pone a cero para uno y los demás esperan. Por eso
los bloques grandes que se reparten los estrena antes un hilo por página (`estrena_entre`), y se devuelven también en paralelo (`devuelve`).

Dos intentos que salieron mal y no se quedaron: el lienzo de salida en páginas de 2 MB (88 ms solo en estrenarlo) y juntar los contenidos con una copia
en paralelo (650 ms). En su lugar, el flujo grande se infla directamente en su sitio.
