#!/usr/bin/env python3
"""Lo que se comparte o se atajea entre páginas no puede cambiar el dibujo.

    python3 pruebas/paginas.py [BINARIO]

- Árboles de páginas con /Count falso, nodos sin /Type o /Parent cambiado: cada página es la que da MuPDF.
- Un mismo formulario en muchas páginas, con otros recursos y otra matriz: igual en un proceso que página a página.
- Un contenido largo, que se lee en trozos: el mismo dibujo con cualquier número de hilos.
- Una página con imágenes que va a la reserva: el mismo dibujo en todas las pasadas y con un hilo.
"""
import hashlib, os, random, subprocess, sys, tempfile, zlib
AQUI = os.path.dirname(os.path.abspath(__file__)); BIN = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, '../legio'))


def flujo(d, x): z = zlib.compress(x); return f'<<{d}/Filter/FlateDecode/Length {len(z)}>>stream\n'.encode() + z + b'\nendstream'
def monta(o):
    s, pos, m = b'%PDF-1.7\n', {}, max(o) + 1
    for n, x in sorted(o.items()): pos[n] = len(s); s += b'%d 0 obj\n%s\nendobj\n' % (n, x if isinstance(x, bytes) else x.encode())
    return s + b'xref\n0 %d\n0000000000 65535 f \n' % m + b''.join(b'%010d 00000 n \n' % pos[n] if n in pos else b'0000000000 00000 f \n' for n in range(1, m)) + b'trailer<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % (m, len(s))


def arbol(que):
    """Raíz (2) -> nodos 10, 11, 12 con 3, 4 y 2 páginas; cada página, de un gris distinto."""
    o = {1: '<</Type/Catalog/Pages 2 0 R>>'}; n = 0; cuentas = {10: 3, 11: 4, 12: 2}
    for nodo, c in cuentas.items():
        for i in range(c):
            p = 20 + n; o[p] = f'<</Type/Page/Parent {nodo} 0 R/MediaBox[0 0 100 100]/Contents {40 + n} 0 R>>'; o[40 + n] = flujo('', f'{n / 10:.1f} 0.5 {1 - n / 10:.1f} rg 0 0 100 100 re f'.encode()); n += 1
    k, d = {10: '20 0 R 21 0 R 22 0 R', 11: '23 0 R 24 0 R 25 0 R 26 0 R', 12: '27 0 R 28 0 R'}, {x: (f'/Type/Pages/Parent 2 0 R', c) for x, c in cuentas.items()}; total, hijos = 9, '10 0 R 11 0 R 12 0 R'
    if que == 'cuenta-corta': d[10] = (d[10][0], 2)
    if que == 'cuenta-larga': d[10] = (d[10][0], 5)
    if que == 'se-compensan': d[10], d[11] = (d[10][0], 4), (d[11][0], 3)
    if que == 'total-falso': total = 12
    if que == 'negativa': d[11] = (d[11][0], -4)
    if que == 'enorme': d[11] = (d[11][0], 9999999999)
    if que == 'sin-tipo': d[11] = ('/Parent 2 0 R', 4)
    if que == 'otro-padre': d[11] = ('/Type/Pages/Parent 12 0 R', 4)
    if que == 'ciclo': k[12] = '27 0 R 2 0 R'
    if que == 'pagina-con-hijos': o[21] = o[21].replace('/Contents', '/Kids[28 0 R]/Contents')
    for x, (t, c) in d.items(): o[x] = f'<<{t}/Kids[{k[x]}]/Count {c}>>'
    o[2] = f'<</Type/Pages/Kids[{hijos}]/Count {total}>>'; return monta(o), 9


def formularios():
    """Siete páginas: el mismo formulario, que toma el color de los recursos de cada página o de los suyos."""
    o = {1: '<</Type/Catalog/Pages 2 0 R>>', 2: '<</Type/Pages/Kids[' + ' '.join(f'{10 + i} 0 R' for i in range(7)) + ']/Count 7>>'}
    o[5] = flujo('/Type/XObject/Subtype/Form/BBox[0 0 60 60]', b'/T gs 0 0 50 50 re f ' + b'10 10 5 5 re f 1 0 0 rg ' * 40)
    for i in range(7):
        o[10 + i] = f'<</Type/Page/Parent 2 0 R/MediaBox[0 0 100 100]/Contents {30 + i} 0 R/Resources<</XObject<</F 5 0 R>>/ExtGState<</T<</ca 0.{i + 2}>>>>>>>>'
        o[30 + i] = flujo('', f'0 0.{i} 0.8 rg {1 + i / 9:.3f} {i / 20} 0 1 {3 * i} 5 cm /F Do'.encode())
    return monta(o), 7


def imagenes():
    x = bytes((i * 37 + j * 11 + i * j) & 255 for i in range(64) for j in range(64)); o = {1: '<</Type/Catalog/Pages 2 0 R>>', 2: '<</Type/Pages/Kids[3 0 R]/Count 1>>', 4: flujo('', b'q 400 90 -80 380 60 9 cm /I Do Q /S sh ' + b'q 90 0 0 90 20 20 cm /I Do Q ')}
    o[3] = '<</Type/Page/Parent 2 0 R/MediaBox[0 0 500 500]/Contents 4 0 R/Resources<</XObject<</I 5 0 R>>/Shading<</S<</ShadingType 1/ColorSpace/DeviceGray/Domain[0 1 0 1]/Matrix[90 0 0 90 300 300]/Function<</FunctionType 4/Domain[0 1 0 1]/Range[0 1]/Length 4>>>>>>>>>>'
    o[5] = flujo('/Type/XObject/Subtype/Image/Width 64/Height 64/BitsPerComponent 8/ColorSpace/DeviceGray/Decode[1 0]/Interpolate true', x); return monta(o), 1


