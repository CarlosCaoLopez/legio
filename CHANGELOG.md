# Cambios

Formato de [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y [versiones semánticas](https://semver.org/lang/es/).

## [Sin publicar]

### Added

- Ruta `tinta`: los trazos finos de decenas de miles de subcaminos se suman en una rejilla de enteros por hilo, con cualquier matriz. Los rectángulos girados no tenían atajo, y guardar sus lados gastaba el doble de memoria.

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
