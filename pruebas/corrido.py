#!/usr/bin/env python3
"""Leer el contenido según se infla no puede cambiar el dibujo.

    python3 pruebas/corrido.py [BINARIO]        o        --casos CARPETA

Contenidos de varios MB que ponen en los cortes lo que un lector a medias confundiría. Cada uno se dibuja leyendo según se infla (MOTOR_CORRIDO=1) con
2, 3 y 16 hilos, y por el camino normal (MOTOR_SIN=corrido) con uno: tienen que salir los mismos bytes. Se dice además si la ruta aguanta o se retira.
"""
import hashlib, os, random, subprocess, sys, tempfile, zlib
BIN = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../legio'))


def flujo(d, x): z = zlib.compress(x); return f'<<{d}/Filter/FlateDecode/Length {len(z)}>>stream\n'.encode() + z + b'\nendstream'
def monta(o):
    s, pos, m = b'%PDF-1.7\n', {}, max(o) + 1
    for n, x in sorted(o.items()): pos[n] = len(s); s += b'%d 0 obj\n%s\nendobj\n' % (n, x if isinstance(x, bytes) else x.encode())
    return s + b'xref\n0 %d\n0000000000 65535 f \n' % m + b''.join(b'%010d 00000 n \n' % pos[n] if n in pos else b'0000000000 00000 f \n' for n in range(1, m)) + b'trailer<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % (m, len(s))


R = random.Random(11); n = lambda a=1000: f'{R.random() * a:.4f}'


def cajas(k): return [f'{n(1)} {n(1)} {n(1)} rg {n()} {n()} {n(9)} {n(9)} re f\n' for _ in range(k)]
def mete(k, cada, que):
    s = cajas(k)
    for i in range(cada, k, cada): s[i] = que(i) + s[i]
    return ''.join(s).encode()


K = 130000                                                # unos 3,3 MB comprimidos: siete trozos de inflar
largo = lambda x: ' '.join(x for _ in range(4000))        # más de 64 KB de lo mismo: algún corte cae dentro
CASOS = {
    'cajas': [mete(K, K, str)],
    'comentario': [mete(K, 900, lambda i: '% ' + largo('0 0 1 rg 0 0 999 999 re f') + '\n')],
    'cadena': [mete(K, 900, lambda i: 'BT /F 9 Tf 9 9 Td (' + largo('Q \\( ( S ) f') + ') Tj ET\n')],
    'hexadecimal': [mete(K, 900, lambda i: 'BT /F 9 Tf 9 9 Td <' + largo('41 42') + '> Tj ET\n')],
    'diccionario': [mete(K, 900, lambda i: '/P <</A [' + largo('1 /f (S) true') + ']>> BDC EMC\n')],
    'matrices': [mete(K, 50, lambda i: f'q 1 0 0 1 {n(9)} 0 cm {n(1)} g 0 0 5 5 re f Q /G gs\n')],
    'imagen-suelta': [mete(K, 9000, lambda i: 'q 20 0 0 20 50 50 cm BI /W 2 /H 2 /CS /G /BPC 8 ID abcd EI Q\n')],
    'operador-raro': [mete(K, 9000, lambda i: '1 2 3 nada\n')],
    'operandos-de-sobra': [mete(K, 3000, lambda i: '1 2 3 4 5 6 7 8 9 0 0 5 5 re f\n')],
    'espacios': [mete(K, 3000, lambda i: ' ' * 200000)],
    'puntos': [(''.join(f'{(a := n())} {(b := n())} m {a} {b} l S\n' for _ in range(300000)) + '9 w 1 J 5 5 m 5 5 l S').encode()],
    'path-largo': [('0.2 w ' + ''.join(f'{n()} {n()} m {n()} {n()} l\n' for _ in range(250000)) + 'S').encode()],
}
def caja():
    x, y, w, h = (R.random() * 900, R.random() * 900, R.random() * 90, R.random() * 90); q = [(x, y), (x + w, y), (x + w, y + h), (x, y + h)]
    if R.random() < .3: q.insert(1, (x + w / 2, y))       # un vértice de más
    if R.random() < .3: q.append(q[0])                    # vuelve al principio antes de cerrar
    if R.random() < .5: q = [q[0]] + q[:0:-1]             # al revés
    return ' l '.join(f'{a:.3f} {b:.3f}' for a, b in q).replace(' l ', ' m ', 1) + ' l h\n'
PRE = ''.join(cajas(90000))                               # dibujo corriente delante: sin varios trozos no se reparte nada
def trazo(antes, *otros, fin='S', k=90000):               # y un solo path larguísimo de rectángulos, con otras cosas entre medias
    return [(PRE + antes + ' ' + ''.join(R.choice(otros)() if otros and i % 97 == 50 else caja() for i in range(k)) + fin).encode()]