def una(c): return monta({1: '<</Type/Catalog/Pages 2 0 R>>', 2: '<</Type/Pages/Kids[3 0 R]/Count 1>>', 3: '<</Type/Page/Parent 2 0 R/MediaBox[0 0 400 400]/Contents 4 0 R>>', 4: flujo('', c.encode())})
def largos():
    """Contenidos de varios megas, que se leen en trozos según los hilos: ningún corte se puede notar."""
    R = random.Random(4); pt = lambda: f'{R.uniform(100, 300):.2f} {R.uniform(100, 300):.2f}'
    ps = ''.join(f'{x} {y} m {x} {y} l S\n' for _ in range(3) for x, y in ((100 + i % 800 / 4, 100 + i // 800 / 4) for i in range(120000)))   # macizo, en cuartos: exactos en float
    yield 'puntos', '1 J 3 w .1 .4 .2 RG\n' + ps
    yield 'piezas-del-mismo-color', '.1 .2 .7 rg\n' + ''.join(f'{x:.3f} {y:.3f} .73 .61 re f\n' for x, y in ((50 + i % 400 * .73, 50 + i // 400 * .61) for i in range(190000)))
    yield 'lineas', '.4 w ' + ''.join(f'{R.random():.2f} 0 0 RG {pt()} m {pt()} l S\n' for _ in range(90000))


def cual(d): return round(d[-3 * 100 * 200 + 300] / 25.5)      # el rojo de un píxel dice qué página es
def dibuja(f, pags, t, lado=200, firma=lambda d: hashlib.md5(d).hexdigest(), **env):
    for g in os.listdir(t):
        if g.startswith('x_'): os.remove(f'{t}/{g}')
    r = subprocess.run([BIN, f, str(lado), f'{t}/x', *map(str, pags)], capture_output=True, timeout=120, env={**os.environ, **env}); v = []
    for n in pags:
        try: v.append(firma(open(f'{t}/x_p{n}.ppm', 'rb').read()))
        except FileNotFoundError: v.append(None)
    return v, r.returncode < 0 or b'runtime error' in r.stderr or b'Sanitizer' in r.stderr


mal = 0
def dice(n, bien, que=''):
    global mal
    mal += not bien; print(f'{n:28s}{"bien" if bien else "MAL"}  {que}')
with tempfile.TemporaryDirectory() as t:
    f = f'{t}/a.pdf'
    for q in ('bueno', 'cuenta-corta', 'cuenta-larga', 'se-compensan', 'total-falso', 'negativa', 'enorme', 'sin-tipo', 'otro-padre', 'ciclo', 'pagina-con-hijos'):
        d, n = arbol(q); open(f, 'wb').write(d); solas = []; cae = 0
        for p in range(1, n + 1): v, c = dibuja(f, [p], t, firma=cual); solas += v; cae |= c
        juntas, c2 = dibuja(f, range(1, n + 1), t, firma=cual); ref = [dibuja(f, [p], t, firma=cual, MOTOR_RESERVA='1')[0][0] for p in range(1, n + 1)]
        dice('árbol ' + q, solas == ref and juntas == ref and not (cae or c2), '' if solas == ref == juntas else f'solas {sum(a != b for a, b in zip(solas, ref))}, juntas {sum(a != b for a, b in zip(juntas, ref))} distintas de MuPDF')
        if q == 'bueno' and len(set(ref)) != n: dice('  (las páginas no se distinguen)', False)
    d, n = formularios(); open(f, 'wb').write(d); solas = [dibuja(f, [p], t)[0][0] for p in range(1, n + 1)]; v, c = dibuja(f, range(1, n + 1), t); w, c2 = dibuja(f, list(range(n, 0, -1)), t)
    dice('formulario repetido', v == solas == w[::-1] and len(set(v)) == n and None not in v and not (c or c2))
    d, n = imagenes(); open(f, 'wb').write(d); vs = [dibuja(f, [1], t, 1000) for _ in range(8)] + [dibuja(f, [1], t, 1000, MOTOR_HILOS='1')]
    dice('reserva con imágenes', len({x[0][0] for x in vs}) == 1 and vs[0][0][0] is not None and not any(x[1] for x in vs), f'{len({x[0][0] for x in vs})} dibujos en 9 pasadas')
    for n, c in largos():
        open(f, 'wb').write(una(c)); vs = [dibuja(f, [1], t, 700, MOTOR_HILOS=str(h)) for h in (1, 3, 16, 16)]
        dice('largo: ' + n, len({x[0][0] for x in vs}) == 1 and vs[0][0][0] is not None and not any(x[1] for x in vs), f'{len(c) / 1e6:.1f} MB, {len({x[0][0] for x in vs})} dibujos con 1, 3 y 16 hilos')
print(f'{mal} mal'); sys.exit(mal > 0)
