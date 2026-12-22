# Legio

[![Pruebas](https://github.com/CarlosCaoLopez/legio/actions/workflows/test.yml/badge.svg)](https://github.com/CarlosCaoLopez/legio/actions/workflows/test.yml)
[![Licencia: AGPL-3.0](https://img.shields.io/badge/licencia-AGPL--3.0-blue.svg)](LICENSE)

Legio dibuja páginas de PDF deprisa, también las que atragantan a otros lectores: contenidos de cientos de megas, un millón de páginas o millones de trazos.

Es un motor en C con rutas rápidas que comprueban su condición antes de usarse; parte de esas condiciones están demostradas en Lean 4. Para lo que no entiende, tiene
MuPDF de reserva. Nació para [pdf-arena](https://github.com/devruso-php-caca/pdf-arena). Es un motor de línea de órdenes, no un visor con ventana.

## Empezar

Hacen falta un compilador de C, `make`, `patch` y `curl`.

```sh
git clone https://github.com/CarlosCaoLopez/legio && cd legio
terceros/mupdf.sh .trabajo         # baja MuPDF 1.28.7, comprueba su SHA-256, aplica los parches y lo compila
make                               # deja ./legio
./legio fichero.pdf 1000 salida 1  # página 1, lado largo de 1000 px, en salida_p1.ppm
```

Varias páginas a la vez: `./legio fichero.pdf 1000 salida 1 2 14`. Por la salida estándar va una línea JSON por paso, con su tiempo:

```
{"paso":"motor","nombre":"Legio","version":"0.1.0"}
{"paso":"abrir","s":0.000217,"paginas":14}
{"paso":"pagina","n":1,"s":0.017264,"pt":[612.000,792.000],"px":[1082,1400]}
```

## Cómo funciona

```
fichero.pdf ─► MuPDF: objetos, fuentes ─► leer según se infla ─► lista de dibujo ─► pintar por bandas ─► imagen
                                           (varios hilos)          (rutas/)          (varios hilos)
                                                  │ algo que no se entiende
                                                  └──────────────► reserva: lo dibuja MuPDF
```

- `motor/`: lector, lista de dibujo, pintado, funciones, capas y reserva. `rutas/`: las rutas, cada una con su `FICHA.md`.
- `lean/`: los teoremas y el emisor. `gen/`: C escrito por Lean; no se toca a mano.
- `banco/` y `pruebas/`: la arena sobre una copia, mutaciones, corpus ajeno, tiempos y los PDFs que rompen cada condición. `medidas/`: lo medido, también lo que no sirvió.

## Configuración

| Variable | Qué hace |
|---|---|
| `MOTOR_HILOS=n` | Cuántos hilos; por defecto, todos |
| `MOTOR_PLAZO=s` | Segundos antes de rendirse |
| `MOTOR_CRONICA=1` | Cuenta qué ruta salta y por qué |
| `MOTOR_SIN=puntos,rondas,…` | Apaga rutas |
| `MOTOR_RESERVA=1` | Lo dibuja todo MuPDF |

## Dónde se ha probado

| Sistema | Estado |
|---|---|
| Linux x86-64, gcc 13 (Ryzen 7 4800HS) | Pruebas completas y tiempos: [`medidas/resultado.md`](medidas/resultado.md) |
| macOS, Apple Silicon | Solo en la integración continua, sin medir tiempos |
| Windows | Sin probar |

## Si algo falla

- **`libmupdf.a` no existe:** falta `terceros/mupdf.sh .trabajo`.
- **`Illegal instruction`:** se compila para el procesador de la máquina. En otra, `make limpia && make CPU=-march=x86-64-v2`; MuPDF también hay que recompilarlo allí.
- **Una página sale distinta de otro lector:** prueba con `MOTOR_RESERVA=1`. Si así cambia, es fallo nuestro: abre una incidencia.

## Límites

El dibujo es aproximado: la cobertura son 16 líneas por fila. Lean demuestra que algunos planes equivalen a su modelo; que el modelo sea PDF lo dicen las pruebas.

## Más

[Cómo contribuir](CONTRIBUTING.md) · [Seguridad](SECURITY.md) · [Cambios](CHANGELOG.md) · [Decisiones](docs/ARCHITECTURE_DECISIONS.md) ·
[Preguntas y fallos](https://github.com/CarlosCaoLopez/legio/issues)

Licencia AGPL-3.0, por MuPDF, y **sin ninguna garantía**: ver [`LICENSE`](LICENSE), [`NOTICE`](NOTICE) y [`docs/COMPONENTS_LICENSE.md`](docs/COMPONENTS_LICENSE.md).
Escrito con ayuda de Claude (Claude Code).
