#!/usr/bin/env bash
# El banco de la arena sobre una copia de su repositorio, con nuestro binario. No toca ../pdf-arena.
#   banco/arena.sh copia                      clona ../pdf-arena en .trabajo/arena (o la actualiza)
#   banco/arena.sh pdfs [SEMILLA]             genera los PDFs de la prueba, los conformes y los hostiles
#   banco/arena.sh medir|conformidad|estabilidad|asan|interactividad [opciones de la arena]
#   LECTOR=mupdf banco/arena.sh medir         mide otro lector ya compilado en la copia
set -euo pipefail
aqui=$(cd "$(dirname "$0")/.." && pwd); copia=${ARENA:-$aqui/.trabajo/arena}; L=${LECTOR:-legio}
que=${1:?uso: arena.sh copia|pdfs|medir|conformidad|estabilidad|asan|interactividad}; shift
case $que in copia) if [ -d "$copia/.git" ]; then git -C "$copia" pull --ff-only; else o=$aqui/../pdf-arena; [ -d "$o/.git" ] || o=https://github.com/devruso-php-caca/pdf-arena.git; git clone "$o" "$copia"; fi; exit;; esac
mkdir -p "$copia/lectores/bin" "$copia/lectores/bin-asan"
if [ "$L" = legio ]; then
  cp "$aqui/adaptador/legio.json" "$copia/medir/contrincantes/legio.json"
  [ ! -f "$aqui/legio" ] || cp "$aqui/legio" "$copia/lectores/bin/legio"
  [ ! -f "$aqui/legio-asan" ] || cp "$aqui/legio-asan" "$copia/lectores/bin-asan/legio"
fi
cd "$copia"
case $que in
  pdfs) s=${1:-777001}; python3 generar.py todos --semilla "$s"; python3 conforme.py todos; python3 hostil.py todos;;
  medir|conformidad|estabilidad|interactividad) f=$que; [ "$que" != medir ] || f=arena; python3 "medir/$f.py" medir --lectores "$L" "$@";;
  asan) python3 medir/estabilidad.py medir --asan --lectores "$L" "$@";;
  *) echo "no sé qué es $que" >&2; exit 2;;
esac
