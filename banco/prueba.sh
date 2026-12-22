#!/usr/bin/env bash
# banco/prueba.sh: compila y, solo si compila, dibuja todo y lo compara con las respuestas y con los dibujos de la vez anterior.
set -euo pipefail
cd "$(dirname "$0")/.."; make 2>&1 | grep -E "error|warning: " || true; make -q
rm -rf .trabajo/sal-antes; cp -r .trabajo/sal .trabajo/sal-antes; python3 banco/fidelidad.py "$@"
for f in .trabajo/sal-antes/*.ppm; do cmp -s "$f" ".trabajo/sal/$(basename "$f")" || echo "cambia $(basename "$f")"; done