re_ = lambda: f'{n()} {n()} {n(90)} {n(90)} re\n'
SIN = {'discontinuos', 'transparentes'}                   # estos no se pueden partir; los demás, sí o sí
TRAZOS = {
    'marcos': trazo('.5 w .1 .3 .6 RG'), 'marcos-re': [(PRE + '2 w ' + ''.join(re_() for _ in range(180000)) + 's').encode()],
    'marcos-y-macizos': trazo('6 w', lambda: f'{n()} {n()} 2 {n(9)} re\n', lambda: f'{n()} {n()} {n(9)} 0 re\n', lambda: f'{n()} {n()} 0 0 re\n'),
    'finos-y-otros': trazo('.05 w', re_, lambda: f'{n()} {n()} m {n()} {n()} l {n()} {n()} l h\n', lambda: f'{n()} {n()} m\n', fin='s'),
    'sigue-tras-re': trazo('1 w', lambda: re_() + f'{n()} {n()} l {n()} {n()} l\n', lambda: caja() + f'{n()} {n()} l h\n', lambda: f'{n()} {n()} m {n()} {n()} {n()} {n()} {n()} {n()} c h\n'),
    'finos-girados': trazo('.8 .6 -.6 .8 200 0 cm .3 w', re_), 'finos-girados-y-otros': trazo('1 J .8 .6 -.6 .8 200 0 cm .3 w', re_, lambda: f'{n()} {n()} m {n()} {n()} l\n', lambda: f'{n()} {n()} m\n', lambda: f'{n()} {n()} m {n()} {n()} {n()} {n()} {n()} {n()} c h\n'),
    'girados': trazo('.8 .6 -.6 .8 200 0 cm 1 w', re_), 'de-lado': trazo('0 1 -1 0 1000 0 cm 3 w', re_), 'redondos': trazo('1 j 5 w', re_),
    'union-en-bisel': trazo('2 j 5 w', re_), 'discontinuos': trazo('[9 4] 0 d 1 w', re_), 'transparentes': trazo('/G gs 4 w', re_),
}
CASOS.update(TRAZOS)
s = mete(K, K, str); m = len(s) // 3
corte = s.index(b' ', m)
CASOS['varios'] = [s[:corte], s[corte:2 * m], b'', s[s.index(b'\n', 2 * m):]]
CASOS['numero-partido'] = [s[:corte + 3], s[corte + 3:]]  # entre flujos hay un blanco: un número partido son dos
CASOS['comentario-al-final'] = [s[:s.index(b'\n', m)] + b'\n% 1 g 0 0 999 999 re f', s[s.index(b'\n', m):]]
CASOS['cadena-entre-flujos'] = [s + b'BT /F 9 Tf 9 9 Td (abc', b' S f) Tj ET 0 0 50 50 re f']
CASOS['acaba-a-medias'] = [s + b'0 0 500']
def pdf(partes, daño=None):
    z = [flujo('', p) for p in partes]
    if daño == 'truncado': x = zlib.compress(partes[0]); x = x[:len(x) * 2 // 3]; z[0] = b'<</Filter/FlateDecode/Length %d>>stream\n' % len(x) + x + b'\nendstream'
    if daño == 'roto': i = len(z[0]) // 2; z[0] = z[0][:i] + bytes(b ^ 0x5a for b in z[0][i:i + 40]) + z[0][i + 40:]
    o = {1: '<</Type/Catalog/Pages 2 0 R>>', 2: '<</Type/Pages/Kids[3 0 R]/Count 1>>', 4: '<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>', 5: '<</ca 0.5>>',
         3: '<</Type/Page/Parent 2 0 R/MediaBox[0 0 1000 1000]/Resources<</Font<</F 4 0 R>>/ExtGState<</G 5 0 R>>>>/Contents[' + ' '.join(f'{10 + i} 0 R' for i in range(len(z))) + ']>>'}
    o.update({10 + i: x for i, x in enumerate(z)}); return monta(o)


def dibuja(f, sal, **e):
    r = subprocess.run([BIN, f, '600', sal, '1'], capture_output=True, text=True, errors='replace', env={**os.environ, 'MOTOR_CRONICA': '1', **e})
    g = [x for x in os.listdir(os.path.dirname(sal)) if x.startswith(os.path.basename(sal))]; b = None
    for x in g: x = os.path.join(os.path.dirname(sal), x); b = hashlib.sha256(open(x, 'rb').read()).hexdigest(); os.remove(x)
    t = r.stderr + r.stdout; q = f'señal {-r.returncode}' if r.returncode < 0 else 'avisa' if 'Sanitizer' in t or 'runtime error' in t else ''
    return b, 'aguanta' if 'inflar y leer' in t else 'se retira', q, ' tajadas' in t


TODOS = [(k, pdf(v)) for k, v in CASOS.items()] + [(d, pdf(CASOS['cajas'], d)) for d in ('truncado', 'roto')]
if sys.argv[1:2] == ['--casos']:                       # solo escribirlos, para otras pruebas
    os.makedirs(sys.argv[2], exist_ok=True)
    for k, d in TODOS: open(f'{sys.argv[2]}/corrido-{k}.pdf', 'wb').write(d)
    sys.exit()
mal = 0
with tempfile.TemporaryDirectory() as t:
    for nombre, datos in TODOS:
        f = f'{t}/a.pdf'; open(f, 'wb').write(datos); v = dibuja(f, t + '/v', MOTOR_SIN='corrido', MOTOR_HILOS='1'); q = [v[2]] if v[2] else []; como = set()
        for h in (2, 3, 16):
            x = dibuja(f, t + '/x', MOTOR_CORRIDO='1', MOTOR_HILOS=str(h)); como.add(x[1])
            if nombre in TRAZOS and x[3] == (nombre in SIN): q.append(f'{h} hilos: ' + ('se parte y no debía' if x[3] else 'no se parte'))
            if x[2]: q.append(f'{h} hilos: {x[2]}')
            if x[0] != v[0]: q.append(f'{h} hilos: otro dibujo')
        mal += bool(q); print(f'{nombre:22s}{" y ".join(sorted(como)):12s}{len(datos) / 1e6:6.1f} MB  {"; ".join(q)}', flush=True)
print(f'{mal} mal'); sys.exit(mal > 0)
