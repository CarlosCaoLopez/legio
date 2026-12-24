# Datos: la arena, la máquina y los ficheros

Todo lo que el plan da por sabido, con su origen. Cada cifra lleva una de estas marcas:

- **[arena]** publicada por la arena o leída en su código, commit `8b977ca` (21-12-2026, 23:50).
- **[aquí]** medida al preparar el plan, en un Xeon x86 a 3,0 GHz con 2 núcleos, gcc 13.3 y clang 18.1. **No es un Mac.**
- **[fuente]** publicada por otros; enlace al final.
- **[cálculo]** estimación mía a partir de las anteriores.

## 1. La arena

### Qué se puede y qué no [arena]

- Vale cualquier técnica si el dibujo sale bien: hilos, SIMD, JIT, GPU (si el tiempo incluye traer los píxeles de vuelta). Una ruta rápida vale **si comprueba sus condiciones y, si no se cumplen, vuelve al camino normal**.
- No vale adaptar el código a una semilla ni a la forma en que escribe `generar.py`, ni reconocer los ficheros. Desde el 21-12-2026 el dibujo depende de la semilla, el PDF ya no la lleva y hay cuadros testigo dentro de las páginas. Los motores que reconocían plantillas se han hundido: en una prueba, KriptaPDF pasó de 0,12 a 271 s.
- Un PR nuevo se mide con una semilla privada y se revisa a mano. Buscan `system`, `fork`, `dlopen`, sockets, memoria ejecutable, escritura de ficheros, nombres de los monstruos y constantes de `generar.py`; también fallos de memoria y código copiado sin citar. Los motores en C se compilan además con ASan y UBSan.
- El código que entra en su repositorio queda bajo MIT. El motor puede vivir en el tuyo, y el PR traer solo el adaptador, que baja una etiqueta fijada. Así lo hacen Quijote y KriptaPDF.
- El `CLAUDE.md` de ese repositorio es para su dueño (identidad de los commits, cómo publicar): no es para ti.

### Cómo mide [arena]

- Lanza `adaptador fichero.pdf LADO_PX PREFIJO PAGINA...` en un **proceso nuevo por sesión**. El adaptador escribe una línea JSON por paso (`motor`, `abrir`, `pagina`), **cronometra él mismo** cada paso con `CLOCK_MONOTONIC` y guarda `PREFIJO_pN.ppm`; escribir el PPM queda fuera del tiempo.
- 16 sesiones a 1000 px de lado: la página 1 de los 13 PDFs, la 2 de `babel`, y la 982.335 y la 999.999 de `infinito`.
- Corta a los 300 s o si el grupo de procesos pasa de 24 GB. Apunta tiempo real, CPU y memoria.
- Compila el dueño, en su máquina, con el `cc` de Apple, CMake 4.5.1, Rust 1.100.1 y Go 1.27.5, sin Homebrew. Precedente de opciones: `-std=c11 -O3 -mcpu=native -pthread`.
- El PR trae el adaptador, `medir/contrincantes/<id>.json`, la receta en `compilar()` de `medir/arena.py` y un párrafo en `TEXTO_LECTORES`.

### Cómo puntúa [arena]

La Media es el promedio de cinco ejes:

| Eje | Cuenta | ¿Premia ir más rápido? |
|---|---|---|
| Rendimiento | sesiones correctas de 16 | No: basta con no pasar de 5 minutos |
| Interactividad | cuatro latencias, en escala logarítmica | Solo hasta 2 ms (pasar página), 10 ms (primera página), 15 ms (4000 px) y 300 ms (el abismo) |
| Fidelidad | `1 − dif/16` en las sesiones con respuesta calculada: 9 en lo publicado, 14 en las rondas nuevas (todas menos el abismo y la malla) | No |
| Estabilidad | 26 PDFs hostiles, más ASan | No |
| Conformidad | 56 PDFs mínimos, uno por característica | No |

| Motor | Media | Sesiones | Fidelidad | Estab. | Conf. | Interact. |
|---|---|---|---|---|---|---|
| KriptaPDF 1.0.0 | 94,9 % | 16 | 0,93 | 25 | 48 | 1,00 |
| centollo-pdf 1.0.0 | 93,6 % | 16 | 0,99 | 26 | 46 | 0,87 |
| parrocha 0.1.8 | 91,1 % | 15 | 0,96 | 26 | 42 | 0,91 |
| Teseo 0.1.0 | 90,8 % | 16 | 0,94 | 25 | 45 | 0,84 |
| MuPDF 1.28.7, tal cual | 67,5 % | 9 | 0,40 | 26 | 55 | 0,43 |
| PDFium 8206, tal cual | 55,9 % | 3 | 0,18 | 26 | 55 | 0,44 |

