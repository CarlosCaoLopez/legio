#!/usr/bin/env bash
# Fase 7: semillas que no se han usado para ajustar nada, a tamaño real y con su respuesta calculada. Unos 25 minutos por semilla.
#   banco/reservadas.sh 900001 900002 ...      deja una tabla por semilla en medidas/reservadas.txt
set -euo pipefail
aqui=$(cd "$(dirname "$0")/.." && pwd); c=$aqui/.trabajo/arena-res; cd "$aqui"
[ -d "$c" ] || git clone -q "$aqui/.trabajo/arena" "$c"
for s in "$@"; do
  rm -rf "$c/out"; (cd "$c" && python3 generar.py todos --semilla "$s" > /dev/null && python3 medir/referencia.py > "$c/ref.txt" 2>&1) || { echo "semilla $s: no se ha podido generar"; tail -3 "$c/ref.txt"; exit 1; }
  { echo "== semilla $s, $(git rev-parse --short HEAD)"; python3 banco/fidelidad.py --arena "$c" --sal .trabajo/sal-res; } | tee -a medidas/reservadas.txt
done
rm -rf "$c/out"
