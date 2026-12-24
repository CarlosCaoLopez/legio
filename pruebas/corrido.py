#!/usr/bin/env python3
"""Leer el contenido según se infla no puede cambiar el dibujo.

    python3 pruebas/corrido.py [BINARIO]        o        --casos CARPETA

Contenidos de varios MB que ponen en los cortes lo que un lector a medias confundiría. Cada uno se dibuja leyendo según se infla (MOTOR_CORRIDO=1) con
2, 3 y 16 hilos, y por el camino normal (MOTOR_SIN=corrido) con uno: tienen que salir los mismos bytes. Se dice además si la ruta aguanta o se retira.
"""
import concurrent.futures, os, random, subprocess, sys, tempfile, zlib
import numpy as np
SOLO = sys.argv[2:]                                       # detrás del binario, trozos de los nombres que se quieren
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
# ---- vuelo: lo diminuto pasa a dibujo mientras se lee. Aquí se compara además con MOTOR_SIN=vuelo: un nivel de diferencia como mucho.
def gema(x=None, y=None, t=1.2, fin='f'):                 # un rombo torcido de unas décimas de píxel, con una curva
    x = R.random() * 990 + 2 if x is None else x; y = R.random() * 990 + 2 if y is None else y; a = t * (.6 + R.random() * .4)
    return f'{x:.3f} {y - a:.3f} m {x + a:.3f} {y + .1:.3f} l {x + a:.3f} {y + a / 2:.3f} {x + a / 2:.3f} {y + a:.3f} {x + .05:.3f} {y + a:.3f} c {x - a:.3f} {y - .07:.3f} l h {fin}\n'
letra = lambda: f'BT /F .2 Tf {n()} {n()} Td (Ab{R.choice("ceilmv 3")}) Tj ET\n'
rgb = lambda: f'{n(1)} {n(1)} {n(1)} rg '
def gemas(k=110000, antes='', cada=0, que=None, uno=None): uno = uno or (lambda: rgb() + gema()); return [(antes + ' ' + ''.join((que(i) if cada and i % cada == cada - 1 else '') + uno() for i in range(k))).encode()]
def lazo(m=4):                                            # un subcamino cerrado
    x, y = R.random() * 1000, R.random() * 1000; return ' l '.join(f'{x + R.random() * 9:.3f} {y + R.random() * 9:.3f}' for _ in range(m)).replace(' l ', ' m ', 1) + ' l h\n'
