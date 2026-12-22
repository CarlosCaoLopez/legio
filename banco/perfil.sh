#!/usr/bin/env bash
# banco/perfil.sh ORDEN...   reparte el tiempo de CPU por función (muestreo de 1 ms)
aqui=$(cd "$(dirname "$0")/.." && pwd); t=$aqui/.trabajo/perfil; mkdir -p "$t"
[ -f "$t/perfil.so" ] || cc -shared -fPIC -O2 "$aqui/banco/perfil.c" -o "$t/perfil.so"
PERFIL_SAL=$t/pc.txt LD_PRELOAD=$t/perfil.so "$@" > /dev/null 2>&1
python3 - "$1" "$t/pc.txt" <<'P'
import subprocess, sys, bisect, collections
s = sorted((int(l.split()[0], 16), l.split()[2]) for l in subprocess.run(['nm', sys.argv[1]], capture_output=True, text=True).stdout.splitlines() if len(l.split()) == 3 and l.split()[1] in 'tTwW')
d = [a for a, _ in s]; c = collections.Counter(); n = 0
for l in open(sys.argv[2]):
    a = int(l, 16); i = bisect.bisect(d, a) - 1; n += 1; c[s[i][1] if 0 <= i and a < d[-1] + 65536 else '(biblioteca o núcleo)'] += 1
print(n, 'muestras'); [print(f'{100 * v / n:5.1f} %  {k}') for k, v in c.most_common(12)]
P
