#!/usr/bin/env python3
"""Dibuja un montón de PDFs ajenos con el motor y con su reserva (MuPDF), y enseña los que no se parecen.

    python3 -I banco/corpus.py CARPETA [--binario ./legio] [--paginas 2] [--lado 600] [--hilos 6] [--tope 3] [--lista fichero]
"""
import argparse, concurrent.futures as cf, glob, os, subprocess, tempfile
import numpy as np

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
p = argparse.ArgumentParser(); p.add_argument('carpeta'); p.add_argument('--binario', default=RAIZ + '/legio'); p.add_argument('--paginas', type=int, default=2)
p.add_argument('--lado', type=int, default=600); p.add_argument('--hilos', type=int, default=6); p.add_argument('--tope', type=float, default=3); p.add_argument('--lista'); a = p.parse_args()


def lee(f):
    try:
        with open(f, 'rb') as g: d = g.read()
        w, h = map(int, d.split(b'\n', 3)[1].split()); return np.frombuffer(d[-w * h * 3:], np.uint8).reshape(h, w, 3).astype(np.int16)
    except (FileNotFoundError, ValueError): return None


def uno(f):
    r = {'f': os.path.relpath(f, a.carpeta), 'dif': 0., 'raro': '', 'propio': 0, 'reserva': 0, 'porque': ''}; im = []
    with tempfile.TemporaryDirectory(dir=RAIZ + '/.trabajo') as t:
        for n, env in (('x', {'MOTOR_CRONICA': '1'}), ('y', {'MOTOR_RESERVA': '1'})):
            try: s = subprocess.run([a.binario, f, str(a.lado), f'{t}/{n}', *map(str, range(1, a.paginas + 1))], capture_output=True, timeout=120, env={**os.environ, 'MOTOR_HILOS': '4', 'MOTOR_PLAZO': '60', **env})
            except subprocess.TimeoutExpired: r['raro'] += f'{n}: se cuelga; '; im.append([None] * a.paginas); continue
            e = s.stderr.decode('latin1') + s.stdout.decode('latin1')
            if s.returncode < 0 or s.returncode > 2 or 'Sanitizer' in e or 'runtime error' in e: r['raro'] += f'{n}: sale con {s.returncode}; '
            if n == 'x':
                r['reserva'] = e.count('a la reserva'); r['propio'] = e.count('dibujos'); r['porque'] = next((l.split('reserva: ')[1] for l in e.splitlines() if 'a la reserva' in l and 'reserva: ' in l), '')
            im.append([lee(f'{t}/{n}_p{k}.ppm') for k in range(1, a.paginas + 1)])
    k4 = None
    for i, (x, y) in enumerate(zip(*im)):
        if (x is None) != (y is None): r['raro'] += 'solo dibuja uno; '
        elif x is not None: h, w = min(x.shape[0], y.shape[0]), min(x.shape[1], y.shape[1]); v = float(np.abs(x[:h, :w] - y[:h, :w]).mean())
        if x is not None and y is not None and v > r['dif']: r['dif'] = v; k4 = (i, x, y)
    if r['dif'] > a.tope and k4:            # árbitro: MuPDF a 4 veces el tamaño y reducido
        i, x, y = k4
        with tempfile.TemporaryDirectory(dir=RAIZ + '/.trabajo') as t:
            subprocess.run([a.binario, f, str(a.lado * 4), t + '/z', str(i + 1)], capture_output=True, timeout=300, env={**os.environ, 'MOTOR_RESERVA': '1'}); z = lee(f'{t}/z_p{i + 1}.ppm')
        if z is not None:
            h, w = min(x.shape[0], y.shape[0], z.shape[0] // 4), min(x.shape[1], y.shape[1], z.shape[1] // 4); z = z[:h * 4, :w * 4].reshape(h, 4, w, 4, 3).mean((1, 3))
            r['x4'], r['y4'] = (float(np.abs(q[:h, :w] - z).mean()) for q in (x, y)); r['raro'] += f"contra MuPDF x4: motor {r['x4']:.2f}, MuPDF {r['y4']:.2f}{'' if r['x4'] <= r['y4'] else '  <-- PEOR'}; "
    return r


fs = sorted(glob.glob(a.carpeta + '/**/*.pdf', recursive=True))
if a.lista: q = set(open(a.lista).read().split()); fs = [f for f in fs if os.path.relpath(f, a.carpeta) in q]
with cf.ThreadPoolExecutor(a.hilos) as ex: R = list(ex.map(uno, fs))
R.sort(key=lambda r: -r['dif'])
for r in R:
    if r['raro'] or r['dif'] > a.tope: print(f"{r['dif']:8.2f}  {r['f']:60s} {r['raro']}")
d = np.array([r['dif'] for r in R]); pr, re_ = sum(r['propio'] for r in R), sum(r['reserva'] for r in R)
print(f'{len(R)} ficheros; páginas del motor propio {pr}, de la reserva {re_}; dif media {d.mean():.3f}, p50 {np.median(d):.3f}, p95 {np.percentile(d, 95):.3f}; por encima de {a.tope}: {(d > a.tope).sum()}; raros: {sum(bool(r["raro"]) for r in R)}')
c = {}
for r in R:
    if r['porque']: c[r['porque'][:60]] = c.get(r['porque'][:60], 0) + 1
for k, v in sorted(c.items(), key=lambda t: -t[1])[:25]: print(f'{v:5d} a la reserva: {k}')
