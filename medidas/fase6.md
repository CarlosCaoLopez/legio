# Fase 6: lo que se ha probado aquí

La puerta de la fase 6 pide un Mac: NEON, Metal, núcleos de eficiencia y la tabla del apartado 5 **quedan sin validar**. En el Ryzen se ha probado lo
que no depende de la máquina, con `banco/tiempos.py` (9 tomas alternadas; todas las filas, en `tiempos.jsonl`). Cociente de medianas; > 1 es mejor.

| Cambio | Resultado | ¿Se queda? |
|---|---|---|
| PGO, entrenado con las 14 versiones pequeñas | fractal 0,99 · guiones 0,95 · ovillo 1,00 · helipuerto 0,98 · oraculo 1,01 · cebolla 0,95 | No |
| `-flto` | fractal 0,99 · guiones 0,96 · ovillo 0,99 · helipuerto 0,99 · oraculo 1,00 · cebolla 0,98 | No |
| Trozos de 128 KB | gigapixel 0,61 · helipuerto 0,84 · abismo 0,87 | No |
| Trozos de 256 KB (el plan) | gigapixel 0,77 · helipuerto 0,94 · abismo 0,96 | No |
| Trozos de 512 KB | gigapixel 0,90 · helipuerto 1,00 · abismo 1,00 | No |
| Trozos de 1 MB | referencia | Sí |
| Trozos de 2 MB | gigapixel 1,08 · helipuerto 0,94 · abismo 0,99 · malla 1,01 | Solo en flujos muy largos |
| Trozos de 4 MB | gigapixel 1,10 · helipuerto 0,92 · abismo 0,97 · malla 1,00 | No: el doble de memoria por un 2 % |
| Trozos de 8 MB | gigapixel 1,11 · helipuerto 0,94 · abismo 0,97 · malla 0,95 | No |
| Altura de banda según el ancho | `bandas.md`: zoom del pergamino, 85 → 23 ms | Sí |
| Páginas de 2 MB | `memoria.md`: abismo, 3230 → 2165 ms | Sí, desde 16 MB |
| Contenidos de más de 8 MB interpretados por trozos | abismo, 2265 → 1315 ms (21 tomas); guiones, babel, pergamino, helipuerto y oraculo, empate | Sí: ruta `trozos` |
| Lector con bloques grandes por hilo | 165 → 225 ms | No |
| Inflar con un testigo que recorre los trozos, sin tandas; geometría de 64 bytes; trazos larguísimos por tajadas | abismo, 1310 → unos 940 ms (tomas sueltas, sin alternar) | Sí |