def hebras(antes, *otros, fin='S', k=110000, cada=9001): return [(PRE + antes + ' ' + ''.join((R.choice(otros)() if otros and i % cada == cada - 1 else '') + lazo() for i in range(k)) + fin).encode()]
fino = '.004 w .1 .2 .7 RG '
VUELO = {                                                 # y si la ruta tiene que aguantar (1), repetirse la página (2), no emplearse (0) o da igual (None)
    'motas': (gemas(), 1), 'motas-de-un-color': (gemas(antes='.2 .4 .1 rg', uno=lambda: gema(t=1)), 1), 'motas-encimadas': (gemas(uno=lambda: rgb() + gema(R.random() * 40 + 9, R.random() * 40 + 9)), 1),
    'motas-en-espacio': (gemas(uno=lambda: f'/DeviceRGB cs {n(1)} {n(1)} {n(1)} sc ' + gema()), 1), 'motas-en-gris': (gemas(uno=lambda: f'/DeviceGray cs {n(1)} scn ' + gema(fin='f*')), 1),
    'motas-en-otro-espacio': (gemas(cada=500, que=lambda i: f'/DeviceCMYK cs {gema()} /DeviceRGB cs '), None),
    'motas-color-raro': (gemas(cada=500, que=lambda i: f'9 -3 2 rg {gema()} 1 0 rg {gema()}'), None),
    'motas-que-no-caben': (gemas(cada=7, que=lambda i: rgb() + gema(t=6)), 1), 'motas-en-el-borde': (gemas(uno=lambda: rgb() + gema(R.choice((0, .5, 999.5, 1000, -30)), R.random() * 1000)), None),
    'motas-de-mas-vueltas': (gemas(cada=5, que=lambda i: f'{n(1)} g 500 500 m 501 502 l 502 500 l 500 501.5 l 502 501.5 l h f\n'), 1),
    'motas-de-dos-caminos': (gemas(cada=5, que=lambda i: gema(fin='') + gema(fin='f*')), 1), 'motas-con-trazo': (gemas(cada=300, que=lambda i: gema(fin='B') + gema(fin='S')), 1),
    'motas-recortadas': (gemas(cada=2000, que=lambda i: f'q {n()} {n()} 300 300 re W n {rgb()}{gema()} Q '), None), 'motas-recorte-de-mota': (gemas(cada=4000, que=lambda i: 'q ' + gema(fin='W n') + '0 0 1000 1000 re f Q '), None),
    'motas-translucidas': (gemas(cada=2000, que=lambda i: f'q /G gs {rgb()}{gema()}{gema()} Q '), None), 'motas-todas-translucidas': (gemas(antes='/G gs'), 1),
    'motas-giradas': (gemas(antes='q .8 .6 -.6 .8 200 0 cm'), 1), 'motas-matriz-propia': (gemas(uno=lambda: f'q 1 0 0 1 {n(9)} 0 cm {rgb()}{gema()} Q '), 0),
    'motas-matriz-tardia': (gemas(60000) [0:1] + [b'.5 0 0 .5 100 100 cm ' + gemas(110000)[0]], 2), 'motas-Q-de-mas': (gemas(cada=30000, que=lambda i: 'Q '), None),
    'motas-pila-honda': (gemas(antes='q ' * 60, cada=70000, que=lambda i: 'q ' * 45 + '2 0 0 2 0 0 cm ' + gema() + 'Q ' * 45), None), 'motas-operandos-de-mas': (gemas(cada=400, que=lambda i: '1 2 3 ' + gema()), None),
    'motas-color-dentro': (gemas(cada=400, que=lambda i: gema(fin='') + '1 0 0 rg f '), None),
    'letras': (gemas(uno=lambda: rgb() + letra()), 1), 'letras-de-un-color': (gemas(antes='.3 g', uno=lambda: letra()), 1), 'letras-y-motas': (gemas(uno=lambda: (rgb() if R.random() < .5 else '') + (letra() if R.random() < .5 else gema())), 1),
    'letras-en-lista': (gemas(uno=lambda: f'BT /F .1 Tf {n()} {n()} Td [(Ab) -120 (c d) 50.5 (e)] TJ ET\n'), 1), 'letras-varias': (gemas(uno=lambda: f'BT /F .1 Tf {n()} {n()} Td (Ab) Tj 7 3 Td (cd) Tj .1 0 0 .1 {n()} {n()} Tm (ef) Tj ET\n'), 1),
    'letras-grandes': (gemas(k=60000, cada=50, que=lambda i: f'BT /F 9 Tf {n()} {n()} Td (Ab) Tj ET\n', uno=lambda: letra() + letra()), 1), 'letras-fuente-de-fuera': (gemas(cada=900, que=lambda i: f'/F .15 Tf ' if i % 1800 == 899 else '/F .2 Tf ', uno=lambda: f'BT {n()} {n()} Td (Ab) Tj ET\n'), None),
    'letras-escapes': (gemas(cada=3, que=lambda i: f'BT /F .1 Tf {n()} {n()} Td (A\\050b\\)) Tj <414243> Tj ET\n', uno=letra), 1), 'letras-en-el-borde': (gemas(uno=lambda: f'BT /F .3 Tf {R.choice((-.1, 0, 999.9, 1000, -50))} {n()} Td (Ab) Tj ET\n'), None),
    'letras-estado': (gemas(antes='.05 Tc 80 Tz .1 Ts .02 Tw', uno=letra), 1), 'letras-estado-tardio': ([b''.join(gemas(60000, uno=letra)) + b' 60 Tz .1 Tc ' + b''.join(gemas(110000, uno=letra))], 2),
    'letras-estado-a-ratos': (gemas(cada=500, que=lambda i: f'.05 Tc {letra()} 0 Tc BT .03 Tw /F .1 Tf 5 5 Td (a b) Tj 0 Tw ET ', uno=letra), None), 'letras-invisibles': (gemas(cada=500, que=lambda i: f'3 Tr {letra()} 0 Tr ', uno=letra), None),
    'letras-vacias': (gemas(cada=3, que=lambda i: '/DeviceRGB cs BT ET 1 0 0 rg BT () Tj ET ', uno=letra), 1), 'letras-translucidas': (gemas(antes='/G gs', uno=letra), 1), 'letras-color-dentro': (gemas(cada=4, que=lambda i: f'BT /F .1 Tf {rgb()} {n()} {n()} Td (a) Tj ET ', uno=letra), 1),
    'letras-comillas': (gemas(cada=900, que=lambda i: "BT /F .1 Tf 5 5 Td .5 .3 (ab c) \" (d) ' ET ", uno=letra), None), 'letras-otra-fuente': (gemas(cada=900, que=lambda i: f'BT /H .1 Tf {n()} {n()} Td (ab) Tj ET ', uno=letra), 1),
    'motas-y-puntos': (gemas(k=300, antes='4 w 1 J', uno=lambda: ''.join(rgb() + gema() for _ in range(40)) + ''.join(f'{(a := R.randrange(1000))} {(b := R.randrange(1000))} m {a} {b} l S\n' for _ in range(2000))), 1),   # el lector junta los puntos y quita sus órdenes
    'hebras': (hebras(fino), 1), 'hebras-re': (hebras(fino, k=1) [0:1] + [(' ' + fino + ''.join(re_() for _ in range(200000)) + 's').encode()], 1),
    'hebras-giradas': (hebras('.8 .6 -.6 .8 200 0 cm ' + fino), 2), 'hebras-y-otros': (hebras(fino, lambda: f'{n()} {n()} m {n()} {n()} l\n', lambda: f'{n()} {n()} m\n', lambda: f'{n()} {n()} m {n()} {n()} l {n()} {n()} {n()} {n()} {n()} {n()} c h\n'), 1),
    'hebras-sigue-tras-h': (hebras(fino, lambda: lazo() + f'{n()} {n()} l\n', lambda: re_() + f'{n()} {n()} l h\n'), 1), 'hebras-puntos': (hebras(fino, lambda: '5 5 m 5 5 l h 7 7 0 0 re\n'), 1),
    'hebras-rellenas': (hebras(fino, fin='B'), 2), 'hebras-solo-rellenas': (hebras(fino, fin='f'), 2), 'hebras-recorte': (hebras(fino, fin='W n 0 0 500 500 re f'), 2), 'hebras-recorte-y-trazo': (hebras(fino, fin='W S 0 0 500 500 re f'), 2),
    'hebras-nada': (hebras(fino, fin='n 0 0 500 500 re f'), None), 'hebras-gruesas-al-final': (hebras(fino + '1 1 m 9 9 l S 3 w', k=110000), 0), 'hebras-grosor-a-medias': (hebras(fino, lambda: '2 w '), None),
    'hebras-s-abierta': (hebras(fino, fin='3 3 m 900 800 l s'), None), 'hebras-discontinuas': (hebras('[9 4] 0 d ' + fino), 2), 'hebras-translucidas': (hebras('/G gs ' + fino), 1), 'hebras-lejos': (hebras(fino, lambda: '-100000000 5 m 100000000 7 l 100000000 900 l h 1' + '0' * 30 + ' 0 m 5 5 l h\n'), None),
}
CASOS.update({k: v[0] for k, v in VUELO.items()})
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
    o = {1: '<</Type/Catalog/Pages 2 0 R>>', 2: '<</Type/Pages/Kids[3 0 R]/Count 1>>', 4: '<</Type/Font/Subtype/Type1/BaseFont/Helvetica>>', 5: '<</ca 0.5>>', 6: '<</Type/Font/Subtype/Type1/BaseFont/Helvetica/Encoding/WinAnsiEncoding>>',
         3: '<</Type/Page/Parent 2 0 R/MediaBox[0 0 1000 1000]/Resources<</Font<</F 4 0 R/H 6 0 R>>/ExtGState<</G 5 0 R>>>>/Contents[' + ' '.join(f'{10 + i} 0 R' for i in range(len(z))) + ']>>'}
    o.update({10 + i: x for i, x in enumerate(z)}); return monta(o)


