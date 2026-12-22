# Cambios

Formato de [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y [versiones semánticas](https://semver.org/lang/es/).

## [Sin publicar]

### Fixed

- Un tramo sin números sumaba cero a un puntero nulo. No cambiaba el dibujo, pero UBSan avisaba en macOS y la batería fallaba allí.

## [0.1.0] - 2026-12-22

Primera versión pública.

### Added

- Motor propio en C que lee el contenido según se descomprime y pinta por bandas con todos los hilos, porque en los PDFs enormes esperar a cada paso era lo que más tardaba.
- Rutas rápidas para puntos, rondas modulares, recortes encadenados, árboles de páginas en cadena, agujas, mallas, mosaicos y guiones diminutos. Cada una comprueba su condición.
- Teoremas en Lean 4 para parte de esas condiciones, para poder optimizar sin perder la corrección.
- MuPDF 1.28.7 de reserva, para que lo que no se entiende se dibuje igualmente.

### Security

- Cinco parches a MuPDF: desbordamientos de enteros en imágenes, números largos y avisos, y una fuente rota que se reintentaba un millón de veces.

[Sin publicar]: https://github.com/CarlosCaoLopez/legio/compare/v0.1.0...HEAD
[0.1.0]: https://github.com/CarlosCaoLopez/legio/releases/tag/v0.1.0
