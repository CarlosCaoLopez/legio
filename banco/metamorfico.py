#!/usr/bin/env python3
"""El mismo dibujo escrito de otra forma tiene que salir igual; y con cada ruta apagada, también.

  banco/metamorfico.py [--binario ./legio] [--semillas 20] [--desde 1] [--tope 1.0] [caso ...]

Compara dos escrituras del mismo dibujo entre sí, y una de ellas con todas las rutas apagadas, y con otro lector si se da (--otro).
"""
import argparse
import os
import subprocess
import sys
import tempfile

import numpy as np

import mini

p = argparse.ArgumentParser()
p.add_argument('--binario', default='./legio')
p.add_argument('--otro', help='un adaptador más con el que comparar (sin exigir nada: solo se enseña)')
p.add_argument('--semillas', type=int, default=20)
p.add_argument('--desde', type=int, default=1)
p.add_argument('--lado', default='500')
p.add_argument('--tope', type=float, default=1.6, help='diferencia media máxima, en niveles de 0 a 255')
p.add_argument('casos', nargs='*')
a = p.parse_args()
SIN = 'puntos,rondas,recortes,cadena,agujas,bucle,texturas,trozos,corrido,tinta'


def dibuja(exe, pdf, sal, pags, sin=''):
    r = subprocess.run([os.path.abspath(exe), pdf, a.lado, sal, *map(str, pags)], capture_output=True, text=True, env={**os.environ, 'MOTOR_SIN': sin, 'MOTOR_CRONICA': '1'}, timeout=900)
    ims = []
    for n in pags:
        if not os.path.exists(f'{sal}_p{n}.ppm'):
            return ims, True
        with open(f'{sal}_p{n}.ppm', 'rb') as f:
            d = f.read()
        c = d.split(b'\n', 3) if d[3:4] != b'#' else None
        w, h = map(int, c[1].split())
        ims.append(np.frombuffer(d[-w * h * 3:], np.uint8).reshape(h, w, 3).astype(np.int16))
    return ims, 'a la reserva' in r.stderr


def dif(x, y):                 # un píxel de más o de menos en el lado corto es redondeo de cada lector
    return max((float(np.abs(i[:h, :w] - j[:h, :w]).mean()) for i, j in zip(x, y) for h, w in [np.minimum(i.shape[:2], j.shape[:2])]), default=float('nan'))


mal, peor = 0, {}
with tempfile.TemporaryDirectory() as t:
    for s in range(a.desde, a.desde + a.semillas):
        for c in a.casos or mini.CASOS:
            pags = {'babel': [1, 2], 'pergamino': [1, 6], 'infinito': [1, 700, 1500]}.get(c, [1])
            mini.escribe(f'{t}/a', s, 1000 + s, [c])
            mini.escribe(f'{t}/b', s, 2000 + s, [c])
            x, r1 = dibuja(a.binario, f'{t}/a/{c}.pdf', f'{t}/x', pags)
            y, r2 = dibuja(a.binario, f'{t}/b/{c}.pdf', f'{t}/y', pags)
            z, r3 = dibuja(a.binario, f'{t}/a/{c}.pdf', f'{t}/z', pags, SIN)
            v = [dif(x, y), 0 if r3 else dif(x, z)]                  # si sin rutas la dibuja la reserva, no dice nada de las rutas
            v.append(dif(x, dibuja(a.otro, f'{t}/a/{c}.pdf', f'{t}/w', pags)[0]) if a.otro else 0)
            for f in os.listdir(t):
                if f.endswith('.ppm'):
                    os.remove(f'{t}/{f}')
            peor[c] = [max(m, n) for m, n in zip(peor.get(c, [0, 0, 0]), v)]
            if v[0] > a.tope or v[1] > a.tope or r1 or r2:
                mal += 1
                print(f'MAL {c} semilla {s}: otra escritura {v[0]:.3f}, sin rutas {v[1]:.3f}{", a la reserva" if r1 or r2 else ""}', flush=True)
for c, v in peor.items():
    print(f'{c:11} peor diferencia media: otra escritura {v[0]:.3f}, sin rutas {v[1]:.3f}' + (f', con el otro lector {v[2]:.3f}' if a.otro else ''))
print(f'{a.semillas} semillas, {mal} fallos')
sys.exit(bool(mal))