def dibuja(f, sal, **e):
    r = subprocess.run([BIN, f, '600', sal, '1'], capture_output=True, text=True, errors='replace', env={**os.environ, 'MOTOR_CRONICA': '1', **e})
    g = [x for x in os.listdir(os.path.dirname(sal)) if x.startswith(os.path.basename(sal) + '_p')]; b = None
    for x in g: x = os.path.join(os.path.dirname(sal), x); b = open(x, 'rb').read(); os.remove(x)
    t = r.stderr + r.stdout; q = f'señal {-r.returncode}' if r.returncode < 0 else 'avisa' if 'Sanitizer' in t or 'runtime error' in t else ''
    return b, 'aguanta' if 'inflar y leer' in t else 'se retira', q, ' tajadas' in t, 2 if 'sin la ruta vuelo' in t else int('vuelo: ' in t), 'a la reserva' in t


TODOS = [(k, pdf(v)) for k, v in CASOS.items()] + [(d, pdf(CASOS['cajas'], d)) for d in ('truncado', 'roto')]
if sys.argv[1:2] == ['--casos']:                       # solo escribirlos, para otras pruebas
    os.makedirs(sys.argv[2], exist_ok=True)
    for k, d in TODOS: open(f'{sys.argv[2]}/corrido-{k}.pdf', 'wb').write(d)
    sys.exit()
