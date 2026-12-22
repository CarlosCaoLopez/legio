#!/usr/bin/env python3
"""¿Dibujan lo mismo dos binarios?   banco/compara.py A B [--lado 1000] [--pagina 1] PDF...   Sale 1 si algún píxel se separa más de --tope."""
import argparse, glob, os, subprocess, sys, tempfile
import numpy as np
from PIL import Image
p = argparse.ArgumentParser(); p.add_argument('a'); p.add_argument('b'); p.add_argument('pdfs', nargs='+')
p.add_argument('--lado', type=int, default=1000); p.add_argument('--pagina', type=int, default=1); p.add_argument('--tope', type=int, default=1)
o = p.parse_args(); Image.MAX_IMAGE_PIXELS = None; mal = iguales = 0
for f in o.pdfs:
    with tempfile.TemporaryDirectory() as t:
        im = []
        for k, b in (('a', o.a), ('b', o.b)):
            subprocess.run([os.path.abspath(b), f, str(o.lado), f'{t}/{k}', str(o.pagina)], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            g = glob.glob(f'{t}/{k}*'); im.append(np.asarray(Image.open(g[0])).astype(int) if g else None)
    n = os.path.basename(f)
    if (im[0] is None) != (im[1] is None): print(n, 'FALTA uno'); mal += 1
    elif im[0] is None or np.array_equal(*im): iguales += 1
    else:
        e = abs(im[0] - im[1]); mal += e.max() > o.tope; print(f'{n}: {int((e > 0).sum())} bytes distintos, máximo {e.max()}, media {e.mean():.5f}')
print(f'{len(o.pdfs)} PDFs, {iguales} iguales, {mal} se separan más de {o.tope}'); sys.exit(1 if mal else 0)