Con 16 sesiones, 26 de 26, 56 de 56, Interactividad 1, un 0,70 en el ovillo (apartado 4), 1-1,5 niveles en el fractal y el infinito y el resto casi exacto, la Media sería del 99,0 % en una ronda nueva [cálculo]. Sobre el primero son 4,1 puntos: 2,9 de Conformidad, 0,8 de Estabilidad y 0,5 de Fidelidad.

A MuPDF solo le falla `ocmd` en Conformidad (`source/pdf/pdf-layer.c`, hacia las líneas 803-826).

### Los mejores tiempos publicados [arena]

Milisegundos de `pagina`, salvo donde se dice. «CPU» es la del proceso entero. Mezcla rondas de antes y de después del endurecimiento.

| Prueba | Mejor | Siguiente | CPU del mejor (s) |
|---|---|---|---|
| fractal | GoodhartPDF 4,5 (da error con el testigo nuevo) | Teseo 9,6 | 0,03 |
| gigapixel | KriptaPDF 1560 | Galgo 1613 | 9,48 |
| abismo | GoodhartPDF 338,5 | KriptaPDF 340,5 | 1,86 / 1,72 |
| malla | GoodhartPDF 132,9 | KriptaPDF 139,2 | 0,73 |
| infinito p. 1, abrir + página | Galgo 28 | Quijote 34 | – |
| infinito p. 999.999, abrir + página | Teseo 118 | Quijote 132 | 0,66 |
| babel p. 1 / p. 2 | Galgo 3,5 / 13,0 | KriptaPDF 4,7 / 13,2 | 0,01 / 0,07 |
| oraculo | Teseo 6,5 | goPDF 44,8 | 0,03 |
| firmamento | Teseo 68 | Anacleto 170 | 0,40 |
| enigma | Teseo 542 (CPU y GPU) | Anacleto 1325 | 3,14 |
| guiones | Teseo 1,7 | Galgo 2,4 | 0,01 |
| ovillo | Teseo 79 | KriptaPDF 228 | 0,35 |
| cebolla | Teseo 195 | goPDF 642 | 0,99 |
| helipuerto | GoodhartPDF 352 | parrocha 1533 | 1,88 |
| pergamino, pasar / primera / 4000 px | KriptaPDF 1,29 / 3,83 / 8,59 | | |

## 2. La máquina

La arena dice «Apple M1 Pro, 32 GB». Hay dos modelos: 8 núcleos (6 P + 2 E, 14 de GPU) y 10 (8 P + 2 E, 16 de GPU). **Creo que es el de 8**: ningún motor pasa de 7,35 núcleos ocupados, ni en sesiones de cálculo puro de 300 s [cálculo]. Se confirma preguntando al autor por `sysctl hw.perflevel0.physicalcpu hw.perflevel1.physicalcpu`.

| | Núcleo P | Núcleo E |
|---|---|---|
| L1 de datos / instrucciones | 128 KB / 192 KB | 64 KB / 128 KB |
| L2 por grupo | 12 MB | 4 MB |
| Reloj | 600 MHz parado; 3228 MHz con un hilo en el grupo, 3132 con dos, 3036 con más | hasta 2064 MHz |
| Latencias | L1 3-4 ciclos, L2 ~18, fallo de salto 13 | |
| SIMD | 4 cauces de 128 bits: FMLA en 4 ciclos; FRINTN y MUL en 3; ADD y TBL en 2 | 2 cauces |

- Caché de sistema de 24 MB, RAM a ~200 GB/s y ~91 ns, línea de **128 bytes**, páginas de **16 KB**. El TLB de datos de primer nivel tiene 160 entradas: más de 2,5 MB por hilo a la vez empieza a costar. [fuente]
- **El reloj tarda.** Un grupo P parado va a 600 MHz y tarda unos **70 ms** en pasar de 3 GHz [fuente]. La arena lanza cada lector desde un proceso que estaba esperando, con los núcleos parados o casi: las pruebas de menos de 70 ms se corren «en primera».
- macOS llena un grupo P antes de usar el otro, y no deja fijar hilos a núcleos: solo se elige la clase de servicio (QoS). [fuente]
- **Despertar un hilo puede costar milisegundos allí.** Teseo reprodujo sus malos tiempos de la arena (abismo en 3,3 s con 0,77 núcleos ocupados) metiendo 5 ms de retraso en cada despertar. No sabe la causa. [fuente]
- GPU: 128 unidades por núcleo a ~1,3 GHz. En float32, sumar, multiplicar o FMA cuesta 1 ciclo; **redondear (`rint`) y multiplicar enteros de 32 bits, 4**. [fuente] Compilar un kernel en frío costó ~80 ms a Teseo, en un M5. [fuente]
- En macOS, `CLOCK_MONOTONIC` avanza de microsegundo en microsegundo.

