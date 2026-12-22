#!/usr/bin/env python3
"""Dos binarios dibujan distinto: ¿cuál se parece más a MuPDF a 4 veces el tamaño, reducido?   banco/arbitro.py A B [--lado 600] PDF..."""
import argparse, os, subprocess, sys, tempfile
import numpy as np
p = argparse.ArgumentParser(); p.add_argument('a'); p.add_argument('b'); p.add_argument('pdfs', nargs='+'); p.add_argument('--lado', type=int, default=600); o = p.parse_args(); K = 4
def dibuja(b, f, lado, **env):
    with tempfile.TemporaryDirectory() as t:
        subprocess.run([os.path.abspath(b), f, str(lado), t + '/x', '1'], capture_output=True, env={**os.environ, 'MOTOR_PLAZO': '60', **env})
        try: d = open(t + '/x_p1.ppm', 'rb').read()
        except FileNotFoundError: return None
        w, h = map(int, d.split(b'\n', 3)[1].split()); return np.frombuffer(d[-w * h * 3:], np.uint8).reshape(h, w, 3).astype(float)
peor = 0
for f in o.pdfs:
    a, b, m = dibuja(o.a, f, o.lado), dibuja(o.b, f, o.lado), dibuja(o.b, f, o.lado * K, MOTOR_RESERVA='1')
    if a is None or b is None or m is None: print(f'{os.path.basename(f)}: sin dibujo'); continue
    h, w = min(a.shape[0], m.shape[0] // K), min(a.shape[1], m.shape[1] // K); m = m[:h * K, :w * K].reshape(h, K, w, K, 3).mean((1, 3)); a, b = a[:h, :w], b[:h, :w]
    x, y = abs(a - m).mean(), abs(b - m).mean(); z = abs(a - b).max(2) > 1; u, v = (abs(a - m)[z].mean(), abs(b - m)[z].mean()) if z.any() else (0, 0); peor += v > u
    print(f'{os.path.basename(f):50s} toda la página {x:.3f} -> {y:.3f}   donde cambian ({z.sum()} px) {u:.2f} -> {v:.2f}{"   PEOR" if v > u else ""}', flush=True)
print(f'{len(o.pdfs)} PDFs, {peor} peor')
