#!/usr/bin/env python3
"""¿Sale siempre el mismo dibujo?   banco/repite.py BINARIO [-n 4] PDF...   Repite con todos los hilos y compara también con uno solo."""
import argparse, glob, hashlib, os, subprocess, sys, tempfile
p = argparse.ArgumentParser(); p.add_argument('b'); p.add_argument('pdfs', nargs='+'); p.add_argument('-n', type=int, default=4); p.add_argument('--lado', type=int, default=600); p.add_argument('--uno', action='store_true', help='también con un hilo')
o = p.parse_args(); mal = 0
def firma(f, hilos):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([os.path.abspath(o.b), f, str(o.lado), f'{t}/x', '1'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, env={**os.environ, 'MOTOR_PLAZO': '20', **hilos})
        return [hashlib.md5(open(g, 'rb').read()).hexdigest() for g in sorted(glob.glob(f'{t}/x*'))]
for f in o.pdfs:
    v = [firma(f, {}) for _ in range(o.n)] + ([firma(f, {'MOTOR_HILOS': '1'})] if o.uno else [])
    k = len({str(x) for x in v}); mal += k > 1
    if k > 1: print(f'{os.path.basename(f)}: {k} dibujos distintos', flush=True)
print(f'{len(o.pdfs)} PDFs, {mal} no se repiten'); sys.exit(1 if mal else 0)