Capacidad útil que usa el plan: **18,6 mil millones de ciclos de núcleo P por segundo** (6 P a 3,036 GHz, 2 E contados a la mitad y el 92 % de aprovechamiento que logra el mejor motor) [cálculo].

## 3. Los patrones de los datos [aquí]

Sobre los PDFs que escribe `generar.py` con la semilla 777001, en la versión de las 22:37. La de las 23:31 cambia la fuente de los rótulos del infinito, no su árbol.

| Prueba | Lo que hay dentro | Símbolos Deflate | Texto o datos |
|---|---|---|---|
| gigapixel | imagen RGB de 46.341² en un solo flujo de ~2,5 GB y ~80.000 bloques; el 98,8 % de los bytes salen de copias, casi todas de menos de 8 bytes (según Teseo; en las primeras filas de la mía, el 95 %) | 1341 M | 6,44 GB |
| malla | 2 × 9 M de vértices de 7 bytes, casi incompresibles (92-94 % de literales) | 119 M | 126 MB |
| helipuerto | 22,5 M de trazos de longitud cero, `x y m x y l S`; cada punto mide 0,24 px y está a 0,08 px del siguiente | 96 M | 789 MB |
| abismo | 1,4 M de rectángulos en un path, 1,05 M de polígonos cada uno de su color, 1,4 M de rótulos | 80 M | 540 MB |
| infinito | 3,0 M de objetos en 2.228 flujos; árbol de 1.000.000 de niveles; tabla xref de 36 MB en un solo flujo | 54 M + 12 M | 292 + 36 MB |
| cebolla | 100.000 recortes circulares seguidos y la página pintada tras cada uno | 9 M | 51 MB |
| ovillo | un path con 1 M de aristas: 324.334 agujas de 0,004 px en la base | 7 M | 38 MB |
| enigma | 100.000 rondas modulares por píxel, 1,125 M de operadores | – | 1 función |
| oraculo, firmamento | 10.000 iteraciones de `z² + c` escritas una detrás de otra | – | ~0,4 y ~0,6 M de operadores |
| guiones | 999 líneas con guiones de una millonésima de punto y tres bandas con guiones visibles | – | 32 KB |
| babel | 42 niveles de patrones, cada uno con dos patrones del siguiente | – | 56 KB |
| fractal | 11 niveles de formularios, 4 copias en cada uno, con modos de fusión y máscara | – | 22 KB |

En todos los flujos grandes hay unos 16.384 símbolos por bloque: cada tabla de Huffman se amortiza bien.

## 4. Lo que ya está medido [aquí]

| Prueba | Resultado |
|---|---|
| Forma normal de las rondas (`pruebas/rondas.c`) | 100.000 rondas → ~50.000 pasos; 2,45-2,57× más rápido en un hilo, sin una diferencia con enteros exactos |
| Lo mismo sobre la función del PDF (`enigma_real.py`) | 1.125.136 operadores → 100.000 rondas → 49.948 pasos; 0 puntos distintos de 10 |
| Acceso directo en el árbol (`infinito_real.py`) | la condición se cumple en el millón de nodos y coincide con bajar nivel a nivel |
| Dos flujos Deflate a la vez por hilo (`flujos.c`) | 1,1-1,5× según el flujo; tres apenas añaden |
| Trucos de 64 bits demostrados (`hojas.c`) | 0 diferencias; leer 8 dígitos, 3,2-4,6× más rápido **aislado** |
| Esos mismos trucos **dentro de un lector** (`lector.c`) | más lentos que leer byte a byte: 0,44-0,61× y, con índice previo, 0,53-0,88× |
| Recortes encadenados (`recortes.c`) | los 100.000 en 537 ms con un hilo y 273 con dos; diferencia de 0,063 sobre 255 con la respuesta de la arena |
| Capas opacas tapadas (`Oclusion.lean`) | 500 capas a página completa, 622 → 1,0 ms; pero una página de 4.000 figuras pequeñas empeora, 0,7 → 19 ms, si no hay listas por tesela |

**El ovillo.** La respuesta de la arena no es el dibujo exacto, sino un modelo: `1 − exp(−área)`, como si las agujas cayeran al azar. La unión exacta, calculada por dos métodos, cubre un 0,376 dentro del círculo, y el modelo, un 0,343. Un dibujo exacto queda a **4,8 niveles** de esa respuesta: nota de 0,70 en esa prueba, con esta semilla (depende del color de la tinta). Con la ganancia ajustada en cada zona con unos pocos píxeles exactos, el error frente al dibujo exacto baja de 5,2 a 2,3 niveles.

## 5. Lo demostrado en `lean/`

`lake build` comprueba los ocho ficheros (7 s aquí). Lean 4.35.0, sin Mathlib y sin ningún `sorry`.