def comprueba(caso):
    nombre, datos = caso; aqui = f'{t}/{nombre}'; f = aqui + '.pdf'; open(f, 'wb').write(datos); v = dibuja(f, aqui + '-v', MOTOR_SIN='corrido', MOTOR_HILOS='1'); q = [v[2]] if v[2] else []; como = set()
    for h in (2, 3, 16):
        x = dibuja(f, aqui + '-x', MOTOR_CORRIDO='1', MOTOR_HILOS=str(h)); como.add(x[1])
        if nombre in VUELO and VUELO[nombre][1] not in (None, x[4]): q.append(f'{h} hilos: la ruta vuelo {("no se emplea", "aguanta", "repite la página")[x[4]]}')
        if nombre in TRAZOS and x[3] == (nombre in SIN): q.append(f'{h} hilos: ' + ('se parte y no debía' if x[3] else 'no se parte'))
        if x[2]: q.append(f'{h} hilos: {x[2]}')
        if x[0] != v[0]: q.append(f'{h} hilos: otro dibujo')
        if x[5] and not v[5]: q.append(f'{h} hilos: acaba en la reserva')
    if nombre in VUELO:
        a, b = (np.frombuffer(z[0] or b'', np.uint8).astype(int) for z in (v, dibuja(f, aqui + '-y', MOTOR_CORRIDO='1', MOTOR_SIN='vuelo', MOTOR_HILOS='3')))
        como.add(('sin vuelo', 'en vuelo', 'repite')[x[4]])
        if a.size != b.size or not a.size or abs(a - b).max() > 1: q.append(f'cambia sin la ruta: {abs(a - b).max() if a.size == b.size and a.size else "todo"}')
    os.remove(f); print(f'{nombre:22s}{" y ".join(sorted(como)):12s}{len(datos) / 1e6:6.1f} MB  {"; ".join(q)}', flush=True); return bool(q)


with tempfile.TemporaryDirectory() as t, concurrent.futures.ThreadPoolExecutor(int(os.environ.get('TRABAJOS', 4))) as ex:
    mal = sum(ex.map(comprueba, [c for c in TODOS if not SOLO or any(s in c[0] for s in SOLO)]))
print(f'{mal} mal'); sys.exit(mal > 0)
