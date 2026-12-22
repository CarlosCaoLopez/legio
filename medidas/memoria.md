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
