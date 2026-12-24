#!/usr/bin/env python3
"""PDFs propios que cumplen la condición de cada ruta (control) y que la rompen de una en una.

    python3 pruebas/rotos.py [--binario ./legio] [--guarda] [ruta ...]

De cada uno se mira: si la ruta salta cuando debe y no salta cuando no; que el dibujo es el mismo sin la ruta; y que
se parece a MuPDF (MOTOR_RESERVA=1) o, en las funciones, donde MuPDF solo muestrea una rejilla, a una cuenta aparte en Python.
"""
import argparse, itertools, math, os, random, re, struct, subprocess, sys, tempfile, zlib
import numpy as np

AQUI = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser(); ap.add_argument('--binario', default=os.path.join(AQUI, '../legio'))
ap.add_argument('--memoria', action='store_true', help='solo busca avisos de ASan y UBSan: con y sin la ruta, sin comparar'); ap.add_argument('--guarda', action='store_true', help='deja los PDFs en pruebas/rotos'); ap.add_argument('rutas', nargs='*')
A = ap.parse_args(); LADO = 400


def pdf(contenido, recursos='', objetos=(), extra=''):
    """objetos: (número >= 10, bytes) ya formados."""
    if isinstance(contenido, str): contenido = contenido.encode()
    o = {1: b'<</Type/Catalog/Pages 2 0 R>>', 2: b'<</Type/Pages/Kids[3 0 R]/Count 1>>',
         3: f'<</Type/Page/Parent 2 0 R/MediaBox[0 0 {LADO} {LADO}]/Resources<<{recursos}>>/Contents 4 0 R{extra}>>'.encode(), 4: flujo('', contenido)}
    o.update(dict(objetos)); s = bytearray(b'%PDF-1.7\n'); pos = {}
    for n in sorted(o): pos[n] = len(s); s += b'%d 0 obj\n' % n + o[n] + b'\nendobj\n'
    x = len(s); m = max(o) + 1; s += b'xref\n0 %d\n0000000000 65535 f \n' % m
    for n in range(1, m): s += b'%010d 00000 n \n' % pos[n] if n in pos else b'0000000000 00000 f \n'
    return bytes(s + b'trailer<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % (m, x))


def flujo(dic, datos, comprime=True, crudo=None):
    z = crudo if crudo is not None else zlib.compress(datos) if comprime else datos
    return f'<<{dic}/Length {len(z)}{"/Filter/FlateDecode" if comprime or crudo is not None else ""}>>stream\n'.encode() + z + b'\nendstream'


R = random.Random(9); CASOS = []      # (ruta, nombre, pdf, salta, opciones)
def caso(ruta, nombre, datos, salta, **k): CASOS.append((ruta, nombre, datos, salta, k))


# ---- puntos
P = [(R.uniform(20, 380), R.uniform(20, 380)) for _ in range(4000)]
def puntos(ps): return ''.join(f'{x:.2f} {y:.2f} m {x:.2f} {y:.2f} l S\n' for x, y in ps)
base = '1 J 3 w 0.8 0.2 0.1 RG\n'; GS = '/ExtGState<</T<</CA 0.4>>/M<</BM/Multiply>>>>'
caso('puntos', 'control', pdf(base + puntos(P)), 1)
caso('puntos', 'uno-translucido', pdf(base + puntos(P[:2000]) + '/T gs 40 w 0 0 1 RG ' + puntos([(200, 200)]) + base + puntos(P[2000:2100]), GS), None)
caso('puntos', 'todos-translucidos', pdf(base + '/T gs ' + puntos(P[:600]), GS), 0)
caso('puntos', 'multiplica', pdf('0.5 0.9 0.5 rg 0 0 400 400 re f ' + base + '/M gs ' + puntos(P[:600]), GS), 0)
caso('puntos', 'otro-grosor', pdf(base + puntos(P[:1000]) + '9 w ' + puntos(P[1000:1100]) + '3 w 0 0.4 0 RG ' + puntos(P[1100:2000])), 1)
caso('puntos', 'orden-de-colores', pdf(''.join(f'{R.random():.2f} {R.random():.2f} {R.random():.2f} RG 1 J 30 w ' + puntos([p]) for p in P[:300])), None)
caso('puntos', 'remate-cuadrado', pdf('2 J 8 w ' + puntos(P[:500])), 0)
caso('puntos', 'sin-remate', pdf('0 J 8 w ' + puntos(P[:500])), 0)
caso('puntos', 'escala-desigual', pdf(base + '2 0 0 0.5 0 0 cm 6 w ' + puntos([(x / 2, y * 2) for x, y in P[:700]])), 0)
caso('puntos', 'q-en-medio', pdf(base + puntos(P[:500]) + 'q 0 0 1 RG 7 w ' + puntos(P[500:700]) + 'Q ' + puntos(P[700:1500])), 1)
caso('puntos', 'grandes', pdf('1 J 60 w 0.1 0.5 0.3 RG ' + puntos(P[:40])), None)
caso('puntos', 'no-son-puntos', pdf('1 J 3 w ' + ''.join(f'{x:.2f} {y:.2f} m {x + 5:.2f} {y:.2f} l S\n' for x, y in P[:800])), 0)
# De radio en radio y con coordenadas enteras: cada punto es una racha. Rehacer la tabla de sellos en cada una son minutos.
def alternos(w, n): return pdf('1 J 0 0.3 0.1 RG\n' + ''.join(f'{w(i):.5f} w {x} {y} m {x} {y} l S\n' for i, (x, y) in enumerate(Pe[:n])))
Pe = [(random.Random(i).randrange(20, 380), random.Random(-i).randrange(20, 380)) for i in range(60000)]
caso('puntos', 'dos-grosores', alternos(lambda i: .3 + .4 * (i & 1), 60000), 1, segundos=30)
caso('puntos', 'cien-grosores', alternos(lambda i: .2 + i % 100 * .14, 30000), 1, segundos=30)
caso('puntos', 'cada-uno-el-suyo', alternos(lambda i: 1 * (i * .6180339887 % 1) + .1, 30000), 1, segundos=30)
# Rachas de dos puntos en esquinas opuestas: cada una pide la cobertura de la página entera. Tiene que ir a la reserva antes de comerse la memoria.
caso('puntos', 'lejanos', pdf('1 J\n' + ''.join(f'{3 + 2 * (i & 1)} w 0 {i % 256 / 255:.3f} 0 RG {5 + i % 7} 5 m {5 + i % 7} 5 l S 395 {395 - i % 9} m 395 {395 - i % 9} l S\n' for i in range(12000))), 1, segundos=60)
caso('puntos', 'recortados', pdf('q 100 100 200 150 re W n ' + base + puntos(P) + 'Q'), 1)


# ---- recortes
def circulo(x, y, r):
    k = r * 4 / 3 * math.tan(math.pi / 16); s = f'{x + r:.4f} {y:.4f} m '      # 8 arcos: con 4 se separa 0,05 px y no cuenta como círculo
    for i in range(8):
        a, b = i * math.pi / 4, (i + 1) * math.pi / 4; s += f'{x + r * math.cos(a) - k * math.sin(a):.4f} {y + r * math.sin(a) + k * math.cos(a):.4f} {x + r * math.cos(b) + k * math.sin(b):.4f} {y + r * math.sin(b) - k * math.cos(b):.4f} {x + r * math.cos(b):.4f} {y + r * math.sin(b):.4f} c '
    return s + 'h '
def estrella(x, y, r): return ' '.join(f'{x + (r if i % 2 else r * .75) * math.cos(i * math.pi / 12):.3f} {y + (r if i % 2 else r * .75) * math.sin(i * math.pi / 12):.3f} {"l" if i else "m"}' for i in range(24)) + ' h '
def cebolla(n=150, raro=None, que=''):
    s = ''
    for i in range(n):
        f = '0 0 400 400 re f\n'; w = 'W n '; c = circulo(200 + 9 * math.sin(i), 200 + 9 * math.cos(i), 195 - i * 1.15); pre = f'{(i * 37 % 100) / 100} {(i * 61 % 100) / 100} {(i * 17 % 100) / 100} rg '
        if i == raro:
            if que == 'concavo': c = estrella(200, 200, 195 - i * 1.15)
            if que == 'no-cubre': f = '0 0 200 400 re f\n'
            if que == 'q': s += 'q '
            if que == 'par-impar': c, w = c + circulo(200, 200, 60), 'W* n '
            if que == 'translucido': s += '/T gs '
            if que == 'elipse': c = circulo(0, 0, 100); s += f'q 1.6 0 0 1.1 200 200 cm {c} Q '
        s += c + w + pre + f
        if i == raro and que == 'translucido': s += '/O gs '
        if raro is not None and que == 'q' and i == raro + 20: s += 'Q '
    return pdf(s, '/ExtGState<</T<</ca 0.4>>/O<</ca 1>>>>')
def cuenta_cebolla(n, raro=None, que='', m=6):   # muestra a muestra y paso a paso, sin atajos
    g = (np.arange(LADO * m) + .5) / m; x, y = np.meshgrid(g, g[::-1]); vivo = np.ones(x.shape, bool); c = np.ones(x.shape + (3,), np.float32); guardado = None
    for i in range(n):
        if i == raro and que == 'q': guardado = vivo.copy()
        r = 195 - i * 1.15; cx, cy = 200 + 9 * math.sin(i), 200 + 9 * math.cos(i); d = (x - cx) ** 2 + (y - cy) ** 2 < r * r
        if i == raro and que == 'concavo':
            t = np.arctan2(y - 200, x - 200) % (2 * math.pi) / (math.pi / 12); j = np.floor(t); a, b = j * math.pi / 12, (j + 1) * math.pi / 12; ra, rb = np.where(j % 2, r, r * .75), np.where(j % 2, r * .75, r)
            ax, ay, bx, by = ra * np.cos(a), ra * np.sin(a), rb * np.cos(b), rb * np.sin(b); d = (bx - ax) * (y - 200 - ay) - (by - ay) * (x - 200 - ax) > 0
        if i == raro and que == 'par-impar': d ^= (x - 200) ** 2 + (y - 200) ** 2 < 3600
        vivo &= d; pinta = vivo & (x < 200) if i == raro and que == 'no-cubre' else vivo; col = np.array([(i * 37 % 100) / 100, (i * 61 % 100) / 100, (i * 17 % 100) / 100], np.float32)
        c[pinta] = col if not (i == raro and que == 'translucido') else col * .4 + c[pinta] * .6
        if raro is not None and que == 'q' and i == raro + 20: vivo = guardado
    return c.reshape(LADO, m, LADO, m, 3).mean((1, 3)) * 255
caso('recortes', 'control', cebolla(), 1, verdad=lambda: cuenta_cebolla(150))
for q in ('concavo', 'no-cubre', 'q', 'par-impar', 'translucido'): caso('recortes', q, cebolla(raro=70, que=q), None, verdad=lambda q=q: cuenta_cebolla(150, 70, q))
caso('recortes', 'pocos', cebolla(40), 0, verdad=lambda: cuenta_cebolla(40))
# Con cualquier contorno. El PDF y la cuenta salen de la misma lista de pasos: ('W' o 'W*', puntos o círculo), ('f', color, caja, alfa), 'q', 'Q' o un texto que no cambia el dibujo.
def giros(p, gx, gy):                    # vueltas del contorno alrededor de cada punto de la rejilla (gy de mayor a menor): en cada fila, un lado cuenta a su izquierda
    D = np.zeros((len(gy), len(gx) + 1), np.int16)
    for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
        f = np.flatnonzero((gy >= min(ay, by)) & (gy < max(ay, by)))
        if len(f): s = 1 if by > ay else -1; D[f, 0] += s; D[f, np.searchsorted(gx, ax + (gy[f] - ay) * (bx - ax) / (by - ay))] -= s
    return D.cumsum(1, np.int16)[:, :-1]
def pasos_pdf(L):
    s = '/O gs\n'
    for e in L:
        if isinstance(e, str): s += e + '\n'; continue
        if e[0] == 'f': s += ('/T gs ' if e[3] < 1 else '') + '%.3f %.3f %.3f rg %g %g %g %g re f' % (*e[1], *e[2]) + (' /O gs' if e[3] < 1 else '') + '\n'; continue
        c = e[1]; s += (circulo(*c) if isinstance(c, tuple) else ' '.join(f'{x:.4f} {y:.4f} {"l" if i else "m"}' for i, (x, y) in enumerate(c)) + ' h ') + e[0] + ' n\n'
    return pdf(s, '/ExtGState<</T<</ca 0.4>>/O<</ca 1>>>>')
def pasos_cuenta(L, m=8):                # solo se mira la caja de lo que sigue vivo: con cien recortes, casi todo está ya fuera
    g = (np.arange(LADO * m) + .5) / m; x, y = np.meshgrid(g, g[::-1]); c = np.ones(x.shape + (3,), np.float32); pila = []; vivo = np.ones(x.shape, bool); s = np.s_[:, :]
    for e in L:
        if e == 'q': pila.append((vivo.copy(), s))
        elif e == 'Q': vivo, s = pila.pop()
        elif isinstance(e, str): pass
        elif e[0] == 'f':
            a, b, w, h = e[2]; v = vivo[s]; d = v if e[2] == TODO else v & (x[s] > a) & (x[s] < a + w) & (y[s] > b) & (y[s] < b + h); C = c[s]; C[d] = np.array(e[1], np.float32) * e[3] + (C[d] * (1 - e[3]) if e[3] < 1 else 0)
        else:
            p = e[1]
            if isinstance(p, tuple): vivo[s] &= (x[s] - p[0]) ** 2 + (y[s] - p[1]) ** 2 < p[2] ** 2
            else: d = giros(p, g[s[1]], g[::-1][s[0]]); vivo[s] &= d % 2 == 1 if e[0] == 'W*' else d != 0
            f, q = np.flatnonzero(vivo[s].any(1)), np.flatnonzero(vivo[s].any(0)); f, q = (f + (s[0].start or 0), q + (s[1].start or 0)) if len(f) else ([0], [0]); s = np.s_[f[0]:f[-1] + 1, q[0]:q[-1] + 1]
    return c.reshape(LADO, m, LADO, m, 3).mean((1, 3)) * 255
TODO = (0, 0, 400, 400)
def polar(n, r, x, y, g=0., salto=1): return [(x + (r[i % len(r)]) * math.cos(g + i * salto * 2 * math.pi / n), y + r[i % len(r)] * math.sin(g + i * salto * 2 * math.pi / n)) for i in range(n)]
def pto(i): return 200 + 5 * math.sin(i), 200 + 5 * math.cos(i)
def est(i, r): return polar(16, (r * 1.25, r), *pto(i), i * .02)
def cruz(i, r): x, y = pto(i); a = r * .45; return [(x + u * a if abs(u) == 1 else x + math.copysign(r, u), y + v * a if abs(v) == 1 else y + math.copysign(r, v)) for u, v in ((2, -1), (2, 1), (1, 1), (1, 2), (-1, 2), (-1, 1), (-2, 1), (-2, -1), (-1, -1), (-1, -2), (1, -2), (1, -1))]
def cinco(i, r, sal=2): return polar(5, (r,), *pto(i), .3 + i * .01, sal)        # estrella de un trazo: en el centro, dos vueltas
def tanda(forma, n=130, r0=190, paso=1.2, regla=lambda i: 'W', antes=lambda i: [], tras=lambda i: [], pinta=lambda i, f: [f]):
    L = []
    for i in range(n): L += [*antes(i), (regla(i), forma(i, r0 - i * paso)), *tras(i), *pinta(i, ('f', ((i * 37 % 100) / 100, (i * 61 % 100) / 100, (i * 17 % 100) / 100), TODO, 1))]
    return L
def suelto(k, v): return lambda i: v if i == k else []
def varias(i, r): return [lambda: est(i, r), lambda: (*pto(i), r), lambda: cruz(i, r * 1.3), lambda: polar(5, (r * 1.2,), *pto(i), i * .1), lambda: polar(4, (r * 1.4,), 200, 200, math.pi / 4)][i // 3 % 5]()
def pasos(nombre, L, salta): caso('recortes', nombre, pasos_pdf(L), salta, verdad=lambda: pasos_cuenta(L))
pasos('estrellas', tanda(est), 1)
pasos('estrellas-par-impar', tanda(est, regla=lambda i: 'W*' if i % 3 else 'W'), 1)
pasos('formas-mezcladas', tanda(varias), 1)
pasos('lados-horizontales', tanda(cruz, r0=250), 1)
pasos('q-Q-vacio', tanda(varias, antes=lambda i: ['q Q'] * (i % 4 == 0), tras=lambda i: ['q Q /A BMC EMC'] * (i % 5 == 0)), 1)
pasos('q-con-estado-dentro', tanda(est, antes=lambda i: ['q 0.5 0 0 0.5 9 9 cm 7 w 0 1 0 rg Q'] * (i % 4 == 0)), 1)
pasos('Q-devuelve-el-recorte', tanda(est, antes=lambda i: ['q'] if i == 20 else ['Q'] if i == 50 else []), None)
pasos('Q-justo-tras-64', tanda(est, 150, antes=lambda i: ['q'] if i == 2 else ['Q'] if i == 70 else []), None)
pasos('convexo-par-impar', tanda(lambda i, r: polar(7, (r,), *pto(i), i * .05), regla=lambda i: 'W*'), 1)
pasos('dos-vueltas', tanda(cinco), 1)
pasos('dos-vueltas-par-impar', tanda(cinco, 100, paso=.4, regla=lambda i: 'W*'), 1)
pasos('una-doble-par-impar', tanda(lambda i, r: est(i, r) * 2 if i == 80 else est(i, r), regla=lambda i: 'W*' if i == 80 else 'W'), 1)
pasos('una-no-cubre', tanda(est, pinta=lambda i, f: [(*f[:2], (0, 0, 200, 400), 1)] if i == 70 else [f]), 1)
pasos('una-translucida', tanda(est, pinta=lambda i, f: [(*f[:3], .4)] if i == 70 else [f]), 1)
pasos('muchos-lados', tanda(lambda i, r: polar(90, (r * 1.1, r), *pto(i)) if i == 70 else est(i, r)), 1)
pasos('lejisimos', tanda(lambda i, r: [(-3e6, 10), (3e6, 10), (3e6, 390), (0, 380), (-3e6, 390)] if i == 70 else est(i, r)), 1)
pasos('hasta-un-punto', tanda(varias, 160, r0=160, paso=1), 1)
pasos('centro-fuera', tanda(lambda i, r: [(200 - r, 200 - r), (200 + r, 200 - r), (200 + r, 200 + r), (200 + r * .9, 199 + r), (200 + r * .9, 200 - r * .8), (200 - r * .97, 201 - r * .8)]), 1)
pasos('pocas-estrellas', tanda(est, 40), 0)
# Un lado horizontal que cruza la página con los dos extremos fuera: en la lista de lados no está, y la caja de lo visible tiene que contar con él.
pasos('horizontal-que-cruza', [('W', [(-3e4, 10), (3e4, 10), (3e4, 390), (0, 380), (-3e4, 390)]), ('f', (0, 0, 1), (100, 100, 200, 200), 1)], 0)
pasos('horizontal-a-media', [('W', [(-900, 200), (1300, 200), (1300, 900), (2000, 900), (2000, -900), (-2000, -900)]), ('f', (0, .5, 1), TODO, 1)], 0)


# ---- imagen
def imagen(w, h, nc=3):
    y, x = np.mgrid[0:h, 0:w]; r = np.random.default_rng(4)
    a = np.stack([(x * 255 / w), (y * 255 / h), 127 + 120 * np.sin(x / 40) * np.cos(y / 30)], 2)[:, :, :nc]
    return np.clip(a + r.integers(-9, 9, a.shape), 0, 255).astype(np.uint8)
def con_imagen(dic, z, cm='360 0 0 360 20 20 cm', objs=()): return pdf(f'q {cm} /I Do Q', '/XObject<</I 10 0 R>>', [(10, flujo('/Type/XObject/Subtype/Image' + dic, b'', crudo=z)), *objs])
im = imagen(1300, 1300); cru = im.tobytes(); D8 = '/Width 1300/Height 1300/BitsPerComponent 8/ColorSpace/DeviceRGB'
def z(d, nivel=6, estr=zlib.Z_DEFAULT_STRATEGY): c = zlib.compressobj(nivel, zlib.DEFLATED, 15, 9, estr); return c.compress(d) + c.flush()
def caja(im, lado=360, x0=20):            # filtro de caja exacto
    n = im.shape[0]; b = np.arange(n + 1) * lado / n; i = np.arange(lado)[:, None]
    p = np.clip(np.minimum(b[1:], i + 1) - np.maximum(b[:-1], i), 0, None); r = np.full((LADO, LADO, 3), 255.); r[x0:x0 + lado, x0:x0 + lado] = np.tensordot(p, np.tensordot(p, im.astype(float), (1, 1)), (1, 1)); return r
caso('imagen', 'control', con_imagen(D8, z(cru)), 1, verdad=lambda: caja(im))
caso('imagen', 'gris', con_imagen('/Width 1300/Height 1300/BitsPerComponent 8/ColorSpace/DeviceGray', z(im[:, :, 2].tobytes())), 1)
caso('imagen', 'bloques-sin-comprimir', con_imagen(D8, z(cru, 0)), 1)
caso('imagen', 'tabla-fija', con_imagen(D8, z(cru, 6, zlib.Z_FIXED)), 1)
caso('imagen', 'solo-huffman', con_imagen(D8, z(cru, 6, zlib.Z_HUFFMAN_ONLY)), 1)
falso = np.frombuffer((z(cru)[2:90000] * 60)[:len(cru)], np.uint8).reshape(im.shape)      # lo descomprimido está lleno de comienzos de bloque
caso('imagen', 'comienzos-falsos', con_imagen(D8, z(falso.tobytes(), 0)), 1, verdad=lambda: caja(falso))
def reducida(nombre, im, lx, ly):         # pocas casillas y muchos píxeles en cada una; se mira solo donde está la imagen
    h, w, c = im.shape; q = lambda n, l: np.clip(np.minimum(np.arange(1, n + 1) * l / n, np.arange(l)[:, None] + 1) - np.maximum(np.arange(n) * l / n, np.arange(l)[:, None]), 0, None)
    r = np.full((LADO, LADO, 3), 255.); r[20:20 + ly, 20:20 + lx] = np.einsum('ay,yxc,bx->abc', q(h, ly), im.astype(float), q(w, lx), optimize=True)
    caso('imagen', nombre, con_imagen(f'/Width {w}/Height {h}/BitsPerComponent 8/ColorSpace/Device{"RGB" if c == 3 else "Gray"}' + parms(15, c, w), z(filtra(im, [0, 1, 2, 3, 4])), f'{lx} 0 0 {ly} 20 {380 - ly} cm'), 1, verdad=lambda: r, zona=(20, 20 + ly, 20, 20 + lx))
def filtra(im, fs, paso=None):            # las filas de un PNG con los filtros `fs`, que se repiten; paso: bytes a la izquierda, si no son los del píxel
    h = im.shape[0]; x = im.reshape(h, -1).astype(int); k = paso or im.shape[2]; b = np.vstack([x[:1] * 0, x[:-1]]); a, c = (np.hstack([v[:, :k] * 0, v[:, :-k]]) for v in (x, b)); p = a + b - c; pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    q = [x * 0, a, b, (a + b) // 2, np.where((pa <= pb) & (pa <= pc), a, np.where(pb <= pc, b, c))]; return b''.join(bytes([f]) + ((x[i] - q[f][i]) & 255).astype(np.uint8).tobytes() for i, f in zip(range(h), itertools.cycle(fs)))
def parms(p=15, c=3, w=1300, mas=''): return f'/DecodeParms<</Predictor {p}/Colors {c}/Columns {w}{mas}>>'
azarosos = [int(v) for v in np.random.default_rng(8).integers(0, 5, 1300)]; fil = filtra(im, azarosos); gr = im[:, :, 2:]
def pred(nombre, datos, dic, salta, d8=D8, v=lambda: caja(im), **k): caso('imagen', nombre, con_imagen(d8 + dic, z(datos)), salta, **({'verdad': v} if v else {}), **k)
for f, n in enumerate(['ninguno', 'izquierda', 'arriba', 'media', 'paeth']): pred('filas-' + n, filtra(im, [f]), parms(10 + f), 1)
pred('filas-mezcladas', fil, parms(), 1)
pred('filas-de-arriba', filtra(im, [2, 4, 3]), parms(), 1)                  # ninguna se puede hacer sin la anterior
pred('filas-otro-numero', fil, parms(11), 1)                               # el filtro lo dice cada fila, no el /Predictor
pred('filas-de-azar', filtra(falso, azarosos), parms(), 1, v=lambda: caja(falso))
D1 = D8.replace('RGB', 'Gray'); pred('filas-gris', filtra(gr, azarosos), parms(c=1), 1, D1, lambda: caja(gr.repeat(3, 2)))
pred('filas-en-lista', fil, '/DecodeParms[<</Predictor 15/Colors 3/Columns 1300/BitsPerComponent 8>>]', 1)
pred('filas-de-mas', fil + b'\x09' * 3000, parms(), 1)
tira = np.random.default_rng(5).integers(180, 256, (40, 70001, 3)).astype(np.uint8); reducida('muy-reducida', im, 9, 7); reducida('tira-color', tira, 7, 3); reducida('tira-gris', tira[:, :, :1], 1, 3); reducida('tira-blanca', tira * 0 + 255, 2, 3)
pred('tiff', (im - np.hstack([im[:, :1] * 0, im[:, :-1]])).tobytes(), parms(2), 1)
pred('predictor-uno', cru, parms(1, 1, 7), 1)
pred('parametros-nulos', cru, '/DecodeParms[null]', 1)
i7 = 700 * 3901; pred('filtro-que-no-existe', fil[:i7] + b'\x07' + fil[i7 + 1:], parms(), 0, v=None)
pred('filas-cortas', fil[:len(fil) // 2], parms(), 0, v=None, tope=60)
pred('ultima-fila-corta', fil[:-1], parms(), 0, v=None)
pred('otros-colores', filtra(im, azarosos, 1), parms(c=1, w=3900), 0, v=None, igual=con_imagen(D8, z(cru)))       # las mismas filas, pero la izquierda es otro byte
pred('otras-columnas', fil, parms(w=1299), 0, v=None, tope=60)
pred('sin-columnas', fil, '/DecodeParms<</Predictor 15/Colors 3>>', 0, v=None, tope=60)
pred('predictor-que-no-existe', cru, parms(7), 0, v=None, igual=con_imagen(D8, z(cru)))
pred('parametros-16-bits', fil, parms(mas='/BitsPerComponent 16'), 0, v=None, tope=60)
caso('imagen', 'decode-al-reves', con_imagen(D8 + '/Decode[1 0 1 0 1 0]', z(cru)), 0)
caso('imagen', 'girada', con_imagen(D8, z(cru), '250 120 -120 250 140 20 cm'), 0)
caso('imagen', 'volteada', con_imagen(D8, z(cru), '-360 0 0 -360 380 380 cm'), 1)
caso('imagen', 'ampliada', con_imagen('/Width 40/Height 40/BitsPerComponent 8/ColorSpace/DeviceRGB', z(imagen(40, 40).tobytes())), 0, tope=3)
caso('imagen', 'mascara-suave', con_imagen(D8 + '/SMask 11 0 R', z(cru), objs=[(11, flujo('/Type/XObject/Subtype/Image/Width 1300/Height 1300/BitsPerComponent 8/ColorSpace/DeviceGray', im[:, :, 0].tobytes()))]), 0)
g4 = (im[:, :, 1] >> 4); caso('imagen', 'cuatro-bits', con_imagen('/Width 1300/Height 1300/BitsPerComponent 4/ColorSpace/DeviceGray', z((g4[:, ::2] << 4 | g4[:, 1::2]).astype(np.uint8).tobytes())), 0)
caso('imagen', 'corta', con_imagen(D8, z(cru[:len(cru) // 2])), 0, tope=60)


# ---- reticula
def malla(bc=16, bk=8, sombra='', extra='', objs=(), col=90, filas=90, onda=0.02):
    f = bytearray(); mx = (1 << bc) - 1
    for j in range(filas):
        for i in range(col):
            x = i / (col - 1) + onda * math.sin(j / 5); y = j / (filas - 1) + onda * math.sin(i / 4); x, y = (min(max((q + .05) / 1.1, 0), 1) for q in (x, y))
            f += round(x * mx).to_bytes(bc // 8, 'big') + round(y * mx).to_bytes(bc // 8, 'big')
            for k in range(3): f += round((.5 + .5 * math.sin(i / 9 + j / 7 * (k + 1))) * ((1 << bk) - 1)).to_bytes(bk // 8, 'big')
    d = f'/ShadingType 5/ColorSpace/DeviceRGB/BitsPerCoordinate {bc}/BitsPerComponent {bk}/VerticesPerRow {col}/Decode[0 400 0 400 0 1 0 1 0 1]{sombra}'
    return pdf(extra + '/S sh', '/Shading<</S 10 0 R>>' + GS.replace('/CA', '/ca'), [(10, flujo(d, bytes(f))), *objs])
caso('reticula', 'control', malla(), 1)
caso('reticula', 'colores-de-16', malla(32, 16), 1)
caso('reticula', 'plegada', malla(onda=.12), 1)
caso('reticula', 'translucida', malla(extra='/T gs '), 1)
caso('reticula', 'recortada', malla(extra=circulo(200, 200, 120) + 'W n '), 1)
def malla_f():
    f = bytearray()
    for j in range(60):
        for i in range(60): f += struct.pack('>HHB', round(i / 59 * 65535), round(j / 59 * 65535), round(255 * (.5 + .5 * math.sin(i / 9 + j / 7))))
    return pdf('/S sh', '/Shading<</S 10 0 R>>', [(10, flujo('/ShadingType 5/ColorSpace/DeviceRGB/BitsPerCoordinate 16/BitsPerComponent 8/VerticesPerRow 60/Decode[0 400 0 400 0 1]/Function 11 0 R', bytes(f))), (11, b'<</FunctionType 2/Domain[0 1]/C0[1 0 0]/C1[0 0 1]/N 1>>')])
caso('reticula', 'con-funcion', malla_f(), 0)


# ---- agujas
def agujas(n, op='f', ancho=.12, color='0 g'):
    r = random.Random(3); s = [color]
    for _ in range(n):
        x, y, t, l = r.uniform(0, 400), r.uniform(0, 400), r.uniform(0, 6.283), r.uniform(20, 200); c, d = math.cos(t), math.sin(t)
        s.append(f'{x:.2f} {y:.2f} m {x + l * c:.2f} {y + l * d:.2f} l {x - ancho * d:.2f} {y + ancho * c:.2f} l h')
    return '\n'.join(s) + ' ' + op
caso('agujas', 'control', pdf(agujas(70000)), 1, tope=4)
caso('agujas', 'par-impar', pdf(agujas(70000, 'f*')), 0, tope=4)
caso('agujas', 'pocas', pdf(agujas(3000, ancho=.6)), 0)
caso('agujas', 'translucida', pdf('/T gs ' + agujas(70000), GS.replace('/CA', '/ca')), 1, tope=4)
tiras = '0 g\n' + '\n'.join(f'{x / 10:.2f} 0 m {x / 10 + .05:.2f} 0 l {x / 10 + .05:.2f} 400 l {x / 10:.2f} 400 l h\n' for x in range(4000)) * 26 + ' f'
caso('agujas', 'tiras-alineadas', pdf(tiras), 1)


# ---- tinta
def marcos(ancho, antes='', lado=1.2, k=200, fin='S', gira=0, otros=()):
    r = random.Random(5); p = 360 / k; c, s = math.cos(gira), math.sin(gira); q = [f'{antes} {ancho} w {c:.9f} {s:.9f} {-s:.9f} {c:.9f} {200 - 200 * c + 200 * s:.6f} {200 - 200 * s - 200 * c:.6f} cm']
    for i in range(k * k): x, y = 20 + i % k * p, 20 + i // k * p; q.append(r.choice(otros)(x, y) if otros and i % 5 == 2 else f'{x:.4f} {y:.4f} {lado} {lado} re')
    return '\n'.join(q) + ' ' + fin
def marcos_cuenta(ancho, lado=1.2, k=200):               # lo de fuera de cada marco menos su hueco, píxel a píxel
    p = 360 / k; b = np.arange(LADO); x = 20 + np.arange(k)[:, None] * p
    def t(d): return np.clip(np.minimum(x + lado + d, b + 1) - np.maximum(x - d, b), 0, 1).sum(0)
    f, h = t(ancho / 2), t(-ancho / 2); v = 255 * (1 - np.minimum(1, np.outer(f, f) - np.outer(h, h)))[::-1]; return np.repeat(v[..., None], 3, 2)
OTROS = [lambda x, y: f'{x:.3f} {y:.3f} m {x + 40:.3f} {y + 3:.3f} l', lambda x, y: f'{x:.3f} {y:.3f} m {x + 3:.3f} {y:.3f} {x + 3:.3f} {y + 4:.3f} {x:.3f} {y + 4:.3f} c h',
         lambda x, y: f'{x:.3f} {y:.3f} m {x:.3f} {y:.3f} l h', lambda x, y: f'{x:.3f} {y:.3f} m', lambda x, y: f'{x - 900:.3f} {y:.3f} m {x + 900:.3f} {y + 700:.3f} l h', lambda x, y: f'{x:.3f} {y:.3f} 0 2 re']
# SOLAPE: trazos finos unos encima de otros. Con la ruta y sin ella se suman las áreas, que no es unirlas, y por eso se apartan de MuPDF: ahí solo se
# exige que la ruta no cambie nada. Lo mismo donde MuPDF a 4 veces el tamaño dibuja otra cosa: el grosor cero (un píxel más fino) y los guiones de milésimas.
SOLAPE = 255
for n_, a_ in (('control', .1), ('muy-fino', .004), ('casi-un-pixel', .7)): caso('tinta', n_, pdf(marcos(a_)), 1, verdad=lambda a=a_: marcos_cuenta(a), cerca=.05)
caso('tinta', 'varios-pixeles', pdf(marcos(.2, lado=7.7)), 1, cerca=.05, tope=SOLAPE)
caso('tinta', 'girados', pdf(marcos(.12, gira=.26)), 1, cerca=.05)
caso('tinta', 'de-lado', pdf(marcos(.12, gira=math.pi / 2)), 1, cerca=.05)
caso('tinta', 'sesgados', pdf('1 .3 .8 .9 -160 -60 cm ' + marcos(.12)), 1, cerca=.05)
caso('tinta', 'grosor-cero', pdf('2 0 0 2 0 0 cm ' + marcos(0, lado=.6)), 0, tope=SOLAPE)         # el más fino es un píxel: no es fino
caso('tinta', 'gruesos', pdf(marcos(.9)), 0, tope=5)
caso('tinta', 'pocos', pdf(marcos(.1, k=100)), 0)
caso('tinta', 'translucido', pdf('/T gs ' + marcos(.12, gira=.26), GS), 1, cerca=.05)
caso('tinta', 'con-modo', pdf('1 .8 .2 rg 0 0 400 400 re f 0 .5 1 RG /M gs ' + marcos(.12, gira=.26), GS), 1, cerca=.05)
caso('tinta', 'revueltos', pdf(marcos(.05, gira=.26, otros=OTROS)), 1, cerca=.05, tope=SOLAPE)
caso('tinta', 'remates-redondos', pdf('1 J ' + marcos(.12, otros=OTROS)), 1, cerca=.2, tope=SOLAPE)   # sin la ruta, las cajas y los lados se pintan por separado
caso('tinta', 'remates-translucidos', pdf('1 J /T gs ' + marcos(.12, otros=OTROS), GS), 1, cerca=.05, tope=SOLAPE)   # y aquí juntos: igual
caso('tinta', 'discontinuos', pdf('[.4 .3] 0 d ' + marcos(.12, gira=.26)), 1, cerca=.05, tope=2)
caso('tinta', 'guiones-diminutos', pdf('[.004 .004] 0 d ' + marcos(.12, gira=.26)), 1, cerca=.05, tope=SOLAPE)
caso('tinta', 'dos-seguidos', pdf(marcos(.12) + '\n1 0 0 RG ' + marcos(.1, gira=.1)), 1, cerca=.05, tope=SOLAPE)
caso('tinta', 'en-formulario', pdf(marcos(.08) + ' q /X Do Q /X Do', '/XObject<</X 10 0 R>>', [(10, flujo('/Type/XObject/Subtype/Form/BBox[0 0 400 400]', marcos(.08, gira=.2).encode()))]), 1, cerca=.05, tope=SOLAPE)
caso('tinta', 'relleno-y-trazo', pdf('.9 1 .8 rg ' + marcos(.12, gira=.26, fin='B')), 1, cerca=.05)
caso('tinta', 'lejisimos', pdf(marcos(.12, otros=[lambda x, y: f'{x * 1e30:.0f} {y:.3f} 5 5 re'])), None, cerca=1.5, tope=4)


# ---- funciones: bucle y rondas
def sombra_f(ps, dom=100, rango=3, pre=''):
    return pdf(f'{pre}{LADO / dom} 0 0 {LADO / dom} 0 0 cm /S sh', '/Shading<</S 10 0 R>>', [(10, f'<</ShadingType 1/ColorSpace/{"DeviceRGB" if rango == 3 else "DeviceGray"}/Domain[0 {dom} 0 {dom}]/Function 11 0 R>>'.encode()),
        (11, flujo(f'/FunctionType 4/Domain[0 {dom} 0 {dom}]/Range[{"0 1 " * rango}]', ps.encode()))])
def feistel(n=90, p=4999, que='', raro=40):
    r = random.Random(1); s = ['{ cvi exch cvi exch']; ops = []
    for i in range(n):
        k = r.randrange(1, 4999); c = r.randrange(2, 4999); m = p; t = 'c' if i % 5 == 4 else 'q'
        if i == raro and que == 'cubo': t = '3'
        if i == raro and que == 'modulo': m = 4987
        if i == raro and que == 'fraccion': k = k + .5
        if i == raro and que == 'signo': t = '-'
        ops.append((t, k, c, m)); f = {'q': 'dup dup mul', 'c': f'dup {c} mul', '3': 'dup dup dup mul 97 mod mul', '-': 'dup dup mul neg'}[t]
        s.append(f'{f} 3 -1 roll add {k} add {"cvi " if isinstance(k, float) else ""}{m} mod')
    s.append(f'exch pop {p} div dup dup }}'); return ' '.join(s), ops, p
def cuenta_feistel(ops, p):
    g = (np.arange(LADO) + .5) / 4; x = np.tile(np.trunc(g).astype(np.int64), (LADO, 1)); y = np.tile(np.trunc(g[::-1]).astype(np.int64)[:, None], (1, LADO))
    for t, k, c, m in ops:
        v = {'q': y * y, 'c': y * c, '3': y * ((y * y) % 97), '-': -(y * y)}[t] + x; v = np.trunc(v + k).astype(np.int64)
        x, y = y, np.fmod(v, m)
    q = np.clip(y / p, 0, 1) * 255; return np.repeat(np.floor(q + .5)[:, :, None], 3, 2)
for q, n, p, sal in (('control', 90, 4999, 1), ('cubo', 90, 4999, 0), ('modulo', 90, 4999, 0), ('fraccion', 90, 4999, 0), ('signo', 90, 4999, 0), ('p-5787', 90, 5779, 1), ('p-5791', 90, 5791, 0), ('pocas', 30, 4999, 0)):
    ps, ops, p = feistel(n, p, q); caso('rondas', q, sombra_f(ps), sal, verdad=lambda ops=ops, p=p: cuenta_feistel(ops, p))
def escape(n=60, que='', raro=30):
    blo = []
    for i in range(n):
        c, lim = (.31, 4) if not (i == raro and que == 'constante') else (.29, 4)
        if i == raro and que == 'limite': lim = 3
        blo.append((c, lim))
    s = '{ 50 sub 25 div exch 50 sub 25 div exch 0 ' + ' '.join(f'3 1 roll 2 copy dup mul exch dup mul add {l} lt {{ 2 copy mul 2 mul .4 add 3 1 roll dup mul exch dup mul exch sub {c} sub exch 3 -1 roll 1 add }} {{ 3 -1 roll }} ifelse' for c, l in blo) + f' 3 1 roll pop pop {n} div dup dup }}'
    return s, blo
def cuenta_fina(blo, m):
    global LADO; L = LADO; LADO = L * m
    try: return cuenta_escape_en(blo, 4 * m).reshape(L, m, L, m, 3).mean((1, 3))
    finally: LADO = L
def cuenta_escape(blo, m=1):
    return cuenta_fina(blo, m) if m > 1 else np.floor(cuenta_escape_en(blo, 4) + .5)
def cuenta_escape_en(blo, e):
    g = (np.arange(LADO) + .5) / e; x = np.tile((g - 50) / 25, (LADO, 1)); y = np.tile(((g[::-1] - 50) / 25)[:, None], (1, LADO)); n = np.zeros_like(x)
    for c, l in blo:
        d = x * x + y * y < l; nx = x * x - y * y - c; ny = 2 * x * y + .4; x = np.where(d, nx, x); y = np.where(d, ny, y); n += d
    return np.repeat((np.clip(n / len(blo), 0, 1) * 255)[:, :, None], 3, 2)
for q, sal in (('control', 1), ('constante', None), ('limite', None)):
    s, b = escape(que=q); caso('bucle', q, sombra_f(s), sal, verdad=lambda b=b: cuenta_escape(b))
s, b = escape(6); caso('bucle', 'pocas', sombra_f(s), 0, verdad=lambda b=b: cuenta_escape(b, 4))
# Grafos con muy pocos nodos y 2^n caminos: cada suma usa dos veces la anterior, y al final un cambio de signo o una pregunta sobre toda la cadena.
def gris(v): return lambda: np.repeat((np.clip(v((np.arange(LADO) + .5) / 4), 0, 1) * 255)[None, :, None], LADO, 0).repeat(3, 2)
caso('funcion', 'negada', sombra_f('{ pop ' + 'dup 1 add add ' * 40 + f'neg {.5 ** 47:.24f} mul 1 add dup dup }}'), None, segundos=30, verdad=gris(lambda x: 1 - (x + 1) / 128))
caso('funcion', 'negada-larga', sombra_f('{ pop 100 div ' + '0.5 add -0.5 add ' * 100000 + 'neg 1 add dup dup }'), None, segundos=100, lado=40, verdad=lambda: np.repeat((1 - (np.arange(40) + .5) / 40)[None, :, None], 40, 0).repeat(3, 2) * 255)
caso('funcion', 'contador-en-rombo', sombra_f('{ 0 ' + ('1 index 50 gt { ' + '2 index 30 gt { 1 add } { 2 add } ifelse ' * 40 + '} if ') * 12 + '1000 div exch pop exch pop dup dup }'), 1, segundos=30,
     verdad=lambda: np.repeat(np.where(np.arange(LADO)[:, None] < 200, np.where(np.arange(LADO) >= 120, .48, .96)[None, :], 0)[:, :, None] * 255, 3, 2))
caso('funcion', 'trozos-distintos', sombra_f('{ exch pop ' + ''.join(f'dup {i % 90 + 5} gt {{ {i}.5 add {i}.5 sub }} if ' for i in range(50000)) + '100 div dup dup }'), None, segundos=20, lado=40, verdad=lambda: np.repeat((1 - (np.arange(40) + .5) / 40)[:, None, None], 40, 1).repeat(3, 2) * 255)
# Tramos escritos en su sitio que comparten la lista de los siguientes: siete pisos de 40.
def pisos(k=40, n=6):
    t = lambda i: (f'<</FunctionType 3/Domain[0 1]/Functions {i} 0 R/Bounds[' + ' '.join(f'{.95 + j * .001:.3f}' for j in range(k - 1)) + ']/Encode[0 1 ' + '1 1 ' * (k - 1) + ']>>')
    o = [(11, t(12).encode()), *((12 + i, ('[' + t(13 + i) * k + ']').encode()) for i in range(n)), (12 + n, ('[' + '<</FunctionType 2/Domain[0 1]/N 1/C0[1 0 0]/C1[0 0 1]>>' * k + ']').encode())]
    return pdf('/S sh', '/Shading<</S 10 0 R>>', [(10, b'<</ShadingType 2/ColorSpace/DeviceRGB/Coords[0 0 400 0]/Extend[true true]/Function 11 0 R>>'), *o])
caso('funcion', 'pisos-de-tramos', pisos(), None, segundos=30)

# ---- contenido en muchos flujos pequeños: se dibuja entero, quepa o no en lo que se infla de una vez
def con_flujos(k):
    b = [f'{i / k:.3f} 0.3 {i % 7 / 7:.2f} rg {i % 200 * 2} {i // 200 * 2} 2 2 re f'.encode() for i in range(k)]; lista = ' '.join(f'{10 + i} 0 R' for i in range(k))
    return pdf('', objetos=[(3, f'<</Type/Page/Parent 2 0 R/MediaBox[0 0 {LADO} {LADO}]/Resources<<>>/Contents[{lista}]>>'.encode()), *((10 + i, flujo('', d)) for i, d in enumerate(b))]), pdf(b'\n'.join(b))
for k in (300, 20000, 40000): d, ig = con_flujos(k); caso('contenido', f'{k}-flujos', d, None, igual=ig)


# ---- texturas y patrones
def hojas(lado, giro=0, extra='', n=1):
    f = ''.join(f'{R.random():.2f} {R.random():.2f} {R.random():.2f} rg {circulo(R.uniform(0, 1000), R.uniform(0, 1000), R.uniform(20, 160))} f ' for _ in range(500))
    c, s = math.cos(giro) * lado / 1000, math.sin(giro) * lado / 1000
    return pdf(extra + ''.join(f'q {c:.5f} {s:.5f} {-s:.5f} {c:.5f} {60 + 90 * i} {60 + 60 * i} cm /F Do Q ' for i in range(n)), '/XObject<</F 10 0 R>>' + GS.replace('/CA', '/ca'), [(10, flujo('/Type/XObject/Subtype/Form/BBox[0 0 1000 1000]/Group<</S/Transparency/CS/DeviceRGB/I true>>', f.encode()))])
caso('texturas', 'control', hojas(120, n=3), 1); caso('texturas', 'girada', hojas(120, .5, n=2), 1); caso('texturas', 'grande', hojas(330), 0)
caso('texturas', 'multiplica', hojas(150, extra='0.9 0.7 0.5 rg 0 0 400 400 re f /M gs ', n=2), 1); caso('texturas', 'translucida', hojas(150, extra='/T gs ', n=3), 1)
def cuadro(a, c):
    r = np.full((LADO, LADO, 3), 255.); r[20:380, 20:380] = [255 * (1 - a + a * v) for v in c]; return r
def patron(paso, extra='', tipo=1):
    d = f'/Type/Pattern/PatternType 1/PaintType {tipo}/TilingType 1/BBox[0 0 10 10]/XStep {paso}/YStep {paso}/Resources<<>>/Matrix[{extra or "1 0 0 1 0 0"}]'
    col = '' if tipo == 2 else '0.9 0.1 0.2 rg '; return pdf(('/Pattern cs /P scn ' if tipo == 1 else '/C cs 0 0.3 0.8 /P scn ') + '20 20 360 360 re f', '/Pattern<</P 10 0 R>>/ColorSpace<</C[/Pattern/DeviceRGB]>>', [(10, flujo(d, (col + '0 0 5 5 re f 6 6 3 3 re f').encode()))])
caso('mosaico', 'normal', patron(10), None); caso('mosaico', 'menudo', patron(10, '.02 0 0 .02 0 0'), None, verdad=lambda: cuadro(.34, (.9, .1, .2))); caso('mosaico', 'girado', patron(10, '1.2 .7 -.7 1.2 3 4'), None, tope=2.5)
caso('mosaico', 'con-hueco', patron(17), None); caso('mosaico', 'pisandose', patron(7), None, tope=2.5); caso('mosaico', 'sin-color', patron(10, tipo=2), None)
def celda(cont, m, pagina='20 20 360 360 re f'): return pdf('/Pattern cs /P scn ' + pagina, '/Pattern<</P 10 0 R>>', [(10, flujo(f'/Type/Pattern/PatternType 1/PaintType 1/TilingType 1/BBox[-10 -30 50 30]/XStep 60/YStep 60/Resources<<>>/Matrix[{m}]', cont.encode()))])
def liso(c): return lambda: cuadro(1, c)
# Celdas sin huecos: por la junta no puede asomar el fondo, sea relleno, marco en trazo o par-impar. Y si un lado está vacío, no se alarga.
for n_, m_ in (('recta', '1.013 0 0 .987 3.3 4.7'), ('girada', '1.1 .43 -.43 1.1 3.3 4.7'), ('sesgada', '1.2 .1 .6 .9 1 2')):
    caso('mosaico', 'junta-relleno-' + n_, celda('0 1 0 rg -10 -30 60 60 re f 0.2 0.3 0.7 rg -10 -30 30 60 re f 20 -30 m 50 -30 l 50 30 l 20 30 l h f', m_), None, verdad=liso((.2, .3, .7)))
    caso('mosaico', 'junta-marco-' + n_, celda('0 1 0 rg -10 -30 60 60 re f 0.2 0.3 0.7 RG 0.2 0.3 0.7 rg 20 w 0 -20 40 40 re S -5 -25 50 50 re f', m_), None, verdad=liso((.2, .3, .7)))
    caso('mosaico', 'junta-medio-vacia-' + n_, celda('0.2 0.3 0.7 rg 20 -30 30 60 re f', m_), None)


# ---- discontinua
def rayas(d, w=6, extra=''): return pdf(extra + f'{w} w {d} d ' + ' '.join(f'20 {y} m 380 {y + 9} l S' for y in range(20, 380, 25)))
caso('discontinua', 'finisima', rayas('[.0003 .0002] 0'), None, igual=pdf('/T gs 6 w ' + ' '.join(f'20 {y} m 380 {y + 9} l S' for y in range(20, 380, 25)), GS.replace('0.4', '0.6'))); caso('discontinua', 'medio-pixel', rayas('[.3 .2] 0'), None); caso('discontinua', 'visible', rayas('[9 4 2 4] 3'), None)
caso('discontinua', 'remate-redondo', rayas('[.3 9] 0', extra='1 J '), None); caso('discontinua', 'remate-que-tapa', rayas('[.0003 .0002] 0', extra='1 J '), None)

# Guiones de largo cero: puntos. El primero cae justo donde empieza la línea o donde la deja la fase, y con remate cuadrado llevan la dirección de la línea.
def cortas(pre, fin=''): return pdf(pre + ' 12 w ' + ' '.join(f'{x} {y} m {x + 9} {y + 4} l{fin and f" {x + 9} {y + 4} l"}' for x in range(15, 390, 25) for y in range(15, 390, 25)) + ' S')
caso('discontinua', 'punto-al-empezar', cortas('1 J [0 40] 0 d'), None); caso('discontinua', 'punto-en-la-fase', cortas('1 J [5 10 0 40] 15 d'), None)
caso('discontinua', 'fase-tras-el-punto', cortas('1 J [5 10 0 40] 15.01 d'), None); caso('discontinua', 'punto-cuadrado', cortas('2 J [0 7] 0 d'), None); caso('discontinua', 'punto-sin-remate', cortas('0 J [0 7] 0 d'), None)
caso('discontinua', 'acaba-repetido', cortas('2 J', 'x'), None); caso('discontinua', 'acaba-en-esquina', pdf('2 J 12 w [10 20] 0 d ' + ' '.join(f'{x} {y} m {x + 10} {y} l {x + 10} {y + 5} l' for x in range(15, 380, 30) for y in range(15, 380, 25)) + ' S'), None)


# ---- cadena
def cadena(n=1500, que='', raro=700):
    """Página i: un cuadro cuyo sitio y color dependen de i. Nodo j: Kids [página j, nodo j+1]; lo heredado, en el primero y a mitad."""
    o = {1: '<</Type/Catalog/Pages 10 0 R>>'}; nodo = lambda j: 10 + 3 * j
    for j in range(n):
        k = nodo(j); ult = j == n - 1; cu = n - j; her = ''
        if j == 0: her = '/MediaBox[0 0 400 400]/Resources<<>>'
        if j == n // 2: her = '/MediaBox[0 0 400 200]/Rotate 90'
        hijos = f'{k + 1} 0 R' + ('' if ult else f' {nodo(j + 1)} 0 R')
        if j == raro:
            if que == 'cuenta-mal': cu -= 3
            if que == 'al-reves': hijos = f'{nodo(j + 1)} 0 R {k + 1} 0 R'
            if que == 'ciclo': hijos = f'{k + 1} 0 R {nodo(j - 5)} 0 R'
        padre = '' if j == 0 else f'/Parent {nodo(j - 1)} 0 R'; o[k] = f'<</Type/Pages{padre}/Kids[{hijos}]/Count {cu}{her}>>'
        o[k + 1] = f'<</Type/Page/Parent {k} 0 R/Contents {k + 2} 0 R>>'
        if j == raro and que == 'dos-nodos':          # la página, dentro de un nodo suyo
            o[k] = f'<</Type/Pages{padre}/Kids[{10 + 3 * n} 0 R {nodo(j + 1)} 0 R]/Count {cu}{her}>>'; o[10 + 3 * n] = f'<</Type/Pages/Parent {k} 0 R/Kids[{k + 1} 0 R]/Count 1>>'
    flu = {nodo(j) + 2: flujo('', f'{j % 7 / 7:.2f} {j % 11 / 11:.2f} {j % 5 / 5:.2f} rg {j % 40 * 8} {j % 23 * 7} 60 40 re f'.encode()) for j in range(n)}
    s = bytearray(b'%PDF-1.7\n'); en = {}; prox = 11 + 3 * n; nums = sorted(o)
    for k in flu: en[k] = (1, len(s), 0); s += b'%d 0 obj\n' % k + flu[k] + b'\nendobj\n'
    for i in range(0, len(nums), 200):
        tr = nums[i:i + 200]; cab, cu = '', ''
        for x in tr: cab += f'{x} {len(cu)} '; cu += o[x] + '\n'
        for q, x in enumerate(tr): en[x] = (2, prox, q)
        en[prox] = (1, len(s), 0); s += b'%d 0 obj\n' % prox + flujo(f'/Type/ObjStm/N {len(tr)}/First {len(cab)}', (cab + cu).encode()) + b'\nendobj\n'; prox += 1
    en[prox] = (1, len(s), 0); t = b''.join(struct.pack('>BIH', *en.get(i, (0, 0, 0))) for i in range(prox + 1)); x = len(s)
    s += b'%d 0 obj\n' % prox + flujo(f'/Type/XRef/Size {prox + 1}/W[1 4 2]/Root 1 0 R', t) + b'\nendobj\nstartxref\n%d\n%%%%EOF\n' % x
    return bytes(s)
PG = [1, 2, 650, 699, 760, 1499]
caso('cadena', 'control', cadena(), 1, paginas=PG); caso('cadena', 'dos-nodos', cadena(que='dos-nodos'), 0, paginas=PG)
caso('cadena', 'cuenta-mal', cadena(que='cuenta-mal'), 0, paginas=[1, 2, 650]); caso('cadena', 'al-reves', cadena(que='al-reves'), 0, paginas=[1, 650, 700, 701, 1499, 1500]); caso('cadena', 'ciclo', cadena(que='ciclo'), 0, paginas=[1, 650])

# ---- trozos: contenidos de más de 8 MB, con el estado cambiando por todas partes. Con la ruta y sin ella, los mismos bytes
LETRA = '/Font<</F<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>/G<</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>>>'
def revuelto(sem, megas=9, medio='', hondo=0, letras='abc', q_de_mas=False, path=0):
    g = random.Random(sem); u = g.uniform; o = ['q ' * hondo]; n = len(o[0]); niv = hondo; puesto = False
    v = lambda a, b: f'{u(a, b):.2f}'
    while n < megas << 20:
        k = g.random()
        if k < .10: t = 'q '; niv += 1
        elif k < .20 and niv: t = 'Q '; niv -= 1
        elif k < .24 and niv: t = f'{u(.97, 1.03):.4f} {u(-.02, .02):.4f} {u(-.02, .02):.4f} {u(.97, 1.03):.4f} {v(-2, 2)} {v(-2, 2)} cm '
        elif k < .30: t = f'{v(0, 1)} {v(0, 1)} {v(0, 1)} {g.choice(["rg", "RG"])} '
        elif k < .33: t = g.choice([f'/DeviceGray cs {v(0, 1)} sc ', f'/DeviceRGB CS {v(0, 1)} 0 {v(0, 1)} SCN ', f'{v(0, 1)} g ', '/DeviceRGB cs '])
        elif k < .40: t = g.choice([f'{v(.2, 3)} w ', '1 J ', '0 J ', '1 j ', '0 j ', '3 M ', f'[{v(2, 6)} 3] 0 d ', '[] 0 d ', f'{v(80, 120)} Tz ', f'{v(0, 1)} Tc ', f'{v(4, 9)} TL ', '/G 6 Tf ', '/F 7 Tf '])
        elif k < .50: t = f'BT /{g.choice("FG")} {v(4, 20)} Tf {v(0, 380)} {v(0, 380)} {g.choice(["Td", "TD"])} ({"".join(g.choice(letras) for _ in range(5))}) Tj T* (cb) Tj ET '
        elif k < .75: t = f'{v(0, 380)} {v(0, 380)} {v(1, 9)} {v(1, 9)} re {g.choice(["f", "S", "f*"])} '
        else: t = f'{v(0, 390)} {v(0, 390)} m {v(0, 390)} {v(0, 390)} l {v(0, 390)} {v(0, 390)} l ' + g.choice(['h f ', 'S ', 's ', 'n '])
        t += '%' + 'x' * 290 + '\n'          # comentarios: pesa mucho y dibuja poco
        if not puesto and n > megas << 19:
            puesto = True; t = medio + '\n' + t
            if path: t = '0 0 1 RG 0.3 w ' + ' '.join(f'{v(0, 390)} {v(0, 390)} m {v(0, 390)} {v(0, 390)} l' for _ in range(path)) + ' S\n' + t
        o.append(t); n += len(t)
    return ''.join(o) + ('Q ' * (niv + 5) if q_de_mas else '')
def trozo(nombre, salta, res='', objs=(), **k): caso('trozos', nombre, pdf(revuelto(len(nombre), **k), LETRA + res, objs), salta, exacta=1, tope=3)
trozo('control', 1)
trozo('hondo', 1, hondo=40)                   # se cierran niveles que abrió otro trozo
trozo('path-entre-trozos', 1, path=120000)    # un solo path que ocupa varios
trozo('letra-nueva', 1, letras='abcdefghijklmnopqrstuvwxyzABCDEFGHIJ')
trozo('Q-de-mas', 0, q_de_mas=True, megas=9)
trozo('recorte-en-medio', 1, medio='60 60 300 280 re W n')
trozo('gs-en-medio', 1, '/ExtGState<</T<</ca 0.5/CA 0.4>>>>', medio='/T gs')
trozo('texto-sin-cerrar', None, medio='BT /F 9 Tf 9 9 Td (a) Tj 0 0 1 rg 50 50 40 40 re f')
trozo('orden-desconocida', 0, medio='1 0 0 0 k')
trozo('matrices-seguidas', None, medio='1.001 0 0 0.999 0 0 cm ' * 400)
trozo('fuente-que-falta', 0, medio='BT /Nada 9 Tf ET')
trozo('muchos-q', None, medio='q 1 w ' * 90)
SALTA = {'puntos': r'^puntos: (\d|grandes)', 'recortes': '^recortes:', 'imagen': '^imagen:', 'reticula': '^reticula:', 'agujas': '^agujas:', 'bucle': r'función:.* [1-9]\d* repetidas', 'funcion': r'función:.* [1-9]\d* repetidas', 'rondas': 'con rondas', 'texturas': 'textura de grupo', 'cadena': r'^cadena: \d', 'tinta': '^tinta:', 'trozos': r'^ *interpretar en \d'}
APAGABLE = {'puntos', 'rondas', 'recortes', 'cadena', 'agujas', 'bucle', 'texturas', 'trozos', 'tinta'}


SEGUNDOS, TAM = 120, LADO              # los del caso
def dibuja(f, sal, pags, lado=None, **env):
    lado = lado or TAM
    r = subprocess.run([A.binario, f, str(lado), sal, *map(str, pags)], capture_output=True, text=True, timeout=SEGUNDOS, env={**os.environ, 'MOTOR_CRONICA': '1', **env}); v = []
    for n in pags:
        try:
            with open(f'{sal}_p{n}.ppm', 'rb') as g: d = g.read()
            w, h = map(int, d.split(b'\n', 3)[1].split()); v.append(np.frombuffer(d[-w * h * 3:], np.uint8).reshape(h, w, 3).astype(float))
        except FileNotFoundError: v.append(None)
    return v, r.stderr, r.returncode


def fino(f, sal, pags, k=4, **env):      # a k veces el tamaño y reducido: ahí el suavizado de cada uno ya no cuenta
    return [None if a is None else a[:a.shape[0] // k * k, :a.shape[1] // k * k].reshape(a.shape[0] // k, k, a.shape[1] // k, k, 3).mean((1, 3)) for a in dibuja(f, sal, pags, LADO * k, **env)[0]]


def dif(x, y):
    d = 0
    for a, b in zip(x, y):
        if (a is None) != (b is None): return float('inf')
        if a is not None: h, w = min(a.shape[0], b.shape[0]), min(a.shape[1], b.shape[1]); d = max(d, float(np.abs(a[:h, :w] - b[:h, :w]).mean()))
    return d


mal = 0
print(f'{"ruta":12s}{"PDF":24s}{"salta":>7s}{"reserva":>9s}{"sin ruta":>10s}{"MuPDF":>10s}{"cuenta":>9s}')
with tempfile.TemporaryDirectory() as t:
    for ruta, nombre, datos, salta, k in CASOS:
        if A.rutas and ruta not in A.rutas: continue
        f = f'{t}/{ruta}-{nombre}.pdf'; open(f, 'wb').write(datos); pg = k.get('paginas', [1]); q = []; SEGUNDOS = k.get('segundos', 120) * (4 if A.memoria else 1); TAM = k.get('lado', LADO)
        if A.guarda: os.makedirs(AQUI + '/rotos', exist_ok=True); open(f'{AQUI}/rotos/{ruta}-{nombre}.pdf', 'wb').write(datos)
        try: x, e, rc = dibuja(f, t + '/x', pg)
        except subprocess.TimeoutExpired: mal += 1; print(f'{ruta:12s}{nombre:24s}  no acaba en {SEGUNDOS} s', flush=True); continue
        si = bool(re.search(SALTA.get(ruta, '$^'), e, re.M)); res = 'a la reserva' in e
        if rc < 0: q.append(f'cae con la señal {-rc}')
        if A.memoria: e += dibuja(f, t + '/y', pg, MOTOR_SIN=ruta)[1] if ruta in APAGABLE else ''
        if 'Sanitizer' in e or 'runtime error' in e: q.append('avisa: ' + next(l for l in e.splitlines() if 'Sanitizer' in l or 'runtime error' in l))
        if salta is not None and si != bool(salta): q.append('salta y no debía' if si else 'no salta')
        if A.memoria: mal += bool(q); print(f'{ruta:12s}{nombre:24s}  {"; ".join(q)}', flush=True); continue
        d1 = dif(x, dibuja(f, t + '/y', pg, MOTOR_SIN=ruta)[0]) if ruta in APAGABLE else 0
        if d1 > (0 if 'exacta' in k else k.get('cerca', k.get('tope', 1.5))): q.append('cambia sin la ruta')
        d2 = d3 = None
        if 'verdad' in k:                    # como mucho medio nivel; donde manda el suavizado de los recortes, no peor que MuPDF a este tamaño
            ve = [k['verdad']()]; a, b, c, d = k.get('zona', (0, LADO, 0, LADO)); d3 = dif([v[a:b, c:d] for v in x], [v[a:b, c:d] for v in ve]) if x[0] is not None else float('inf')
            if ruta == 'recortes': d2 = dif(dibuja(f, t + '/z', pg, MOTOR_RESERVA='1')[0], ve)
            if d3 > max(.5, (d2 or 0) * 1.02): q.append('no es lo que sale de la cuenta')
        elif 'igual' in k: open(t + '/i.pdf', 'wb').write(k['igual']); d2 = dif(x, fino(t + '/i.pdf', t + '/z', pg, MOTOR_RESERVA='1')); q += ['no es igual que el equivalente'] if d2 > 1.5 else []
        else: d2 = dif(x, fino(f, t + '/z', pg, MOTOR_RESERVA='1')); q += ['no se parece a MuPDF'] if d2 > k.get('tope', 1.5) else []
        mal += bool(q); n = lambda v: '-' if v is None else f'{v:.3f}'
        print(f'{ruta:12s}{nombre:24s}{"sí" if si else "no":>7s}{"sí" if res else "no":>9s}{n(d1):>10s}{n(d2):>10s}{n(d3):>9s}  {"; ".join(q)}', flush=True)
print(f'{mal} mal'); sys.exit(mal > 0)