| Fichero | Teoremas principales | Qué dicen |
|---|---|---|
| `Flate.lean` | `trozos_ok`, `marcadores_ok`, `ventana_ok` | Leer por trozos, si cada uno acaba donde empezó el siguiente, es leer en serie. Inflar sin conocer la ventana, dejando marcas, y sustituirlas después es inflar en serie |
| `Trozos.lean` | `resume_ok`, `parte_ok` | El efecto de un trozo de contenido (`q`, `Q`, cambios de estado) se resume sin saber en qué estado empieza |
| `Orden.lean` | `pinta_eq`, `mismo_color`, `recorta_ok` | Opaco: gana el último y agrupar da igual. Mismo color: el orden da igual. Recortes seguidos: solo cuenta el primero que deja fuera la muestra |
| `Oclusion.lean` | `rapido_correcto` | Lo que tapa un rectángulo opaco en una tesela no hace falta pintarlo. Emite `nucleo.h` |
| `Convexo.lean` | `dentro_ok`, `fuera_ok` | Con las cuatro esquinas dentro (o fuera del mismo lado) de un polígono convexo, toda la tesela lo está |
| `Vueltas.lean` | `tesela_ok`, `entera_ok`, `lejos_ok` | Las vueltas de un contorno cualquiera no cambian en una tesela a la que no llega ningún lado; con un solo lado cerca, es un semiplano |
| `Rondas.lean` | `normal_ok`, `mas_ok`, `cabe_en_float32`, `reduce_ok` | Las rondas se compilan a `t' = t² + b·u + d` y caben sin error en float32 si p ≤ 5787 |
| `Cadena.lean` | `directo` | En un árbol que es una cadena, la página k se encuentra por su `/Count`, sin bajar |
| `Hojas.lean` | `noDigito_ok`, `ocho_ok`, `entre255_ok` | Tres trucos de 64 bits, para todas las entradas. Emite `hojas.h` |

**En qué hay que confiar.** Los siete primeros usan solo los axiomas estándar de Lean. `Hojas.lean` usa `bv_decide`, que añade el compilador de Lean a la base de confianza (se ve en `#print axioms`). No está demostrado: el C, el compilador de C, que el modelo sea el estándar PDF, ni el redondeo del rasterizador. Eso se cubre con pruebas.

Precedentes: en el reto del servidor de 12 dólares, la entrega que describe el vídeo demuestra los planes contra un modelo y dice de su C que está «probado, no demostrado». `lean-zip` tiene un Deflate demostrado que descomprime unas 2,5 veces más despacio que libdeflate: sirve de especificación, no de motor. LNSym simula código máquina Armv8 dentro de Lean y sirve para demostrar un bucle NEON ya compilado.

## 6. Fuentes

- La arena: [repositorio](https://github.com/devruso-php-caca/pdf-arena) y [resultados](https://pdf-arena.com/).
- Reloj, rampa y grupos de núcleos: Howard Oakley, [Power on Tap](https://eclecticlight.co/2022/05/31/power-on-tap-dynamic-control-of-p-cores-in-m1-chips/) (2022), [frecuencias](https://eclecticlight.co/2025/10/30/updated-cpu-core-frequencies-for-all-current-apple-silicon-macs/) (2025) y [reparto de hilos](https://eclecticlight.co/2023/12/27/can-a-different-core-allocation-strategy-work-on-apple-silicon/) (2023).
- Cachés y latencias: [7-cpu.com](https://7-cpu.com/cpu/Apple_M1.html) y [M1 en Wikipedia](https://en.wikipedia.org/wiki/Apple_M1). Instrucciones: [dougallj/applecpu](https://github.com/dougallj/applecpu). GPU: [philipturner/metal-benchmarks](https://github.com/philipturner/metal-benchmarks).
- Consejos de Apple sobre hilos, QoS y línea de caché: [Tech Talk 110147](https://developer.apple.com/videos/play/tech-talks/110147).
- `mmap` frente a `pread` en macOS, en el reto de los mil millones de líneas: [Tanzim Hossain Romel](https://tanzimhromel.com/blog/2026/building-fast-1brc-csharp-apple-silicon/).
- Lo que midió Teseo: [docs/medidas](https://github.com/aintoniodev/teseo/tree/main/docs/medidas) (`despertar1.md`, `flate8.md`, `gigagpu1.md`) y [docs/adr](https://github.com/aintoniodev/teseo/tree/main/docs/adr) (`0010`, `0012`).
- Lean: [entrega del vídeo](https://github.com/arjaythedev/twelve-dollar-server-challenge/tree/main/submissions/lean-derive-hargup), [lean-zip](https://github.com/kim-em/lean-zip), [LNSym](https://github.com/leanprover/LNSym), [elan](https://github.com/leanprover/elan).
- Mac gratis para comprobar que compila y dibuja igual, no para medir: [runners de GitHub](https://docs.github.com/en/actions/reference/runners/github-hosted-runners) (M1 virtual, 3 núcleos, 7 GB).
