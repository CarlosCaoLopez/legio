#!/usr/bin/env bash
# Comprueba los teoremas, rechaza atajos, escribe gen/ y falla si cambia respecto a lo guardado.
#   ./genera.sh            comprueba          ./genera.sh --escribe   actualiza gen/
set -euo pipefail
cd "$(dirname "$0")"
command -v lake > /dev/null || export PATH="$HOME/.elan/bin:$PATH"
lake="lake +$(cat lean/lean-toolchain)"
# Atajos prohibidos en las fuentes (los comentarios no cuentan: se quitan antes).
python3 - <<'P'
import re, sys, glob
mal = 0
for f in sorted(glob.glob('lean/*.lean')):
    s = open(f).read(); s = re.sub(r'/-.*?-/', lambda m: '\n' * m.group().count('\n'), s, flags=re.S); s = re.sub(r'--.*', '', s)
    for i, l in enumerate(s.split('\n'), 1):
        if re.search(r'\b(sorry|admit|native_decide|axiom|unsafe|implemented_by|extern)\b', l) and '#print axioms' not in l:
            print(f'{f}:{i}: {l.strip()}'); mal = 1
sys.exit(mal)
P
echo "== teoremas"
rm -rf lean/.lake/build/lib/lean                          # se comprueban todos otra vez: los avisos de axiomas salen al compilar
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT; mkdir "$t/gen"
(cd lean && $lake build 2>&1) > "$t/salida" || { cat "$t/salida"; exit 1; }
python3 - "$t/salida" <<'P'
import re, sys
s = open(sys.argv[1]).read(); buenos = {'propext', 'Classical.choice', 'Quot.sound'}; mal = n = 0
for nombre, ax in re.findall(r"'([^']+)' depends on axioms: \[([^\]]*)\]", s):
    n += 1; raros = {a.strip() for a in ax.split(',')} - buenos
    hojas = raros and all('_native.bv_decide' in a and nombre.startswith('Hojas.') for a in raros)   # bv_decide: solo en las hojas, y se dice
    print(f"  {nombre}: {'bv_decide' if hojas else 'bien' if not raros else 'AXIOMAS: ' + ', '.join(sorted(raros))}")
    mal |= bool(raros) and not hojas
n += len(re.findall(r"does not depend on any axioms", s))
print(f'{n} teoremas mirados'); sys.exit(mal or n < 15)
P
echo "== gen/"
(cd lean && $lake exe emisor "$t/gen" 2>&1) > "$t/salida" || { cat "$t/salida"; exit 1; }
if [ "${1:-}" = --escribe ]; then mkdir -p gen; cp "$t"/gen/*.h gen/; echo "gen/ escrito"; fi
diff -r "$t/gen" gen && echo "gen/ es lo que emite Lean: $(ls gen | tr '\n' ' ')"
