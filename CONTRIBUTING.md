# Contribuir a Legio

Muchísimas gracias por pararte a leer esto. Legio es un proyecto pequeño, y que estés pensando en contribuir no es algo que demos por hecho.

Lo mantiene una sola persona en su tiempo libre: una revisión puede tardar semanas.

## Preparar el entorno

```sh
git clone https://github.com/TU-USUARIO/legio && cd legio
git switch -c arregla-guiones-cortos
terceros/mupdf.sh .trabajo && make
./prueba.sh          # todo lo que no mide tiempo; tarda más de 10 minutos. Pide python3 con numpy, Pillow y cryptography, y zlib
./genera.sh          # solo si tocas lean/; pide elan
```

## Reglas del código

1. **Dibujar bien va antes que dibujar rápido.** Una ruta rápida comprueba su condición y, si no se cumple, sigue el camino normal. Trae un PDF que la rompa.
2. **Nada que reconozca ficheros:** ni nombres, ni semillas, ni comentarios del PDF.
3. **Correcto y rápido se demuestran por separado.** Un cambio de velocidad trae medidas alternadas de antes y después (`banco/tiempos.py`) y gana un 2 % o más.
4. Todo tamaño o índice que venga del PDF se comprueba antes de usarse.
5. C en `gnu17` y con el estilo del fichero que toques. `gen/` lo escribe Lean. En Lean, ni `sorry`, ni `axiom`, ni `native_decide`.
6. Se escribe en español, también en el código.

## Commits

[Conventional Commits](https://www.conventionalcommits.org/es/), con la descripción en español, en presente y sin punto final: `fix(inflar): comprueba el final del último trozo`.
El historial anterior a la 0.1.0 no sigue esta norma. Firma con `git commit -s`: así aceptas el [`DCO`](DCO). Se agradece también [GPG](docs/GPG_KEY.md).

## Pull requests

Hace falta el visto bueno de quien mantiene el proyecto. Un cambio está listo cuando:

- `./prueba.sh` acaba en «Todo pasa.», y hay una prueba nueva que falla sin el cambio;
- las fichas, las medidas y `CHANGELOG.md` están al día;
- si usa código de otros, `NOTICE` dice cuál y con qué licencia.
