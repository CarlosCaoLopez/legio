#!/usr/bin/env python3
"""Las tres latencias del pergamino, como las toma la arena, alternando binarios: pasar página (mediana de la 2 a la 12), saltar (la 1) y ampliar (4000 px).

    python3 banco/inter.py [-n 15] A B ...
"""
import argparse, json, os, statistics as st, subprocess, sys, tempfile
p = argparse.ArgumentParser(); p.add_argument('-n', type=int, default=15); p.add_argument('b', nargs='+'); o = p.parse_args()
AQUI = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); PDF = f'{AQUI}/.trabajo/arena/out/singularidad_pergamino.pdf'
r = {b: ([], [], []) for b in o.b}
with tempfile.TemporaryDirectory() as t:
    def pag(b, lado, ps):
        s = subprocess.run([os.path.abspath(b), PDF, str(lado), f'{t}/x', *map(str, ps)], capture_output=True, text=True).stdout
        return [1000 * d['s'] for d in map(json.loads, s.splitlines()) if d.get('paso') == 'pagina']
    for _ in range(o.n):
        for b in o.b:
            v = pag(b, 1000, range(1, 13)); r[b][0].append(st.median(v[1:])); r[b][1].append(v[0]); r[b][2].append(pag(b, 4000, [1])[0])
for b, x in r.items(): print(f'{b:28s}', '  '.join(f'{n} {min(v):6.2f} / {st.median(v):6.2f}' for n, v in zip(('pasar', 'saltar', 'ampliar'), x)), ' ms (mín / mediana)')
