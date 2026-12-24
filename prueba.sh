#!/usr/bin/env bash
# Todo lo que no mide tiempo. En un clon limpio: ./genera.sh && ./prueba.sh
#   ./prueba.sh           lo de cada commit          ./prueba.sh todo      además 1.000 mutaciones, 20 semillas y la estabilidad de la arena
#   ARENA=carpeta         usa esa copia de la arena; si no, .trabajo/arena (de ../pdf-arena si está; si no, de GitHub)
# Necesita cc, make, python3 con numpy y Pillow, zlib, curl y patch.
set -euo pipefail
cd "$(dirname "$0")"; export PYTHONDONTWRITEBYTECODE=1; t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
dice() { printf '\n== %s\n' "$*"; }
corre() { "$@" > "$t/s" || { cat "$t/s"; exit 1; }; tail -1 "$t/s"; }   # si falla, se enseña todo
S="-O1 -g -std=gnu17 -Wall -Wextra -pthread -D_GNU_SOURCE -ffp-contract=off -fno-math-errno -fno-trapping-math"
case $(uname -sm) in "Darwin arm64") cpu=-mcpu=apple-m1;; *) cpu=-march=native;; esac
dice "MuPDF y el motor, normal y con ASan y UBSan"
terceros/mupdf.sh .trabajo > "$t/mupdf" 2>&1 || { tail -30 "$t/mupdf"; exit 1; }
ASAN=1 terceros/mupdf.sh .trabajo > "$t/mupdf" 2>&1 || { tail -30 "$t/mupdf"; exit 1; }
make -s; make -s asan
dice "En el código del motor no hay nada que reconozca los ficheros"
if grep -rniE --include=*.c --include=*.h 'singularidad|semilla|fractal|gigapixel|abismo|babel|or[aá]culo|firmamento|enigma|ovillo|cebolla|pergamino|helipuerto|generar\.py|%ronda|\bpluma\b' motor rutas gen adaptador/principal.c; then exit 1; fi   # con `!` y set -e no fallaría
echo "nada"
dice "Hojas y rondas emitidas por Lean"
cp gen/hojas.h pruebas/hojas.h; cc -O3 $cpu -Wall -Wextra pruebas/hojas.c -o "$t/hojas" -lm; "$t/hojas" | head -1 | tee "$t/h"; grep -q ': 0$' "$t/h"
dice "Inflar por trozos contra zlib, con flujos estropeados"
cc $S -fsanitize=address,undefined -fno-sanitize-recover=undefined pruebas/inflar_prueba.c motor/inflar.c motor/hilos.c -o "$t/inflar" -lz -lm; "$t/inflar" -m "${MUTACIONES_Z:-10000}" 7
dice "El predictor de imagen por tramos, contra una cuenta en serie"
cc $S -fsanitize=address,undefined -fno-sanitize-recover=undefined pruebas/predictor_prueba.c rutas/imagen/predictor.c motor/inflar.c motor/hilos.c -o "$t/predictor" -lz -lm; "$t/predictor" "${IMAGENES_P:-300}" 7
dice "JBIG2: lo que añade nuestro parche a jbig2dec, y flujos estropeados"
j=.trabajo/mupdf-1.28.7-source/thirdparty/jbig2dec
cc -O1 -g -std=gnu17 -w -DHAVE_STDINT_H -I$j -fsanitize=address,undefined -fno-sanitize=shift,nonnull-attribute -fno-sanitize-recover=undefined pruebas/jbig2_prueba.c $(ls $j/jbig2*.c | grep -vE 'jbig2dec\.c|image_p[nb][gm]\.c') -o "$t/jbig2"
"$t/jbig2" pruebas/jbig2/imagen.pbm "${MUTACIONES_J:-2000}" 7 pruebas/jbig2/*.jb2
dice "Leer por el índice de palabras contra leer byte a byte"
for v in indice portable llano; do
    case $v in indice) d=;; portable) d=-DSIN_SSE;; llano) d=-DSIN_INDICE;; esac
    cc $S $cpu -fsanitize=address,undefined -fno-sanitize-recover=undefined $d $(for x in lee_contenido lee_partes suelta_lexico lee_numero ORDEN_TROZO sitio_losa sitio_mota; do echo "-D$x=${x}_$v"; done) -c motor/orden.c -o "$t/orden_$v.o"
done
cc $S -fsanitize=address,undefined -fno-sanitize-recover=undefined pruebas/lectura.c "$t"/orden_*.o motor/inflar.c motor/hilos.c -o "$t/lectura" -lm; "$t/lectura" "${LECTURAS:-60000}" 5
dice "PDFs que rompen cada condición"
python3 pruebas/rotos.py --guarda | tee "$t/r" | tail -1   # sale con error si hay alguno mal: pipefail
python3 pruebas/rotos.py --memoria --binario ./legio-asan > "$t/r" || { cat "$t/r"; exit 1; }; tail -1 "$t/r"
dice "Ficheros de más de 2 y de 4 GiB"
python3 pruebas/enorme.py ./legio
python3 pruebas/numeros.py ./legio
dice "Lo que traen los ficheros de verdad: estructura rota, imágenes ilegibles y fuentes que faltan"
corre python3 pruebas/reales.py ./legio; corre python3 pruebas/reales.py ./legio-asan
dice "ISO 32000: un caso por cada cosa que cambia el dibujo"
corre python3 pruebas/norma.py ./legio; corre python3 pruebas/norma.py ./legio-asan
dice "Lo que se comparte entre páginas"
corre python3 pruebas/paginas.py ./legio; corre python3 pruebas/paginas.py ./legio-asan
dice "Leer el contenido según se infla"
corre python3 pruebas/corrido.py ./legio; corre python3 pruebas/corrido.py ./legio-asan
MOTOR_CORRIDO=1 corre python3 pruebas/rotos.py; MOTOR_CORRIDO=1 corre python3 pruebas/rotos.py --memoria --binario ./legio-asan
dice "La arena: conformidad"
[ -d "${ARENA:-.trabajo/arena}" ] || banco/arena.sh copia > /dev/null 2>&1
(cd "${ARENA:-.trabajo/arena}" && python3 conforme.py todos > /dev/null && python3 hostil.py todos > /dev/null)
banco/arena.sh conformidad > "$t/c"
awk '$1 == "legio" { n++; if ($3 == "bien") b++; else print } END { print b " de " n; exit !(n >= 56 && b == n) }' "$t/c"
dice "El mismo dibujo escrito de otra forma, y sin rutas"
n=2; [ "${1:-}" != todo ] || n=20
python3 banco/metamorfico.py --semillas "$n" | tail -1 | tee "$t/m"; grep -q " 0 fallos" "$t/m"
dice "Mutaciones con ASan y UBSan"
n=100; [ "${1:-}" != todo ] || n=1000
python3 banco/mutaciones.py -n "$n" --semilla "${SEMILLA_MUTACIONES:-3}" | tail -3
if [ "${1:-}" = todo ]; then dice "Estabilidad de la arena, con ASan"; banco/arena.sh asan | tail -4; fi
printf '\nTodo pasa.\n'
