# Cambios

Formato de [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y [versiones semánticas](https://semver.org/lang/es/).

## [0.2.1] - 2026-12-24

### Fixed

- Una expresión de visibilidad de capas que se contiene a sí misma muchas veces ya no se cuelga: hay un tope de visitas, no solo de profundidad.

## [0.2.0] - 2026-12-24

### Added

- Ruta `imagen`: admite el predictor PNG (los cinco filtros de fila) y el TIFF. Antes esas imágenes iban a la reserva, que en las de miles de millones de píxeles tarda decenas de segundos.
- Ruta `vuelo`: en una página enorme, el hilo que infla y lee un trozo convierte ya en cobertura los rellenos, trazos y letras diminutos, y no guarda sus órdenes.
- Ruta `tinta`: los trazos finos de decenas de miles de subcaminos se suman en una rejilla de enteros por hilo, con cualquier matriz. Los rectángulos girados no tenían atajo, y guardar sus lados gastaba el doble de memoria.
- La ruta `recortes` admite cualquier contorno de 64 lados o menos, no solo círculos. Uno cóncavo en medio cortaba la cadena y el resto se pintaba recorte a recorte.

### Fixed

- JBIG2: se dibujan las regiones intermedias, los diccionarios que heredan contextos y el refinamiento con Huffman, y no se dibuja un flujo con cabecera de fichero, que la norma no admite en un PDF.
- Un recorte o relleno con un lado horizontal que cruza la página con los dos extremos fuera podía desaparecer o llenarlo todo: la caja de lo visible no contaba con ese lado.
- Según la norma: una tinta `/None` no pinta, `true`, `false` y `round` en las funciones de tipo 4, la lista de modos de fusión usa el primero que se conoce, y se pintan los campos y los enlaces que traen apariencia. Lo comprueba `pruebas/norma.py`, con 430 casos.
- Guiones de largo cero: se perdía el que cae justo al empezar la línea, y con remate cuadrado no salía ninguno. Una línea que acaba repitiendo su último punto perdía el remate final.
- PDFs hostiles: ya no se cuelgan una función tipo 4 con muchos caminos por el mismo grafo, los tramos tipo 3 que comparten listas ni los puntos que cambian de grosor en cada trazo; y un contenido en más de unos 16.000 flujos pequeños se dibuja entero.
- Estructura estropeada: se abre un PDF cuya raíz de páginas es la propia página, o cuya tabla xref no lleva a ella, y un /Length corto ya no corta la imagen.
- Imágenes: se leen los JBIG2 con segmentos que nombran a 5 o más, y una imagen ilegible no se pinta de negro.
- Dibujo: un sombreado con una función inválida no se pinta, lo que un formulario deja a medias no recorta lo siguiente, y la función de una máscara de alfa vale también fuera de su grupo.
- Fuentes: si el PDF no trae una, o la trae rota, en macOS se usa la del sistema que se llama igual. También se reconocen los glifos nombrados por su número.

### Changed

- El contenido se lee por palabras y no byte a byte: los saltos mal adivinados eran lo que más tardaba en las páginas enormes.
- Buscar dónde empieza un bloque comprimido mira 44 posiciones a la vez. Casi todas son falsas, y se perdía el tiempo en ellas.
- Al inflar por trozos se guardan las copias y no el texto a medias: ocupaba el doble de lo inflado y tenía que ir a la memoria y volver.

## [0.1.1] - 2026-12-23

### Fixed

- Un tramo sin números sumaba cero a un puntero nulo. No cambiaba el dibujo, pero el UBSan de Apple avisaba y la batería fallaba en macOS.

### Changed

- `prueba.sh` enseña qué caso falla, y no solo cuántos.

## [0.1.0] - 2026-12-22

Primera versión pública.

### Added

- Motor propio en C que lee el contenido según se descomprime y pinta por bandas con todos los hilos, porque en los PDFs enormes esperar a cada paso era lo que más tardaba.
- Rutas rápidas para puntos, rondas modulares, recortes encadenados, árboles de páginas en cadena, agujas, mallas, mosaicos y guiones diminutos. Cada una comprueba su condición.
- Teoremas en Lean 4 para parte de esas condiciones, para poder optimizar sin perder la corrección.
- MuPDF 1.28.7 de reserva, para que lo que no se entiende se dibuje igualmente.

### Security

- Cinco parches a MuPDF: desbordamientos de enteros en imágenes, números largos y avisos, y una fuente rota que se reintentaba un millón de veces.

[Sin publicar]: https://github.com/CarlosCaoLopez/legio/compare/v0.1.1...HEAD
[0.1.1]: https://github.com/CarlosCaoLopez/legio/compare/v0.1.0...v0.1.1
[0.1.0]: https://github.com/CarlosCaoLopez/legio/releases/tag/v0.1.0
