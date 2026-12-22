#!/usr/bin/env python3
"""Compara los dibujos con las respuestas calculadas de la arena y pasa sus testigos.

  banco/fidelidad.py [--binario ./legio] [--arena .trabajo/arena] [--sal .trabajo/sal] [caso ...]

Antes: banco/arena.sh pdfs y `python3 medir/referencia.py` en la copia. Nota de cada sesión: 1 - dif/16.
"""
import argparse
import json
import os
import subprocess
import sys
import time

p = argparse.ArgumentParser()
p.add_argument('--binario', default='./legio')
p.add_argument('--arena', default='.trabajo/arena')
p.add_argument('--sal', default='.trabajo/sal')
p.add_argument('--no-dibujes', action='store_true')
p.add_argument('casos', nargs='*')
a = p.parse_args()
a.binario, a.sal = os.path.abspath(a.binario), os.path.abspath(a.sal)
os.makedirs(a.sal, exist_ok=True)
os.chdir(a.arena)
sys.path.insert(0, 'medir')
import arena  # noqa: E402

peor, suma, k = 0, 0, 0
for pdf, nombre, pags in arena.SESIONES:
    if a.casos and pdf not in a.casos:
        continue
    ruta, pre = f'out/singularidad_{pdf}.pdf', f'{a.sal}/{pdf}'
    s, real, sem = [], 0, arena.semilla_de(pdf)
    lado = arena.LADO = arena._generar().lado_ronda(sem)     # 992 o 1008 según la ronda; 1000 en las de antes
    if not a.no_dibujes:
        for n in pags:
            if os.path.exists(f'{pre}_p{n}.ppm'): os.remove(f'{pre}_p{n}.ppm')
        t = time.time()
        r = subprocess.run([a.binario, ruta, str(lado), pre, *map(str, pags)], capture_output=True, text=True)
        real = time.time() - t
        s = [json.loads(x) for x in r.stdout.splitlines()]
    for n in pags:
        img = f'{pre}_p{n}.ppm'
        if not os.path.exists(img):
            print(f'{pdf:11} p{n:<7} SIN IMAGEN (sale {r.returncode if not a.no_dibujes else "-"})', flush=True); k += 1; peor = 255; continue
        d = arena.diferencia(img, pdf, n, sem)
        t = next((f"{x['s'] * 1e3:8.1f} ms" for x in s if x.get('n') == n and 's' in x), '       ERROR' if s else '')
        f = getattr(arena, f'testigo_{pdf}', None)
        w = f(arena.leer_ppm(img), sem) if f and n < 3 else None
        print(f'{pdf:11} p{n:<7} {t}  real {real:6.2f} s  dif {"-" if d is None else d:>6}  nota {"-" if d is None else round(max(0, 1 - d / 16), 3):>6}  testigo: {w or "bien" if f and n < 3 else "-"}', flush=True)
        if d is not None:
            suma += max(0, 1 - d / 16); k += 1; peor = max(peor, d)
if k:
    print(f'Fidelidad {suma / k:.4f} en {k} sesiones; la peor diferencia, {peor}')
