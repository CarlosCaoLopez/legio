#!/usr/bin/env python3
"""Mutaciones de PDFs pequeños: el motor tiene que acabar con un dibujo o con un error limpio, nunca con una caída.

  banco/mutaciones.py [--binario ./legio-asan] [-n 1000] [--semilla 1]

Parte de las versiones pequeñas de los casos, de los conformes y de pruebas/rotos. Muta el fichero y, la mitad de las veces, lo de
dentro de un flujo Flate, que se vuelve a comprimir: si no, casi todas mueren en la suma de comprobación.
"""
import argparse
import glob
import os
import random
import re
import shutil
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor

import mini

p = argparse.ArgumentParser()
p.add_argument('--binario', default='./legio-asan')
p.add_argument('-n', type=int, default=1000)
p.add_argument('--semilla', type=int, default=1)
p.add_argument('--hilos', type=int, default=6)
a = p.parse_args()
RAROS = [b'-1', b'0', b'2147483647', b'-2147483648', b'4294967296', b'99999999999999999999', b'1e9', b'0.0000001', b'/X', b'<<', b'>>', b'[', b']', b'(', b'null', b'true', b'Q', b'q', b'Do', b'0 0 R', b'1 0 R']


def muta(d, r):
    d = bytearray(d)
    fl = [m for m in re.finditer(rb'stream\r?\n', bytes(d))]
    if fl and r.random() < 0.6:
        m = r.choice(fl)
        fin = bytes(d).find(b'endstream', m.end())
        try:
            o = zlib.decompressobj()
            x = bytearray(o.decompress(bytes(d[m.end():fin]), 4_000_000))
        except zlib.error:
            x = None
        if x:
            golpea(x, r)
            z = zlib.compress(bytes(x), 1)
            hueco = fin - m.end()                      # si cabe, en su sitio, para que las posiciones de la tabla sigan valiendo
            return bytes(d[:m.end()]) + (z + b'\0' * (hueco - len(z)) if len(z) <= hueco else z) + bytes(d[fin:])
    golpea(d, r)
    return bytes(d)


def golpea(x, r):
    for _ in range(r.choice([1, 1, 2, 4, 12])):
        if not x:
            return
        i, k = r.randrange(len(x)), r.random()
        if k < 0.35:
            x[i] ^= 1 << r.randrange(8)
        elif k < 0.6:
            ns = [m for m in re.finditer(rb'-?\d+\.?\d*', bytes(x[i:i + 400]))]
            if ns:
                m = r.choice(ns)
                x[i + m.start():i + m.end()] = r.choice(RAROS)
        elif k < 0.75:
            del x[i:i + r.randint(1, 40)]
        elif k < 0.9:
            x[i:i] = b' ' + r.choice(RAROS) + b' '
        else:
            j = r.randrange(len(x))
            x[i:i + 30] = x[j:j + 30]


aqui = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
with tempfile.TemporaryDirectory() as t:
    mini.escribe(f'{t}/m', 5, 6)
    base = [f for f in glob.glob(f'{t}/m/*.pdf') + glob.glob(f'{aqui}/.trabajo/arena/out/conforme/*.pdf') + glob.glob(f'{aqui}/pruebas/rotos/*.pdf') if os.path.getsize(f) < 3_000_000]
    env = {**os.environ, 'ASAN_OPTIONS': 'abort_on_error=1:halt_on_error=1:detect_leaks=0:allocator_may_return_null=1', 'UBSAN_OPTIONS': 'abort_on_error=1:halt_on_error=1:print_stacktrace=1', 'MOTOR_HILOS': '4', 'MOTOR_PLAZO': '20'}
    guarda = os.path.join(aqui, '.trabajo', 'caidas')
    os.makedirs(guarda, exist_ok=True)

    def una(i):
        r = random.Random(f'{a.semilla}:{i}')
        f = r.choice(base if r.random() < 0.5 else [b for b in base if '/m/' in b])
        with open(f, 'rb') as h:
            d = muta(h.read(), r)
        pdf = f'{t}/{i}.pdf'
        with open(pdf, 'wb') as h:
            h.write(d)
        try:
            q = subprocess.run([os.path.abspath(a.binario), pdf, '200', f'{t}/{i}', '1'], capture_output=True, env=env, timeout=120)
            como = 'caída' if q.returncode < 0 or b'runtime error' in q.stderr or b'Sanitizer' in q.stderr else 'dibujo' if b'"s"' in q.stdout.split(b'"paso":"pagina"')[-1] and b'"paso":"pagina"' in q.stdout and b'"error"' not in q.stdout else 'error'
            err = q.stderr
        except subprocess.TimeoutExpired:
            como, err = 'cuelgue', b''
        if como in ('caída', 'cuelgue'):
            shutil.copy(pdf, f'{guarda}/{a.semilla}_{i}.pdf')
            li = [x for x in err.decode('utf8', 'replace').splitlines() if 'runtime error' in x or 'ERROR: ' in x or 'SUMMARY' in x]
            print(f'{como} {i} ({os.path.basename(f)}): {li[0][:200] if li else ""}', flush=True)
        for x in glob.glob(f'{t}/{i}[._]*'):
            os.remove(x)
        return como

    with ThreadPoolExecutor(a.hilos) as ex:
        c = list(ex.map(una, range(a.n)))
print(f'{a.n} mutaciones de {len(base)} PDFs (semilla {a.semilla}): ' + ', '.join(f'{k} {c.count(k)}' for k in ('dibujo', 'error', 'caída', 'cuelgue')))
sys.exit(any(k in ('caída', 'cuelgue') for k in c))
