#!/usr/bin/env python3
"""ISO 32000: un caso por cada cosa de la norma que cambia el dibujo.

    python3 pruebas/norma.py [./legio] [--solo TEXTO] [--guarda CARPETA]

Cada caso es el mismo dibujo escrito de dos formas: con lo que se prueba, y con rectángulos y colores lisos calculados según la norma. Los
dos tienen que salir iguales. Así no hace falta otro lector que diga cuál está bien.
"""
import argparse, concurrent.futures as cf, hashlib, io, math, os, struct, subprocess, sys, tempfile, zlib
import numpy as np
from PIL import Image, ImageCms
from letras import tabla

P = argparse.ArgumentParser(); P.add_argument('legio', nargs='?', default=os.path.join(os.path.dirname(os.path.abspath(__file__)), '../legio')); P.add_argument('--solo', default=''); P.add_argument('--guarda')
A = P.parse_args(); LADO, PX = 200, 400


def b(x): return x if isinstance(x, bytes) else x.encode('latin1')
def flujo(dic, datos): datos = b(datos); return b'<<%s/Length %d>>stream\n' % (b(dic), len(datos)) + datos + b'\nendstream'
def arma(o, trailer='', cab=b'%PDF-2.0\n'):
    s = bytearray(cab); pos = {}
    for n in sorted(o): pos[n] = len(s); s += b'%d 0 obj\n' % n + b(o[n]) + b'\nendobj\n'
    x = len(s); m = max(o) + 1; s += b'xref\n0 %d\n0000000000 65535 f \n' % m
    for n in range(1, m): s += b'%010d 00000 n \n' % pos[n] if n in pos else b'0000000000 00000 f \n'
    return bytes(s + b'trailer<</Size %d/Root 1 0 R%s>>\nstartxref\n%d\n%%%%EOF\n' % (m, b(trailer), x))
def objetos(c, res='', extra=None, pagina='', catalogo='', caja='0 0 200 200'):
    o = {1: f'<</Type/Catalog/Pages 2 0 R{catalogo}>>', 2: '<</Type/Pages/Kids[3 0 R]/Count 1>>', 3: f'<</Type/Page/Parent 2 0 R/MediaBox[{caja}]/Resources<<{res}>>/Contents 4 0 R{pagina}>>', 4: flujo('', c)}
    o.update(extra or {}); return o
def pdf(c, res='', extra=None, **k): return arma(objetos(c, res, extra, **k))
CASOS = []; TEMA = ['']
def tema(t): TEMA[0] = t
def caso(nombre, a, igual, res='', extra=None, tol=4, **k):
    """a: el contenido que se prueba (o un PDF entero); igual: el contenido llano. tol: lo que puede cambiar la media de un cuadro de 8x8, quitados los bordes corridos un píxel."""
    CASOS.append((TEMA[0], nombre, a if isinstance(a, bytes) else pdf(a, res, extra, **k), igual if isinstance(igual, bytes) else pdf(igual), tol))
def R(x, y, w, h, c='0 0 0'): return f'{c} rg {x} {y} {w} {h} re f '
def rgb(*c): return ' '.join(f'{v:.5f}' for v in c)
def disco(x, y, r, c='0 0 0'):
    k = .5522847498 * r; return f'{c} rg {x + r} {y} m {x + r} {y + k} {x + k} {y + r} {x} {y + r} c {x - k} {y + r} {x - r} {y + k} {x - r} {y} c {x - r} {y - k} {x - k} {y - r} {x} {y - r} c {x + k} {y - r} {x + r} {y - k} {x + r} {y} c f '
ROJO, VERDE, AZUL, GRIS = '1 0 0', '0 1 0', '0 0 1', '.5 .5 .5'

# ---------------------------------------------------------------------------------------------------------------------------- 8.4 y 8.5
tema('trazos'); H = '20 w 50 100 m 150 100 l S'; L = '20 w 50 50 m 150 50 l 150 150 l S'; LB = R(50, 40, 100, 20) + R(140, 50, 20, 100)
caso('remate a tope', '0 J ' + H, R(50, 90, 100, 20)); caso('remate cuadrado', '2 J ' + H, R(40, 90, 120, 20))
caso('remate redondo', '1 J ' + H, R(50, 90, 100, 20) + disco(50, 100, 10) + disco(150, 100, 10))
caso('unión en inglete', L, LB + R(150, 40, 10, 10)); caso('unión biselada', '2 j ' + L, LB + '150 40 m 160 50 l 150 50 l f'); caso('unión redonda', '1 j ' + L, LB + disco(150, 50, 10))
caso('límite de inglete que no llega', '1.4 M ' + L, LB + '150 40 m 160 50 l 150 50 l f'); caso('límite de inglete justo', '1.42 M ' + L, LB + R(150, 40, 10, 10))
caso('rectángulo trazado', '20 w 50 50 100 100 re S', '20 w 50 50 m 150 50 l 150 150 l 50 150 l h S'); caso('s cierra', '20 w 50 50 m 150 50 l 150 150 l 50 150 l s', R(40, 40, 120, 120) + R(60, 60, 80, 80, '1 1 1'))
caso('sin cerrar, la esquina queda abierta', '20 w 50 50 m 150 50 l 150 150 l 50 150 l 50 50 l S', R(40, 40, 120, 120) + R(60, 60, 80, 80, '1 1 1') + R(40, 40, 10, 10, '1 1 1'))
for n, d, xs in (('guiones', '[20 10] 0', ((20, 20), (50, 20), (80, 20), (110, 20), (140, 20), (170, 10))), ('fase', '[20 10] 5', ((20, 15), (45, 20), (75, 20), (105, 20), (135, 20), (165, 15))), ('un solo número', '[20] 0', ((20, 20), (60, 20), (100, 20), (140, 20))),
                 ('tres números', '[10 20 30] 0', ((20, 10), (50, 30), (90, 20), (140, 10), (170, 10))), ('fase mayor que el ciclo', '[20 10] 65', ((20, 15), (45, 20), (75, 20), (105, 20), (135, 20), (165, 15)))):
    caso(n, f'20 w {d} d 20 100 m 180 100 l S', ''.join(R(x, 90, w, 20) for x, w in xs))
caso('guiones con remate cuadrado', '10 w 2 J [20 30] 0 d 20 100 m 180 100 l S', ''.join(R(x - 5, 95, w + 10, 10) for x, w in ((20, 20), (70, 20), (120, 20), (170, 10))))
caso('los guiones doblan la esquina', '20 w [120 40] 0 d 50 50 m 150 50 l 150 150 l S', R(50, 40, 110, 20) + R(140, 50, 20, 20) + R(140, 110, 20, 40)); caso('los guiones empiezan en cada subtrazado', '20 w [30 20] 0 d 20 50 m 100 50 l 20 150 m 100 150 l S', ''.join(R(x, y, w, 20) for y in (40, 140) for x, w in ((20, 30), (70, 30))))
caso('guiones quitados', '20 w [5 5] 0 d [] 0 d 50 100 m 150 100 l S', R(50, 90, 100, 20)); caso('guiones en ExtGState', '/G gs 20 100 m 180 100 l S', ''.join(R(x, 90, w, 20) for x, w in ((20, 40), (80, 40), (140, 40))), '/ExtGState<</G<</LW 20/D[[40 20] 0]>>>>')
caso('remate y unión en ExtGState', '/G gs 50 50 m 150 50 l 150 150 l S', LB + disco(150, 50, 10) + R(40, 40, 10, 20) + R(140, 150, 20, 10), '/ExtGState<</G<</LW 20/LC 2/LJ 1>>>>'); caso('límite de inglete en ExtGState', '/G gs ' + L, LB + '150 40 m 160 50 l 150 50 l f', '/ExtGState<</G<</ML 1>>>>')
caso('grosor con la matriz desigual', '2 0 0 1 0 0 cm 20 w 50 0 m 50 200 l S', R(80, 0, 40, 200)); caso('la matriz cambia entre el trazado y el trazo', '50 100 m 150 100 l 1 0 0 2 0 0 cm 10 w S', R(50, 90, 100, 20))
caso('grosor cero: la línea más fina', '0 w 50 100.25 m 150 100.25 l S', R(50, 100, 100, .5)); caso('punto con remate redondo', '40 w 1 J 100 100 m 100 100 l S', disco(100, 100, 20)); caso('punto cerrado con remate redondo', '40 w 1 J 100 100 m h S', disco(100, 100, 20))
caso('punto con remate cuadrado: nada', '40 w 2 J 100 100 m 100 100 l S', ''); caso('punto con remate a tope: nada', '40 w 100 100 m 100 100 l S', ''); caso('un m suelto no pinta', '40 w 1 J 100 100 m S 20 20 m 60 60 m 20 w 0 J 60 100 m 100 100 l S', R(60, 90, 40, 20))
caso('tras h se sigue desde el principio', '20 w 50 50 m 150 50 l 150 150 l h 50 150 l S', '20 w 50 50 m 150 50 l 150 150 l h S 50 50 m 50 150 l S')

tema('rellenos y recortes'); D = '40 40 120 120 re 70 70 60 60 re '; HU = R(40, 40, 120, 120) + R(70, 70, 60, 60, '1 1 1')
caso('regla de no cero', D + 'f', R(40, 40, 120, 120)); caso('regla de par e impar', D + 'f*', HU); caso('no cero con el de dentro al revés', '40 40 120 120 re 70 70 m 70 130 l 130 130 l 130 70 l h f', HU); caso('F es f', D + 'F', R(40, 40, 120, 120))
caso('rectángulo con ancho negativo', '160 40 -120 120 re f', R(40, 40, 120, 120)); caso('f cierra lo abierto', '40 40 m 160 40 l 160 160 l 40 160 l f', R(40, 40, 120, 120)); caso('n no pinta', '40 40 120 120 re n', '')
for op, c, par in (('B', 1, 0), ('B*', 1, 1), ('b', 1, 0), ('b*', 1, 1)):
    caso(op, f'1 0 0 rg 0 0 1 RG 10 w {D} {op}', f'1 0 0 rg {D} f{"*" if par else ""} 0 0 1 RG 10 w {D} S')
caso('b cierra el trazo', '1 0 0 rg 10 w 40 40 m 160 40 l 160 160 l b', '1 0 0 rg 40 40 m 160 40 l 160 160 l h f 10 w 40 40 m 160 40 l 160 160 l h S')
caso('v', '40 40 m 40 160 160 100 v f', '40 40 m 40 40 40 160 160 100 c f'); caso('y', '40 40 m 40 160 160 100 y f', '40 40 m 40 160 160 100 160 100 c f'); caso('no cero con dos cruzados', '40 40 80 80 re 80 80 80 80 re f', R(40, 40, 80, 80) + R(80, 80, 80, 80)); caso('par e impar con dos cruzados', '40 40 80 80 re 80 80 80 80 re f*', R(40, 40, 80, 80) + R(80, 80, 80, 80) + R(80, 80, 40, 40, '1 1 1'))
caso('W', '60 60 80 80 re W n ' + R(0, 0, 200, 200, ROJO), R(60, 60, 80, 80, ROJO)); caso('W*', D + 'W* n ' + R(0, 0, 200, 200), HU); caso('recortes que se cruzan', '20 20 100 100 re W n 80 80 100 100 re W n ' + R(0, 0, 200, 200), R(80, 80, 40, 40))
caso('W con f: pinta y luego recorta', '1 0 0 rg 60 60 80 80 re W f ' + R(0, 0, 100, 200, AZUL), R(60, 60, 80, 80, ROJO) + R(60, 60, 40, 80, AZUL)); caso('recorte vacío: nada', '50 50 0 0 re W n ' + R(0, 0, 200, 200), ''); caso('recortes sin nada en común', '0 0 50 50 re W n 100 100 50 50 re W n ' + R(0, 0, 200, 200), '')
caso('Q quita el recorte', 'q 0 0 50 50 re W n Q ' + R(50, 50, 100, 100), R(50, 50, 100, 100)); caso('el recorte no lo mueve un cm posterior', '50 50 50 50 re W n 1 0 0 1 100 100 cm ' + R(-100, -100, 200, 200), R(50, 50, 50, 50)); caso('trazo recortado', '50 50 100 50 re W n 40 w 0 100 m 200 100 l S', R(50, 80, 100, 20))

tema('estado gráfico')
caso('orden de los cm', '1 0 0 1 100 50 cm 2 0 0 2 0 0 cm ' + R(0, 0, 30, 30), R(100, 50, 60, 60)); caso('giro', '0 1 -1 0 150 50 cm ' + R(0, 0, 80, 40), R(110, 50, 40, 80)); caso('q y Q guardan color, grosor y matriz', '1 0 0 rg 20 w q 0 0 1 rg 1 w 1 0 0 1 50 50 cm Q 50 50 50 50 re f 100 150 m 180 150 l S', R(50, 50, 50, 50, ROJO) + R(100, 140, 80, 20))
caso('cien q anidados', 'q ' * 100 + '1 0 0 rg ' + 'Q ' * 100 + '50 50 100 100 re f', R(50, 50, 100, 100)); caso('Q de más', 'Q Q ' + R(50, 50, 100, 100), R(50, 50, 100, 100)); caso('el color por omisión es negro', '50 50 100 100 re f', R(50, 50, 100, 100)); caso('matriz singular: no pinta', 'q 0 0 0 0 0 0 cm 0 0 100 100 re f Q ' + R(50, 50, 50, 50), R(50, 50, 50, 50))
caso('operador desconocido entre BX y EX', 'BX 1 2 (a) zzz EX ' + R(50, 50, 100, 100), R(50, 50, 100, 100)); caso('operador desconocido suelto', '3 zzz ' + R(50, 50, 100, 100), R(50, 50, 100, 100)); caso('comentarios y espacios raros', '1 0 0 rg%hola re f\r50\t50\0 100\f100%x\nre\nf', R(50, 50, 100, 100, ROJO))
caso('números escritos de varias formas', '+1 -.0 0. rg +50 50. 1e2 100 re n 50.000 +050 100.0 0100 re f', R(50, 50, 100, 100, ROJO)); caso('contenido marcado', '/P <</MCID 0>> BDC /A BMC /X MP /Y <</Z 1>> DP ' + R(50, 50, 100, 100) + 'EMC EMC', R(50, 50, 100, 100))

# --------------------------------------------------------------------------------------------------------------------------- 8.6 colores
tema('color'); C = '50 50 100 100 re f'; Q = lambda c: R(50, 50, 100, 100, c); TINTE = '<</FunctionType 2/Domain[0 1]/N 1/C0[1 1 1]/C1[1 0 0]>>'
caso('g', '.5 g ' + C, Q(GRIS)); caso('G', '.5 G 100 w 50 100 m 150 100 l S', Q(GRIS)); caso('RG', '1 0 0 RG 100 w 50 100 m 150 100 l S', Q(ROJO)); caso('k negro y blanco', '0 0 0 0 k ' + C + ' 0 0 0 1 k 50 50 50 50 re f', '0 0 0 1 k 50 50 50 50 re f'); caso('K es k', '0 1 0 0 K 100 w 50 100 m 150 100 l S', '0 1 0 0 k ' + C)
caso('cs DeviceRGB y sc', '/DeviceRGB cs 1 0 0 sc ' + C, Q(ROJO)); caso('CS DeviceGray y SC', '/DeviceGray CS .5 SC 100 w 50 100 m 150 100 l S', Q(GRIS)); caso('cs DeviceCMYK y scn', '/DeviceCMYK cs 0 1 0 0 scn ' + C, '0 1 0 0 k ' + C); caso('cs pone el color inicial', '1 0 0 rg /DeviceRGB cs ' + C, Q('0 0 0')); caso('cs DeviceCMYK empieza en negro', '1 0 0 rg /DeviceCMYK cs ' + C, '0 0 0 1 k ' + C)
caso('valores fuera de 0..1', '2 -1 0 rg ' + C, Q(ROJO)); caso('espacio con nombre en recursos', '/E cs 1 0 0 sc ' + C, Q(ROJO), '/ColorSpace<</E/DeviceRGB>>')
caso('CalGray: blanco y negro', '/E cs 1 sc ' + C + ' 0 sc 50 50 50 50 re f', R(50, 50, 50, 50), '/ColorSpace<</E[/CalGray<</WhitePoint[.9505 1 1.089]/Gamma 2.2>>]>>'); caso('CalRGB: blanco y negro', '/E cs 1 1 1 sc ' + C + ' 0 0 0 sc 50 50 50 50 re f', R(50, 50, 50, 50), '/ColorSpace<</E[/CalRGB<</WhitePoint[.9505 1 1.089]/Gamma[2.2 2.2 2.2]/Matrix[.4124 .2126 .0193 .3576 .7152 .1192 .1805 .0722 .9505]>>]>>')
caso('Lab: gris medio', '/E cs 53.585 0 0 sc ' + C, Q(GRIS), '/ColorSpace<</E[/Lab<</WhitePoint[.9642 1 .8249]/Range[-100 100 -100 100]>>]>>')
icc = zlib.compress(ImageCms.ImageCmsProfile(ImageCms.createProfile('sRGB')).tobytes())
caso('ICCBased sRGB', '/E cs 1 0 0 sc ' + C, Q(ROJO), '/ColorSpace<</E[/ICCBased 10 0 R]>>', {10: flujo('/N 3/Filter/FlateDecode', icc)}); caso('ICCBased roto: por el número de componentes', '/E cs 1 0 0 sc ' + C, Q(ROJO), '/ColorSpace<</E[/ICCBased 10 0 R]>>', {10: flujo('/N 3', 'nada')}); caso('ICCBased roto, con Alternate', '/E cs .5 sc ' + C, Q(GRIS), '/ColorSpace<</E[/ICCBased 10 0 R]>>', {10: flujo('/N 1/Alternate/DeviceGray', 'nada')})
caso('Indexed con cadena', '/E cs 1 sc ' + C, Q(ROJO), '/ColorSpace<</E[/Indexed/DeviceRGB 2<0000FF FF0000 00FF00>]>>'); caso('Indexed con flujo', '/E cs 1 sc ' + C, Q(ROJO), '/ColorSpace<</E[/Indexed/DeviceRGB 2 10 0 R]>>', {10: flujo('', b'\0\0\xff\xff\0\0\0\xff\0')}); caso('Indexed pasado de hival', '/E cs 9 sc ' + C, Q(VERDE), '/ColorSpace<</E[/Indexed/DeviceRGB 2<0000FF FF0000 00FF00>]>>')
caso('Indexed sobre Separation', '/E cs 1 sc ' + C, Q(ROJO), f'/ColorSpace<</E[/Indexed[/Separation/T/DeviceRGB{TINTE}]1<00FF>]>>'); caso('Separation', '/E cs .5 scn ' + C, Q('1 .5 .5'), f'/ColorSpace<</E[/Separation/T/DeviceRGB{TINTE}]>>'); caso('Separation empieza en 1', '/E cs ' + C, Q(ROJO), f'/ColorSpace<</E[/Separation/T/DeviceRGB{TINTE}]>>')
caso('Separation None: no pinta', Q(AZUL) + '/E cs 1 scn 0 0 100 100 re f', Q(AZUL), f'/ColorSpace<</E[/Separation/None/DeviceRGB{TINTE}]>>'); caso('DeviceN', '/E cs 1 0 scn ' + C, Q(ROJO), '/ColorSpace<</E[/DeviceN[/A/B]/DeviceRGB 10 0 R]>>', {10: flujo('/FunctionType 4/Domain[0 1 0 1]/Range[0 1 0 1 0 1]', '{ 0 }')}); caso('DeviceN todo None: no pinta', Q(AZUL) + '/E cs 1 1 scn 0 0 100 100 re f', Q(AZUL), '/ColorSpace<</E[/DeviceN[/None/None]/DeviceRGB 10 0 R]>>', {10: flujo('/FunctionType 4/Domain[0 1 0 1]/Range[0 1 0 1 0 1]', '{ 0 }')})
caso('DefaultRGB', '1 0 0 rg ' + C, Q(ROJO), '/ColorSpace<</DefaultRGB[/ICCBased 10 0 R]>>', {10: flujo('/N 3/Filter/FlateDecode', icc)}); caso('DefaultGray', '1 g ' + C + ' 0 g 50 50 50 50 re f', R(50, 50, 50, 50), '/ColorSpace<</DefaultGray[/CalGray<</WhitePoint[.9505 1 1.089]>>]>>')

# --------------------------------------------------------------------------------------------------------------------------- 7.10 funciones
tema('funciones')
def tinte(nombre, f, x, sale, n=1, extra=None, tol=6):
    dom = ' '.join(f'/T{i}' for i in range(n)); caso(nombre, f'/E cs {x} scn ' + C, Q(rgb(*sale)), f'/ColorSpace<</E[/DeviceN[{dom}]/DeviceRGB 10 0 R]>>', {10: f, **(extra or {})}, tol)
def f0(d, bits, datos, n=1): return flujo(f'/FunctionType 0/Domain[{"0 1 " * n}]/Range[0 1 0 1 0 1]/BitsPerSample {bits}{d}', datos)
tinte('tipo 0, 8 bits', f0('/Size[2]', 8, b'\0\0\0\xff\0\x80'), .5, (.5, 0, .25)); tinte('tipo 0, 1 bit', f0('/Size[2]', 1, b'\x14'), 1, (1, 0, 1)); tinte('tipo 0, 4 bits', f0('/Size[2]', 4, b'\0\x0f\x08'), 1, (1, 0, .533)); tinte('tipo 0, 12 bits', f0('/Size[2]', 12, bytes.fromhex('000000000fff000800')), 1, (1, 0, .5))
tinte('tipo 0, 16 bits', f0('/Size[2]', 16, bytes(6) + b'\xff\xff\0\0\x80\0'), 1, (1, 0, .5)); tinte('tipo 0, 32 bits', f0('/Size[2]', 32, bytes(12) + b'\xff' * 4 + bytes(4) + b'\x80\0\0\0'), 1, (1, 0, .5)); tinte('tipo 0, Decode', f0('/Size[2]/Decode[1 0 0 1 0 .5]', 8, bytes(3) + b'\xff\0\xff'), 1, (0, 0, .5)); tinte('tipo 0, Encode al revés', f0('/Size[2]/Encode[1 0]', 8, b'\xff\0\0\0\0\xff'), 0, (0, 0, 1))
tinte('tipo 0, dos entradas', f0('/Size[2 2]', 8, bytes(3) + b'\xff\0\0' + b'\0\xff\0' + b'\0\0\xff', 2), '1 0', (1, 0, 0), 2); tinte('tipo 0, dos entradas, la segunda', f0('/Size[2 2]', 8, bytes(3) + b'\xff\0\0' + b'\0\xff\0' + b'\0\0\xff', 2), '0 1', (0, 1, 0), 2)
tinte('tipo 2 con N 2', '<</FunctionType 2/Domain[0 1]/N 2/C0[0 0 0]/C1[1 .5 0]>>', .5, (.25, .125, 0)); tinte('tipo 2 con Range', '<</FunctionType 2/Domain[0 1]/Range[.5 1 0 .5 0 1]/N 1/C0[0 1 0]/C1[0 1 0]>>', .5, (.5, .5, 0)); tinte('Domain recorta', '<</FunctionType 2/Domain[0 .5]/N 1/C0[0 0 0]/C1[1 0 0]>>', 1, (.5, 0, 0))
t2 = lambda c0, c1: f'<</FunctionType 2/Domain[0 1]/N 1/C0[{c0}]/C1[{c1}]>>'
f3 = lambda cod, bo='.5': f'<</FunctionType 3/Domain[0 1]/Functions[{t2("0 0 0", ROJO)}{t2(VERDE, AZUL)}]/Bounds[{bo}]/Encode[{cod}]>>'
tinte('tipo 3', f3('0 1 0 1'), .25, (.5, 0, 0)); tinte('tipo 3 en el borde: la de la derecha', f3('0 1 0 1'), .5, (0, 1, 0)); tinte('tipo 3 con Encode al revés', f3('0 1 1 0'), 1, (0, 1, 0)); tinte('tipo 3 al final', f3('0 1 0 1'), 1, (0, 0, 1)); tinte('tipo 3 con el primer tramo vacío', f3('0 1 0 1', '0'), 0, (0, 1, 0))
for op, prog, sale in (('add sub mul div', '.25 add 2 mul .5 sub 2 div', .5), ('idiv', 'pop 7 2 idiv 6 div', .5), ('mod', 'pop -7 4 mod neg 6 div', .5), ('neg abs', 'neg abs', .5), ('ceiling floor', 'pop 1.2 ceiling 1.7 floor sub 2 div', .5), ('round', 'pop -1.5 round neg 2 div', .5), ('truncate', 'pop -1.7 truncate neg 2 div', .5), ('sqrt', 'pop .25 sqrt', .5), ('sin en grados', 'pop 30 sin', .5), ('cos en grados', 'pop 60 cos', .5), ('atan', 'pop 1 1 atan 90 div', .5),
                       ('atan de 0 a 360', 'pop -1 0 atan 540 div', .5), ('exp', 'pop 2 -1 exp', .5), ('ln', 'pop 1.64872 ln', .5), ('log', 'pop 3.16228 log', .5), ('cvi cvr', 'pop 1.9 cvi 2 div cvr', .5), ('eq ne', 'pop 1 1 eq 1 2 ne and {.5}{0} ifelse', .5), ('gt ge', 'pop 2 1 gt 1 1 ge and {.5}{0} ifelse', .5), ('lt le', 'pop 1 2 lt 1 1 le and {.5}{0} ifelse', .5), ('and or xor de enteros', 'pop 12 10 and 1 or 13 xor 8 div', .5),
                       ('not', 'pop false not {.5}{0} ifelse', .5), ('not de enteros', 'pop 5 not neg 12 div', .5), ('bitshift', 'pop 1 3 bitshift -1 bitshift 8 div', .5), ('true y false', 'pop true false or {.5}{0} ifelse', .5), ('if', 'pop 0 true {.5 add} if', .5), ('ifelse anidado', 'pop true {false {0}{.5} ifelse}{1} ifelse', .5), ('dup exch pop', 'dup 1 exch pop pop', .5), ('copy', 'pop .25 .5 2 copy pop pop exch pop', .5), ('index', 'pop .5 .1 .2 2 index 4 1 roll pop pop pop', .5), ('roll', 'pop .1 .5 .2 3 -1 roll pop pop', .5)):
    tinte('tipo 4: ' + op, flujo('/FunctionType 4/Domain[0 1]/Range[0 1 0 1 0 1]', '{ %s 0 0 }' % prog), .5, (sale, 0, 0))

# --------------------------------------------------------------------------------------------------------------------------- 8.9 imágenes
tema('imágenes'); PON = 'q 160 0 0 160 20 20 cm /I Do Q '; XI = '/XObject<</I 10 0 R>>'
def img(w, h, dic, datos): return flujo(f'/Type/XObject/Subtype/Image/Width {w}/Height {h}{dic}', datos)
def cuadros(filas, x=20, y=20, lado=160): n, m = len(filas), len(filas[0]); return ''.join(R(x + j * lado / m, y + lado - (i + 1) * lado / n, lado / m, lado / n, c) for i, f in enumerate(filas) for j, c in enumerate(f) if c)
RG_BN = [[ROJO, VERDE], [AZUL, '0 0 0']]; DRGB = bytes([255, 0, 0, 0, 255, 0, 0, 0, 255, 0, 0, 0]); g = lambda v: rgb(v, v, v)
def im(nombre, obj, filas, tol=6, extra=None, res=XI, **k): caso(nombre, PON, cuadros(filas), res, {10: obj, **(extra or {})}, tol, **k)
im('RGB de 8 bits', img(2, 2, '/ColorSpace/DeviceRGB/BitsPerComponent 8', DRGB), RG_BN); im('gris de 1 bit, filas a byte', img(2, 2, '/ColorSpace/DeviceGray/BitsPerComponent 1', b'\x40\x80'), [['0 0 0', None], [None, '0 0 0']]); im('gris de 2 bits', img(4, 1, '/ColorSpace/DeviceGray/BitsPerComponent 2', b'\x1b'), [[g(0), g(1 / 3), g(2 / 3), None]] * 4)
im('gris de 4 bits', img(2, 2, '/ColorSpace/DeviceGray/BitsPerComponent 4', b'\x08\xf4'), [[g(0), g(8 / 15)], [None, g(4 / 15)]]); im('gris de 16 bits', img(2, 1, '/ColorSpace/DeviceGray/BitsPerComponent 16', b'\0\0\x80\0'), [[g(0), g(.5)]] * 2); im('RGB de 4 bits', img(2, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 4', b'\xf0\x00\xf0'), [[ROJO, VERDE]] * 2); im('RGB de 16 bits', img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 16', b'\xff\xff\x80\0\0\0'), [['1 .5 0']])
caso('CMYK de 8 bits', PON, '0 1 0 0 k 20 20 80 160 re f 0 0 0 1 k 100 20 80 160 re f', XI, {10: img(2, 1, '/ColorSpace/DeviceCMYK/BitsPerComponent 8', b'\0\xff\0\0\0\0\0\xff')}, 6)
for bits, d in ((1, b'\x40'), (2, b'\x10'), (4, b'\x01'), (8, b'\0\1')): im(f'Indexed de {bits} bits', img(2, 1, f'/ColorSpace[/Indexed/DeviceRGB 1<FF00000000FF>]/BitsPerComponent {bits}', d), [[ROJO, AZUL]] * 2)
im('Indexed con Decode al revés', img(2, 1, '/ColorSpace[/Indexed/DeviceRGB 1<FF00000000FF>]/BitsPerComponent 1/Decode[1 0]', b'\x40'), [[AZUL, ROJO]] * 2); im('Decode al revés', img(2, 1, '/ColorSpace/DeviceGray/BitsPerComponent 8/Decode[1 0]', b'\0\xff'), [[None, g(0)]] * 2); im('Decode a medias', img(2, 1, '/ColorSpace/DeviceGray/BitsPerComponent 8/Decode[.5 1]', b'\0\xff'), [[g(.5), None]] * 2)
im('ICCBased', img(2, 2, '/ColorSpace[/ICCBased 11 0 R]/BitsPerComponent 8', DRGB), RG_BN, extra={11: flujo('/N 3/Filter/FlateDecode', icc)}); im('Separation', img(2, 1, f'/ColorSpace[/Separation/T/DeviceRGB{TINTE}]/BitsPerComponent 8', b'\0\xff'), [[None, ROJO]] * 2); im('Lab: negro y blanco', img(2, 1, '/ColorSpace[/Lab<</WhitePoint[.9642 1 .8249]/Range[-100 100 -100 100]>>]/BitsPerComponent 8/Decode[0 100 -100 100 -100 100]', b'\0\x80\x80\xff\x80\x80'), [[g(0), None]] * 2)
caso('plantilla (ImageMask)', '1 0 0 rg ' + PON, cuadros([[ROJO, None], [None, ROJO]]), XI, {10: img(2, 2, '/ImageMask true', b'\x40\x80')}); caso('plantilla con Decode', '1 0 0 rg ' + PON, cuadros([[None, ROJO], [ROJO, None]]), XI, {10: img(2, 2, '/ImageMask true/Decode[1 0]/BitsPerComponent 1', b'\x40\x80')})
FONDO = R(0, 0, 200, 200, '1 1 0')
def imf(nombre, obj, filas, tol=6, extra=None): caso(nombre, FONDO + PON, FONDO + cuadros(filas), XI, {10: obj, **(extra or {})}, tol)
imf('Mask por colores', img(2, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/Mask[250 255 0 5 0 5]', DRGB[:6]), [[None, VERDE]] * 2); imf('Mask con otra imagen', img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/Mask 11 0 R', b'\xff\0\0'), [[ROJO, None], [None, ROJO]], extra={11: img(2, 2, '/ImageMask true/BitsPerComponent 1', b'\x40\x80')})
imf('SMask', img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/SMask 11 0 R', b'\0\0\xff'), [[AZUL, '.5 .5 .5']] * 2, extra={11: img(2, 1, '/ColorSpace/DeviceGray/BitsPerComponent 8', b'\xff\x80')}); imf('SMask con Decode', img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/SMask 11 0 R', b'\0\0\xff'), [[None, AZUL]] * 2, extra={11: img(2, 1, '/ColorSpace/DeviceGray/BitsPerComponent 8/Decode[1 0]', b'\xff\0')})
imf('SMask con Matte', img(2, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/SMask 11 0 R', b'\0\0\x80\0\0\xff'), [['.5 .5 .5', AZUL]] * 2, extra={11: img(2, 1, '/ColorSpace/DeviceGray/BitsPerComponent 8/Matte[0 0 0]', b'\x80\xff')}); imf('SMask gana a Mask', img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/Mask[0 255 0 255 0 255]/SMask 11 0 R', b'\0\0\xff'), [[AZUL]], extra={11: img(1, 1, '/ColorSpace/DeviceGray/BitsPerComponent 8', b'\xff')})
def cod(modo, f, **k): s = io.BytesIO(); im_ = Image.new(modo, (32, 32), k.pop('c')); im_.save(s, f, **k); return s.getvalue()
im('JPEG gris', img(32, 32, '/ColorSpace/DeviceGray/BitsPerComponent 8/Filter/DCTDecode', cod('L', 'JPEG', c=128)), [[g(.5)]]); im('JPEG RGB', img(32, 32, '/ColorSpace/DeviceRGB/BitsPerComponent 8/Filter/DCTDecode', cod('RGB', 'JPEG', c=(255, 0, 0), quality=100)), [[ROJO]]); im('JPEG con Decode', img(32, 32, '/ColorSpace/DeviceGray/BitsPerComponent 8/Decode[1 0]/Filter/DCTDecode', cod('L', 'JPEG', c=0)), [[None]])
im('JPEG 2000 gris', img(32, 32, '/Filter/JPXDecode', cod('L', 'JPEG2000', c=128)), [[g(.5)]]); im('JPEG 2000 RGB', img(32, 32, '/Filter/JPXDecode', cod('RGB', 'JPEG2000', c=(255, 0, 0))), [[ROJO]]); im('JPEG 2000 con ColorSpace', img(32, 32, '/ColorSpace/DeviceRGB/Filter/JPXDecode', cod('RGB', 'JPEG2000', c=(0, 0, 255))), [[AZUL]]); imf('JPEG 2000 con SMaskInData', img(32, 32, '/SMaskInData 1/Filter/JPXDecode', cod('RGBA', 'JPEG2000', c=(0, 0, 255, 128))), [[GRIS]], 8)
caso('imagen girada', 'q 0 160 -160 0 180 20 cm /I Do Q', cuadros([[VERDE, '0 0 0'], [ROJO, AZUL]]), XI, {10: img(2, 2, '/ColorSpace/DeviceRGB/BitsPerComponent 8', DRGB)}); caso('imagen en espejo', 'q -160 0 0 160 180 20 cm /I Do Q', cuadros([[VERDE, ROJO], ['0 0 0', AZUL]]), XI, {10: img(2, 2, '/ColorSpace/DeviceRGB/BitsPerComponent 8', DRGB)}); im('Interpolate no cambia lo liso', img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/Interpolate true', b'\xff\0\0'), [[ROJO]])
ILI = lambda d, x: f'q 160 0 0 160 20 20 cm BI {d} ID {x} EI Q'
caso('imagen en línea', ILI('/W 2/H 2/CS/RGB/BPC 8', DRGB.decode('latin1')), cuadros(RG_BN)); caso('imagen en línea con filtro abreviado', ILI('/W 2/H 2/CS/RGB/BPC 8/F/AHx', DRGB.hex() + '>'), cuadros(RG_BN)); caso('imagen en línea con nombres largos', ILI('/Width 2/Height 2/ColorSpace/DeviceRGB/BitsPerComponent 8/Filter/ASCIIHexDecode', DRGB.hex() + '>'), cuadros(RG_BN)); caso('imagen en línea, Indexed', ILI('/W 2/H 1/CS[/I/RGB 1<FF00000000FF>]/BPC 8/F/AHx', '0001>'), cuadros([[ROJO, AZUL]] * 2)); caso('imagen en línea, plantilla', '1 0 0 rg ' + ILI('/W 2/H 2/IM true/D[1 0]/F/AHx', '4080>'), cuadros([[None, ROJO], [ROJO, None]])); caso('imagen en línea con EI dentro', ILI('/W 4/H 1/CS/G/BPC 8', 'EI!!'), cuadros([[g(69 / 255), g(73 / 255), g(33 / 255), g(33 / 255)]] * 4)); caso('imagen en línea, espacio en recursos', ILI('/W 1/H 1/CS/E/BPC 8/F/AHx', 'FF>'), cuadros([[ROJO]]), f'/ColorSpace<</E[/Separation/T/DeviceRGB{TINTE}]>>')

# --------------------------------------------------------------------------------------------------------------------------- 7.4 filtros
tema('filtros'); AJE = [[(ROJO, VERDE, AZUL, '1 1 0')[(i * 3 + j * j) % 4] for j in range(8)] for i in range(8)]; CRU = bytes(int(float(v) * 255) for f in AJE for c in f for v in c.split())
def fil(nombre, f, datos, parms='', filas=AJE, dic='/ColorSpace/DeviceRGB/BitsPerComponent 8', w=8): im(nombre, img(w, len(filas), f'{dic}/Filter{f}{parms}', datos), filas)
def a85(d):
    s = ''
    for i in range(0, len(d), 4):
        t = d[i:i + 4]; n = len(t); v = int.from_bytes(t + bytes(4 - n), 'big'); q = ''.join(chr(33 + v // 85 ** (4 - k) % 85) for k in range(5)); s += 'z' if n == 4 and v == 0 else q[:n + 1]
    return s + '~>'
def lzw(d, pronto=1):
    t = {bytes([i]): i for i in range(256)}; sig, n, bits, w = 258, 9, [format(256, '09b')], b''
    for c in d:
        x = w + bytes([c])
        if x in t: w = x; continue
        bits.append(format(t[w], f'0{n}b')); t[x] = sig; sig += 1; w = bytes([c])
        if sig + pronto > 1 << n: n += 1
        if sig >= 4094: bits.append(format(256, f'0{n}b')); t = {bytes([i]): i for i in range(256)}; sig, n = 258, 9
    bits.append(format(t[w], f'0{n}b')); sig += 1; n += sig + pronto > 1 << n; bits.append(format(257, f'0{n}b')); s = ''.join(bits); s += '0' * (-len(s) % 8); return int(s, 2).to_bytes(len(s) // 8, 'big')
fil('ASCIIHex', '/ASCIIHexDecode', CRU.hex(' ') + '>'); fil('ASCIIHex con cifras impares', '/ASCIIHexDecode', 'FF 0\n0 0>', filas=[[ROJO]], w=1); fil('ASCII85', '/ASCII85Decode', a85(CRU)); fil('RunLength', '/RunLengthDecode', b''.join(bytes([len(CRU[i:i + 100]) - 1]) + CRU[i:i + 100] for i in range(0, len(CRU), 100)) + b'\x80'); fil('RunLength con repetidos', '/RunLengthDecode', bytes([257 - 64, 0, 128]), filas=[[g(0)] * 8] * 8, dic='/ColorSpace/DeviceGray/BitsPerComponent 8')
LARGO = [[(ROJO, VERDE, AZUL, '1 1 0', '0 0 0')[(i * i * 7 + j * j * 3 + i * j) % 5] for j in range(40)] for i in range(40)]; CL = bytes(int(float(v) * 255) for f in LARGO for c in f for v in c.split())
fil('LZW', '/LZWDecode', lzw(CL), filas=LARGO, w=40); fil('LZW con EarlyChange 0', '/LZWDecode', lzw(CL, 0), '/DecodeParms<</EarlyChange 0>>', LARGO, w=40); fil('Flate', '/FlateDecode', zlib.compress(CRU)); fil('cadena de filtros', '[/ASCII85Decode/FlateDecode]', a85(zlib.compress(CRU))); fil('cadena con DecodeParms nulo', '[/ASCIIHexDecode/FlateDecode]', zlib.compress(b''.join(b'\0' + CRU[i:i + 24] for i in range(0, 192, 24))).hex() + '>', '/DecodeParms[null<</Predictor 15/Colors 3/Columns 8>>]')
def png(t, d=CRU, w=24, bpp=3):
    s, ant = b'', bytes(w)
    for i in range(0, len(d), w):
        f = d[i:i + w]; a = lambda k: f[k - bpp] if k >= bpp else 0; e = lambda k: ant[k - bpp] if k >= bpp else 0
        def pae(k): p = a(k) + ant[k] - e(k); return min((abs(p - v), n, v) for n, v in enumerate((a(k), ant[k], e(k))))[2]
        s += bytes([t]) + bytes((f[k] - (0, a(k), ant[k], (a(k) + ant[k]) // 2, pae(k))[t]) & 255 for k in range(w)); ant = f
    return s
for t, n in enumerate(('None', 'Sub', 'Up', 'Average', 'Paeth')): fil(f'predictor PNG {n}', '/FlateDecode', zlib.compress(png(t)), f'/DecodeParms<</Predictor {10 + t}/Colors 3/Columns 8>>')
fil('predictor TIFF', '/FlateDecode', zlib.compress(b''.join(bytes((CRU[i + k] - (CRU[i + k - 3] if k > 2 else 0)) & 255 for k in range(24)) for i in range(0, 192, 24))), '/DecodeParms<</Predictor 2/Colors 3/Columns 8>>'); fil('predictor TIFF de 16 bits', '/FlateDecode', zlib.compress(struct.pack('>4H', 0, 32768, 32767, 49153)), '/DecodeParms<</Predictor 2/BitsPerComponent 16/Columns 4>>', [[g(0), g(.5), g(1), g(.75)]], '/ColorSpace/DeviceGray/BitsPerComponent 16', 4); fil('predictor TIFF de 4 bits', '/FlateDecode', zlib.compress(b'\x08\x71'), '/DecodeParms<</Predictor 2/BitsPerComponent 4/Columns 4>>', [[g(0), g(8 / 15), g(1), g(0)]], '/ColorSpace/DeviceGray/BitsPerComponent 4', 4)
fil('predictor con LZW', '/LZWDecode', lzw(png(2)), '/DecodeParms<</Predictor 12/Colors 3/Columns 8>>'); fil('Crypt Identity', '[/Crypt/FlateDecode]', zlib.compress(CRU), '/DecodeParms[<</Name/Identity>>null]')
BN = np.array([[(i // 4 * 3 + j // 4 * j // 8) % 2 for j in range(32)] for i in range(32)], np.uint8); BF = [[g(0) if v else None for v in f] for f in BN]
def tiff(comp, **k):
    s = io.BytesIO(); Image.fromarray(BN * 255).convert('1', dither=0).point(lambda v: 255 - v).save(s, 'TIFF', compression=comp, **k); t = Image.open(io.BytesIO(s.getvalue())); o, n = t.tag_v2[273], t.tag_v2[279]; return b''.join(s.getvalue()[a:a + m] for a, m in zip(o, n)), t.tag_v2.get(262), t.tag_v2.get(266, 1)
def fax(nombre, comp, parms, **k):
    d, foto, _ = tiff(comp, **k); fil(nombre, '/CCITTFaxDecode', d, f'/DecodeParms<</Columns 32/Rows 32{parms}>>', FAX(d, parms, foto), '/ColorSpace/DeviceGray/BitsPerComponent 1', 32)
def FAX(d, parms, foto):
    """foto 0: el blanco del fax es blanco. La imagen se guardó invertida: lo que en BN es 1 queda negro."""
    neg = [[(g(0) if v else None) if foto == 0 else (None if v else g(0)) for v in f] for f in BN]; return [[None if c else g(0) for c in f] for f in neg] if 'BlackIs1' in parms else neg
fax('fax G4', 'group4', '/K -1'); fax('fax G4 con BlackIs1', 'group4', '/K -1/BlackIs1 true'); fax('fax G3 de una dimensión', 'group3', '/K 0/EndOfLine true'); fax('fax G3 de dos dimensiones', 'group3', '/K 4/EndOfLine true', tiffinfo={292: 1})

# ----------------------------------------------------------------------------------------------------------- 8.7 mosaicos y sombreados
tema('mosaicos'); MO = '/Pattern<</P 10 0 R>>'; P0 = '/Pattern cs /P scn '; TODO = '0 0 200 200 re f '
def mos(d, c, bb='0 0 20 20', px=1, xs=40, ys=40, res=''): return flujo(f'/Type/Pattern/PatternType 1/PaintType {px}/TilingType 1/BBox[{bb}]/XStep {xs}/YStep {ys}/Resources<<{res}>>{d}', c)
def rej(x0, y0, paso, w, h, c=ROJO, py=None): py = py or paso; return ''.join(R(x0 + i * paso, y0 + j * py, w, h, c) for i in range(-12, 12) for j in range(-12, 12) if -40 < x0 + i * paso < 200 and -40 < y0 + j * py < 200)
UNO = '1 0 0 rg 0 0 20 20 re f'
caso('mosaico de color', P0 + TODO, rej(0, 0, 40, 20, 20), MO, {10: mos('', UNO)}); caso('mosaico con Matrix', P0 + TODO, rej(10, 10, 80, 40, 40), MO, {10: mos('/Matrix[2 0 0 2 10 10]', UNO)}); caso('mosaico sin color', '/E cs 0 0 1 /P scn ' + TODO, rej(0, 0, 40, 20, 20, AZUL), MO + '/ColorSpace<</E[/Pattern/DeviceRGB]>>', {10: mos('', '0 0 20 20 re f', px=2)})
caso('mosaico: BBox recorta', P0 + TODO, rej(0, 0, 40, 10, 20), MO, {10: mos('', UNO, bb='0 0 10 20')}); caso('mosaico con pasos negativos', P0 + TODO, rej(0, 0, 40, 20, 20), MO, {10: mos('', UNO, xs=-40, ys=-40)}); caso('mosaico: BBox mayor que el paso', P0 + TODO, R(0, 0, 200, 200, ROJO), MO, {10: mos('', '1 0 0 rg 0 0 40 40 re f', bb='0 0 40 40', xs=20, ys=20)}); caso('mosaico con BBox que no empieza en cero', P0 + TODO, rej(-10, -10, 40, 20, 20), MO, {10: mos('', '1 0 0 rg -10 -10 20 20 re f', bb='-10 -10 10 10')})
caso('mosaico: no lo mueve cm', '1 0 0 1 13 7 cm ' + P0 + '-13 -7 200 200 re f', rej(0, 0, 40, 20, 20), MO, {10: mos('', UNO)}); caso('mosaico en el trazo', '/Pattern CS /P SCN 100 w 0 100 m 200 100 l S', '0 50 200 100 re W n ' + rej(0, 0, 40, 20, 20), MO, {10: mos('', UNO)}); caso('mosaico girado', P0 + TODO, rej(20, 0, 40, 20, 20), MO, {10: mos('/Matrix[0 1 -1 0 0 0]', UNO)}); caso('mosaico dentro de otro', P0 + TODO, rej(0, 0, 40, 10, 20), MO, {10: mos('', '/Pattern cs /P scn 0 0 20 20 re f', res='/Pattern<</P 11 0 R>>'), 11: mos('', '1 0 0 rg 0 0 10 40 re f', bb='0 0 20 40', xs=40)})
caso('mosaico en un formulario: en la matriz del formulario', '1 0 0 1 10 10 cm /F Do', '10 10 100 100 re W n ' + rej(10, 10, 40, 20, 20), '/XObject<</F 11 0 R>>', {10: mos('', UNO), 11: flujo('/Type/XObject/Subtype/Form/BBox[0 0 100 100]/Resources<</Pattern<</P 10 0 R>>>>', P0 + TODO)})

tema('sombreados'); SA = '/Shading<</S 10 0 R>>'
esc = lambda *c: f'<</FunctionType 3/Domain[0 1]/Functions[{"".join(t2(k, k) for k in c)}]/Bounds[{" ".join(str((i + 1) / len(c)) for i in range(len(c) - 1))}]/Encode[{"0 1 " * len(c)}]>>'   # escalones: colores lisos
def som(t, d): return f'<</ShadingType {t}/ColorSpace/DeviceRGB{d}>>'
F2 = esc(ROJO, AZUL); AX = '/Coords[50 0 150 0]/Function ' + F2; MED = R(50, 0, 50, 200, ROJO) + R(100, 0, 50, 200, AZUL)
caso('axial', '/S sh', MED, SA, {10: som(2, AX)}); caso('axial con Extend', '/S sh', R(0, 0, 100, 200, ROJO) + R(100, 0, 100, 200, AZUL), SA, {10: som(2, AX + '/Extend[true true]')}); caso('axial con Extend solo al principio', '/S sh', R(0, 0, 100, 200, ROJO) + R(100, 0, 50, 200, AZUL), SA, {10: som(2, AX + '/Extend[true false]')}); caso('axial con BBox', '/S sh', R(60, 50, 40, 100, ROJO) + R(100, 50, 40, 100, AZUL), SA, {10: som(2, AX + '/BBox[60 50 140 150]')})
caso('axial con Domain', '/S sh', R(50, 0, 100, 200, AZUL), SA, {10: som(2, AX + '/Domain[.6 1]')}); caso('axial vertical y recortado', '50 50 100 100 re W n /S sh', R(50, 50, 100, 50, ROJO) + R(50, 100, 100, 50, AZUL), SA, {10: som(2, '/Coords[0 50 0 150]/Function ' + F2)}); caso('axial con una función por componente', '/S sh', R(0, 0, 200, 200, '.5 0 1'), SA, {10: som(2, '/Coords[0 0 200 0]/Function[' + ''.join(f'<</FunctionType 2/Domain[0 1]/N 1/C0[{v}]/C1[{v}]>>' for v in (.5, 0, 1)) + ']')}); caso('axial con los extremos juntos: nada', R(20, 20, 50, 50) + '/S sh', R(20, 20, 50, 50), SA, {10: som(2, '/Coords[50 50 50 50]/Extend[true true]/Function ' + F2)}); caso('sh ignora Background', '/S sh', MED, SA, {10: som(2, AX + '/Background[0 1 0]')})
caso('axial, degradado de verdad', '/S sh', ''.join(R(i, 0, 1, 200, rgb((i + .5) / 200, 0, 0)) for i in range(200)), SA, {10: som(2, '/Coords[0 0 200 0]/Function ' + t2('0 0 0', ROJO))}, 4)
RA = '/Coords[100 100 0 100 100 80]/Function ' + F2
caso('radial', '/S sh', disco(100, 100, 80, AZUL) + disco(100, 100, 40, ROJO), SA, {10: som(3, RA)}); caso('radial con Extend', '/S sh', R(0, 0, 200, 200, AZUL) + disco(100, 100, 40, ROJO), SA, {10: som(3, RA + '/Extend[true true]')}); caso('radial con círculo de dentro', '/S sh', disco(100, 100, 80, AZUL) + disco(100, 100, 60, ROJO) + disco(100, 100, 40, '1 1 1'), SA, {10: som(3, '/Coords[100 100 40 100 100 80]/Function ' + F2)}); caso('radial con círculo de dentro y Extend', '/S sh', disco(100, 100, 80, AZUL) + disco(100, 100, 60, ROJO), SA, {10: som(3, '/Coords[100 100 40 100 100 80]/Extend[true false]/Function ' + F2)})
caso('radial con radios iguales: un tubo', '/S sh', R(50, 60, 100, 80, ROJO) + disco(50, 100, 40, ROJO) + disco(150, 100, 40, ROJO), SA, {10: som(3, '/Coords[50 100 40 150 100 40]/Function ' + t2(ROJO, ROJO))}); caso('radial en cono con Extend', '0 0 100 200 re W n /S sh', '0 0 100 200 re W n 1 0 0 rg 0 100 m 200 200 l 200 0 l f', SA, {10: som(3, f'/Coords[50 100 {50 * math.sin(math.atan(.5)):.5f} 150 100 {150 * math.sin(math.atan(.5)):.5f}]/Extend[true true]/Function ' + t2(ROJO, ROJO))})
caso('patrón de sombreado con Background', P0 + '20 20 160 160 re f', R(20, 20, 160, 160, VERDE) + R(50, 20, 50, 160, ROJO) + R(100, 20, 50, 160, AZUL), MO, {10: f'<</PatternType 2/Shading{som(2, AX + "/Background[0 1 0]")}>>'}); caso('patrón de sombreado con Matrix', '1 0 0 1 9 9 cm ' + P0 + '-9 -9 200 200 re f', R(60, 0, 50, 200, ROJO) + R(110, 0, 50, 200, AZUL), MO, {10: f'<</PatternType 2/Matrix[1 0 0 1 10 0]/Shading{som(2, AX)}>>'}); caso('patrón de sombreado en el trazo', '/Pattern CS /P SCN 40 w 0 100 m 200 100 l S', R(50, 80, 50, 40, ROJO) + R(100, 80, 50, 40, AZUL), MO, {10: f'<</PatternType 2/Shading{som(2, AX)}>>'})
f1 = flujo('/FunctionType 4/Domain[0 1 0 1]/Range[0 1 0 1 0 1]', '{ pop .5 lt {1 0 0}{0 0 1} ifelse }')
caso('por función (tipo 1)', '/S sh', R(50, 50, 50, 100, ROJO) + R(100, 50, 50, 100, AZUL), SA, {10: som(1, '/Matrix[100 0 0 100 50 50]/Function 11 0 R'), 11: f1}); caso('por función con Domain', '/S sh', R(0, 0, 100, 200, ROJO) + R(100, 0, 100, 200, AZUL), SA, {10: som(1, '/Domain[0 200 0 200]/Function 11 0 R'), 11: flujo('/FunctionType 4/Domain[0 200 0 200]/Range[0 1 0 1 0 1]', '{ pop 100 lt {1 0 0}{0 0 1} ifelse }')})
MA = '/BitsPerCoordinate 16/BitsPerComponent 8/BitsPerFlag 8/Decode[0 200 0 200 0 1 0 1 0 1]'; pt = lambda x, y: struct.pack('>HH', round(x / 200 * 65535), round(y / 200 * 65535)); ro = b'\xff\0\0'; TRI = lambda *v: '1 0 0 rg ' + ' '.join(f'{x} {y} {"l" if i else "m"}' for i, (x, y) in enumerate(v)) + ' f '
def vert(f, x, y): return bytes([f]) + pt(x, y) + ro
def malla(t, d, datos): return {10: flujo(f'/ShadingType {t}/ColorSpace/DeviceRGB{d}', datos)}
caso('triángulos sueltos (tipo 4)', '/S sh', TRI((20, 20), (180, 20), (100, 180)), SA, malla(4, MA, vert(0, 20, 20) + vert(0, 180, 20) + vert(0, 100, 180))); caso('triángulos con banderas 1 y 2', '/S sh', TRI((20, 20), (180, 20), (180, 100), (100, 180), (20, 100)), SA, malla(4, MA, vert(0, 20, 20) + vert(0, 180, 20) + vert(0, 20, 100) + vert(1, 180, 100) + vert(1, 100, 180)))
caso('triángulos con bandera 2', '/S sh', TRI((100, 20), (180, 100), (100, 180), (20, 100)), SA, malla(4, MA, vert(0, 100, 20) + vert(0, 180, 100) + vert(0, 100, 180) + vert(2, 20, 100))); caso('triángulos con Function', '/S sh', TRI((20, 20), (180, 20), (100, 180)), SA, malla(4, '/BitsPerCoordinate 16/BitsPerComponent 8/BitsPerFlag 8/Decode[0 200 0 200 0 1]/Function ' + t2('0 0 0', ROJO), b''.join(b'\0' + pt(x, y) + b'\xff' for x, y in ((20, 20), (180, 20), (100, 180)))))
caso('retícula (tipo 5)', '/S sh', R(20, 20, 160, 160, ROJO), SA, malla(5, MA.replace('/BitsPerFlag 8', '') + '/VerticesPerRow 3', b''.join(pt(x, y) + ro for y in (20, 100, 180) for x in (20, 100, 180))))
def borde(x0, y0, x1, y1): return [(x0 + (x1 - x0) * k / 3, y0 + (y1 - y0) * k / 3) for k in range(3)]
def coons(a, z): e = [(a, a), (a, z), (z, z), (z, a)]; return sum((borde(*e[i], *e[(i + 1) % 4]) for i in range(4)), [])
caso('Coons (tipo 6)', '/S sh', R(20, 20, 160, 160, ROJO), SA, malla(6, MA, b'\0' + b''.join(pt(*p) for p in coons(20, 180)) + ro * 4)); DEN = [(20 + 160 * i / 3, 20 + 160 * j / 3) for i, j in ((1, 1), (1, 2), (2, 2), (2, 1))]
caso('tensor (tipo 7)', '/S sh', R(20, 20, 160, 160, ROJO), SA, malla(7, MA, b'\0' + b''.join(pt(*p) for p in coons(20, 180) + DEN) + ro * 4)); caso('Coons encadenado con bandera 2', '/S sh', R(20, 20, 160, 80, ROJO), SA, malla(6, MA, b'\0' + b''.join(pt(*p) for p in (borde(20, 20, 20, 100) + borde(20, 100, 100, 100) + borde(100, 100, 100, 20) + borde(100, 20, 20, 20))) + ro * 4 + b'\2' + b''.join(pt(*p) for p in borde(100, 20, 180, 20)[1:] + borde(180, 20, 180, 100) + borde(180, 100, 100, 100)) + ro * 2))
caso('malla con degradado', '/S sh', ''.join(R(20 + i, 20, 1, 160, rgb((i + .5) / 160, 0, 0)) for i in range(160)), SA, malla(5, MA.replace('/BitsPerFlag 8', '') + '/VerticesPerRow 2', b''.join(pt(x, y) + c for y in (20, 180) for x, c in ((20, bytes(3)), (180, ro)))), 8)

# --------------------------------------------------------------------------------------------------------------------------- 11 transparencia
tema('modos de fusión'); CB, CS = (.8, .4, .2), (.3, .6, .9); lum = lambda c: .3 * c[0] + .59 * c[1] + .11 * c[2]
def clip(c):
    l, n, x = lum(c), min(c), max(c)
    if n < 0: c = [l + (v - l) * l / (l - n) for v in c]
    if x > 1: c = [l + (v - l) * (1 - l) / (x - l) for v in c]
    return c
def setlum(c, l): d = l - lum(c); return clip([v + d for v in c])
def setsat(c, s): n, x = min(c), max(c); return [(v - n) * s / (x - n) if x > n else 0 for v in c]
sat = lambda c: max(c) - min(c); hl = lambda u, s: 2 * u * s if s <= .5 else 1 - 2 * (1 - u) * (1 - s)
def suave(u, s): return u - (1 - 2 * s) * u * (1 - u) if s <= .5 else u + (2 * s - 1) * ((((16 * u - 12) * u + 4) * u if u <= .25 else math.sqrt(u)) - u)
MODOS = {'Normal': lambda u, s: s, 'Compatible': lambda u, s: s, 'Multiply': lambda u, s: u * s, 'Screen': lambda u, s: u + s - u * s, 'Overlay': lambda u, s: hl(s, u), 'Darken': min, 'Lighten': max, 'ColorDodge': lambda u, s: 0 if u == 0 else 1 if u >= 1 - s else u / (1 - s), 'ColorBurn': lambda u, s: 1 if u == 1 else 0 if 1 - u >= s else 1 - (1 - u) / s, 'HardLight': hl, 'SoftLight': suave, 'Difference': lambda u, s: abs(u - s), 'Exclusion': lambda u, s: u + s - 2 * u * s}
DOSC = lambda n: R(0, 0, 200, 200, rgb(*CB)) + n + R(50, 50, 100, 100, rgb(*CS))
for m, f in MODOS.items(): caso(m, DOSC('/G gs '), R(0, 0, 200, 200, rgb(*CB)) + Q(rgb(*(f(u, s) for u, s in zip(CB, CS)))), f'/ExtGState<</G<</BM/{m}>>>>', tol=5)
for m, c in (('Hue', setlum(setsat(CS, sat(CB)), lum(CB))), ('Saturation', setlum(setsat(CB, sat(CS)), lum(CB))), ('Color', setlum(CS, lum(CB))), ('Luminosity', setlum(CB, lum(CS)))): caso(m, DOSC('/G gs '), R(0, 0, 200, 200, rgb(*CB)) + Q(rgb(*c)), f'/ExtGState<</G<</BM/{m}>>>>', tol=5)
caso('lista de modos: el primero que se conoce', DOSC('/G gs '), R(0, 0, 200, 200, rgb(*CB)) + Q(rgb(*(u * s for u, s in zip(CB, CS)))), '/ExtGState<</G<</BM[/Raro/Multiply]>>>>'); caso('modo desconocido: Normal', DOSC('/G gs '), DOSC(''), '/ExtGState<</G<</BM/Raro>>>>'); caso('fusión con opacidad', DOSC('/G gs '), R(0, 0, 200, 200, rgb(*CB)) + Q(rgb(*(u * .5 + .5 * u * s for u, s in zip(CB, CS)))), '/ExtGState<</G<</BM/Multiply/ca .5>>>>')

tema('transparencia'); GF = lambda d, c, r='', bb='0 0 200 200': flujo(f'/Type/XObject/Subtype/Form/BBox[{bb}]/Resources<<{r}>>{d}', c); G2 = '/Group<</S/Transparency%s>>'; XF = '/XObject<</F 10 0 R>>'; M5 = '/ExtGState<</G<</ca .5/CA .5>>/N<</ca 1/BM/Normal/SMask/None>>/M<</BM/Multiply>>/S<</SMask 12 0 R>>>>'; DOSR = R(40, 40, 80, 80, ROJO) + R(80, 80, 80, 80, AZUL)
caso('ca', '/G gs ' + Q(ROJO), Q('1 .5 .5'), M5); caso('CA en el trazo, y no en el relleno', '/G gs 100 w 0 0 1 RG 50 100 m 150 100 l S ' + R(0, 0, 40, 40), Q('.5 .5 1') + R(0, 0, 40, 40), '/ExtGState<</G<</CA .5>>>>'); caso('dos veces ca', '/G gs ' + Q('0 0 0') * 2, Q('.25 .25 .25'), M5)
caso('grupo con ca: se mezcla entero', '/G gs /F Do', R(40, 40, 80, 80, '1 .5 .5') + R(80, 80, 80, 80, '.5 .5 1'), M5 + XF, {10: GF(G2 % '', DOSR)}); caso('formulario sin grupo con ca: objeto a objeto', '/G gs /F Do', R(40, 40, 80, 80, '1 .5 .5') + R(80, 80, 80, 80, '.5 .5 1') + R(80, 80, 40, 40, '.5 .25 .75'), M5 + XF, {10: GF('', DOSR)})
caso('B con ca: relleno y trazo', '/G gs 1 0 0 rg 0 0 1 RG 40 w 60 60 80 80 re B', R(40, 40, 120, 120, '.5 .5 1') + R(80, 80, 40, 40, '1 .5 .5'), M5); caso('grupo aislado: no ve el fondo', FONDO + '/F Do', FONDO + Q(AZUL), XF, {10: GF(G2 % '/I true', '/M gs ' + Q(AZUL), M5)}); caso('grupo no aislado: ve el fondo', FONDO + '/F Do', FONDO + Q('0 0 0'), XF, {10: GF(G2 % '/I false', '/M gs ' + Q(AZUL), M5)})
caso('grupo knockout', '/F Do', R(40, 40, 80, 80, '1 .5 .5') + R(80, 80, 80, 80, '.5 .5 1'), XF, {10: GF(G2 % '/K true', '/G gs ' + DOSR, M5)}); caso('grupo sin knockout', '/F Do', R(40, 40, 80, 80, '1 .5 .5') + R(80, 80, 80, 80, '.5 .5 1') + R(80, 80, 40, 40, '.5 .25 .75'), XF, {10: GF(G2 % '/I true', '/G gs ' + DOSR, M5)}); caso('grupo con fusión', FONDO + '/M gs /F Do', FONDO + Q('0 0 0'), M5 + XF, {10: GF(G2 % '/I true', Q(AZUL))}); caso('grupo dentro de grupo', '/G gs /F Do', Q('1 .75 .75'), M5 + XF, {10: GF(G2 % '', '/G gs /F Do', M5 + '/XObject<</F 11 0 R>>'), 11: GF(G2 % '', Q(ROJO))})
def mask(d, c, bb='0 0 200 200', cs='/CS/DeviceGray'): return {12: f'<</S{d}/G 13 0 R>>', 13: GF(G2 % cs, c, bb=bb)}
caso('máscara de luminosidad', '/S gs ' + Q(ROJO), R(50, 50, 50, 100, ROJO) + R(100, 50, 50, 100, '1 .5 .5'), M5, mask('/Luminosity', '1 g 0 0 100 200 re f .5 g 100 0 100 200 re f')); caso('máscara de luminosidad: el fondo es negro', '/S gs ' + Q(ROJO), R(50, 50, 50, 100, ROJO), M5, mask('/Luminosity', '1 g 0 0 100 200 re f')); caso('máscara de luminosidad con BC', '/S gs ' + Q(ROJO), R(50, 50, 50, 100, '1 1 1') + R(100, 50, 50, 100, ROJO), M5, mask('/Luminosity/BC[1]', '0 g 0 0 100 200 re f')); caso('máscara de luminosidad en RGB', '/S gs ' + Q(ROJO), Q('1 .41 .41'), M5, mask('/Luminosity', '0 1 0 rg 0 0 200 200 re f', cs='/CS/DeviceRGB'), 8)
caso('máscara de alfa', '/S gs ' + Q(ROJO), R(50, 50, 50, 100, ROJO), M5, mask('/Alpha', '0 g 0 0 100 200 re f')); caso('máscara con TR', '/S gs ' + Q(ROJO), R(100, 50, 50, 100, ROJO), M5, mask('/Luminosity/TR<</FunctionType 2/Domain[0 1]/N 1/C0[1]/C1[0]>>', '1 g 0 0 100 200 re f')); caso('máscara con TR Identity', '/S gs ' + Q(ROJO), R(50, 50, 50, 100, ROJO), M5, mask('/Luminosity/TR/Identity', '1 g 0 0 100 200 re f')); caso('SMask None la quita', '/S gs /N gs ' + Q(ROJO), Q(ROJO), M5, mask('/Alpha', ''))
caso('la máscara usa la matriz de cuando se puso', '1 0 0 1 50 0 cm /S gs 1 0 0 1 -50 0 cm ' + R(0, 0, 200, 200, ROJO), R(50, 0, 100, 200, ROJO), M5, mask('/Alpha', '0 g 0 0 100 200 re f')); caso('imagen con ca', '/G gs ' + PON, cuadros([['1 .5 .5']]), M5 + XI, {10: img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8', b'\xff\0\0')}); caso('sombreado con ca', '/G gs /S sh', R(50, 0, 50, 200, '1 .5 .5') + R(100, 0, 50, 200, '.5 .5 1'), M5 + SA, {10: som(2, AX)}); caso('sobreimpresión que no cambia RGB', '/G gs ' + Q(ROJO), Q(ROJO), '/ExtGState<</G<</OP true/op true/OPM 1>>>>')

# --------------------------------------------------------------------------------------------------------------------------- 9 texto
tema('texto'); TTF = tabla([(0, 0, 500, 500), (0, 0, 500, 1000), (0, 0, 200, 800), (0, 0, 0, 0)], {65: 1, 66: 2, 67: 3, 32: 4, 0xE9: 2})   # A: media caja; B: alta; C: palo
def desc(extra='/FontFile2 12 0 R', fl=32, mw=''): return f'<</Type/FontDescriptor/FontName/Caja/Flags {fl}/Ascent 1000/Descent 0/CapHeight 1000/ItalicAngle 0/StemV 80/FontBBox[0 0 1000 1000]{mw}{extra}>>'
def fuente(enc='/Encoding/WinAnsiEncoding', wid='/FirstChar 65/LastChar 67/Widths[600 600 600]', f=TTF, fl=32, mw='/MissingWidth 600'): return {10: f'<</Type/Font/Subtype/TrueType/BaseFont/Caja{enc}{wid}/FontDescriptor 11 0 R>>', 11: desc(fl=fl, mw=mw), 12: flujo('', f)}
FT = '/Font<</F 10 0 R>>'; LET = {'A': (0, .5, .5), 'B': (0, .5, 1), 'C': (0, .2, .8)}
def letras(lista, t=40, c='0 0 0'): return ''.join(R(round(x + LET[l][0] * t, 4), y, LET[l][1] * t, LET[l][2] * t, c) for x, y, l in lista)
def tx(nombre, c, lista, igual=None, fu=None, res='', t=40, **k): caso(nombre, f'BT /F 40 Tf {c} ET', igual if igual is not None else letras(lista, t), FT + res, fu or fuente(), **k)
tx('Tj', '20 100 Td (AB) Tj', [(20, 100, 'A'), (44, 100, 'B')]); tx('Widths mandan sobre la fuente', '20 100 Td (AAA) Tj', [(20, 100, 'A'), (52, 100, 'A'), (84, 100, 'A')], fu=fuente(wid='/FirstChar 65/LastChar 67/Widths[800 600 600]')); tx('MissingWidth', '20 100 Td (AB) Tj', [(20, 100, 'A'), (60, 100, 'B')], fu=fuente(wid='/FirstChar 66/LastChar 67/Widths[600 600]', mw='/MissingWidth 1000')); tx('TJ con números', '20 100 Td [(A)-500(A)100(B)] TJ', [(20, 100, 'A'), (64, 100, 'A'), (84, 100, 'B')])
tx('Tc', '10 Tc 20 100 Td (AAA) Tj', [(20, 100, 'A'), (54, 100, 'A'), (88, 100, 'A')]); tx('Tw solo en el espacio', '20 Tw 20 100 Td (A A) Tj', [(20, 100, 'A'), (88, 100, 'A')]); tx('Tz', '50 Tz 20 100 Td (AA) Tj', None, R(20, 100, 10, 20) + R(32, 100, 10, 20)); tx('Tz también estira Tc', '50 Tz 20 Tc 20 100 Td (AA) Tj', None, R(20, 100, 10, 20) + R(42, 100, 10, 20)); tx('Ts', '20 100 Td (A) Tj 10 Ts (A) Tj', [(20, 100, 'A'), (44, 110, 'A')])
tx('TL y T*', '30 TL 20 100 Td (A) Tj T* (B) Tj', [(20, 100, 'A'), (20, 70, 'B')]); tx("'", "30 TL 20 100 Td (A) Tj (B) '", [(20, 100, 'A'), (20, 70, 'B')]); tx('"', '30 TL 20 100 Td (A) Tj 0 10 (AA) "', [(20, 100, 'A'), (20, 70, 'A'), (54, 70, 'A')]); tx('TD pone la interlínea', '20 100 Td 0 -30 TD (A) Tj T* (B) Tj', [(20, 70, 'A'), (20, 40, 'B')]); tx('Td desde el principio de la línea', '20 100 Td (AAA) Tj 10 -40 Td (B) Tj', [(20, 100, 'A'), (44, 100, 'A'), (68, 100, 'A'), (30, 60, 'B')])
tx('Tm', '0 1 -1 0 100 50 Tm (AB) Tj', None, R(80, 50, 20, 20) + R(60, 74, 40, 20)); tx('Tm sustituye, no se acumula', '2 0 0 2 0 0 Tm 1 0 0 1 20 100 Tm (A) Tj', [(20, 100, 'A')]); tx('cuerpo negativo', '/F -40 Tf 100 100 Td (A) Tj', None, R(80, 80, 20, 20)); tx('Tr 1: contorno', '4 w 1 Tr 20 100 Td (A) Tj', None, '4 w 20 100 20 20 re S'); tx('Tr 2: relleno y contorno', '1 0 0 rg 4 w 2 Tr 20 100 Td (A) Tj', None, R(20, 100, 20, 20, ROJO) + '4 w 20 100 20 20 re S'); tx('Tr 3: invisible, pero avanza', '3 Tr 20 100 Td (A) Tj 0 Tr (A) Tj', [(44, 100, 'A')])
caso('Tr 7: recorta', 'BT /F 40 Tf 7 Tr 20 100 Td (AB) Tj ET ' + R(0, 0, 200, 200, ROJO), letras([(20, 100, 'A'), (44, 100, 'B')], c=ROJO), FT, fuente()); caso('Tr 5: contorno y recorte', 'BT /F 40 Tf 4 w 5 Tr 20 100 Td (B) Tj ET ' + R(0, 0, 200, 120, ROJO), '4 w 20 100 20 40 re S ' + R(20, 100, 20, 20, ROJO), FT, fuente()); caso('Tr 7 sin letras: nada queda fuera', 'BT /F 40 Tf 7 Tr ET ' + Q(ROJO), Q(ROJO), FT, fuente()); caso('el estado del texto sigue fuera de BT', '/F 40 Tf 10 Tc BT 20 100 Td (A) Tj ET BT 20 50 Td (AA) Tj ET', letras([(20, 100, 'A'), (20, 50, 'A'), (54, 50, 'A')]), FT, fuente()); caso('fuente en ExtGState', '/G gs BT 20 100 Td (A) Tj ET', letras([(20, 100, 'A')]), '/ExtGState<</G<</Font[10 0 R 40]>>>>', fuente())
tx('cadena en hexadecimal impar', '20 100 Td <41 4> Tj', [(20, 100, 'A')], fu=fuente(wid='/FirstChar 64/LastChar 67/Widths[600 600 600 600]')); tx('escapes en las cadenas', r'20 100 Td (\101\102\1031\
) Tj', [(20, 100, 'A'), (44, 100, 'B'), (68, 100, 'C')]); tx('patrón en el texto', '/Pattern cs /P scn 20 100 Td (B) Tj', None, R(20, 100, 20, 40, ROJO), {**fuente(), 13: mos('', '1 0 0 rg 0 0 40 40 re f', bb='0 0 40 40')}, '/Pattern<</P 13 0 R>>')
tema('fuentes')
tx('Differences', '20 100 Td (AZ) Tj', [(20, 100, 'B'), (44, 100, 'A')], fu=fuente('/Encoding<</BaseEncoding/WinAnsiEncoding/Differences[65/B 90/A]>>', '/FirstChar 65/LastChar 90/Widths[' + '600 ' * 26 + ']')); tx('MacRoman', '20 100 Td <8E> Tj', [(20, 100, 'B')], fu=fuente('/Encoding/MacRomanEncoding', '/FirstChar 142/LastChar 142/Widths[600]')); tx('WinAnsi', '20 100 Td <E9> Tj', [(20, 100, 'B')], fu=fuente(wid='/FirstChar 233/LastChar 233/Widths[600]'))
tx('simbólica, por el cmap', '20 100 Td (AB) Tj', [(20, 100, 'A'), (44, 100, 'B')], fu=fuente('', fl=4)); T30 = tabla([(0, 0, 500, 500), (0, 0, 500, 1000)], {0xF041: 1, 0xF042: 2}).replace(struct.pack('>HHHHI', 0, 1, 3, 1, 12), struct.pack('>HHHHI', 0, 1, 3, 0, 12)); tx('simbólica con cmap (3,0)', '20 100 Td (AB) Tj', [(20, 100, 'A'), (44, 100, 'B')], fu=fuente('', f=T30, fl=4))
def cid(enc='/Identity-H', des='/DW 600', gid='/CIDToGIDMap/Identity', mas=None): return {10: f'<</Type/Font/Subtype/Type0/BaseFont/Caja/Encoding{enc}/DescendantFonts[13 0 R]>>', 11: desc(fl=4), 12: flujo('', TTF), 13: f'<</Type/Font/Subtype/CIDFontType2/BaseFont/Caja/CIDSystemInfo<</Registry(Adobe)/Ordering(Identity)/Supplement 0>>{des}{gid}/FontDescriptor 11 0 R>>', **(mas or {})}
tx('Type0 Identity-H', '20 100 Td <00010002> Tj', [(20, 100, 'A'), (44, 100, 'B')], fu=cid()); tx('DW por omisión: 1000', '20 100 Td <00010002> Tj', [(20, 100, 'A'), (60, 100, 'B')], fu=cid(des='')); tx('W con lista', '20 100 Td <000100020001> Tj', [(20, 100, 'A'), (60, 100, 'B'), (92, 100, 'A')], fu=cid(des='/DW 600/W[1[1000 800]]')); tx('W con intervalo', '20 100 Td <000100020001> Tj', [(20, 100, 'A'), (60, 100, 'B'), (100, 100, 'A')], fu=cid(des='/DW 600/W[1 2 1000]')); tx('CIDToGIDMap en un flujo', '20 100 Td <00050006> Tj', [(20, 100, 'B'), (44, 100, 'A')], fu=cid(gid='/CIDToGIDMap 14 0 R', mas={14: flujo('', bytes(10) + b'\0\2\0\1')}))
tx('Tw no vale en códigos de dos bytes', '20 Tw 20 100 Td <000100200001> Tj', [(20, 100, 'A'), (68, 100, 'A')], fu=cid()); tx('vertical: DW2 por omisión', '100 150 Td <00010001> Tj', None, R(88, 114.8, 20, 20) + R(88, 74.8, 20, 20), cid('/Identity-V')); tx('vertical con W2', '100 150 Td <00010001> Tj', None, R(100, 130, 20, 20) + R(100, 110, 20, 20), cid('/Identity-V', '/DW 600/W2[1[-500 0 500]]')); tx('vertical con DW2', '100 150 Td <00010001> Tj', None, R(88, 130, 20, 20) + R(88, 110, 20, 20), cid('/Identity-V', '/DW 600/DW2[500 -500]'))
def cmap(c, usa='', v=0): return flujo(f'/Type/CMap/CMapName/X/CIDSystemInfo<</Registry(Adobe)/Ordering(Identity)/Supplement 0>>/WMode {v}{"/UseCMap/Identity-H" if usa else ""}', f'/CIDInit/ProcSet findresource begin 12 dict begin begincmap {usa} /CMapName/X def /CMapType 1 def /WMode {v} def {c} endcmap end end')
UNB = '1 begincodespacerange<00><FF>endcodespacerange '
tx('CMap propio: cidchar y cidrange', '20 100 Td (AZ) Tj', [(20, 100, 'A'), (44, 100, 'B')], fu=cid(' 14 0 R', mas={14: cmap(UNB + '1 begincidrange<41><42>1 endcidrange 1 begincidchar<5A>2 endcidchar')})); tx('CMap con códigos de uno y dos bytes', '20 100 Td <41 8142> Tj', [(20, 100, 'A'), (44, 100, 'B')], fu=cid(' 14 0 R', mas={14: cmap('2 begincodespacerange<00><7F><8100><81FF>endcodespacerange 2 begincidrange<41><41>1<8142><8142>2 endcidrange')})); tx('CMap con usecmap', '20 100 Td <00010009> Tj', [(20, 100, 'A'), (44, 100, 'B')], fu=cid(' 14 0 R', mas={14: cmap('1 begincidchar<0009>2 endcidchar', '/Identity-H usecmap')})); tx('Tw con CMap de un byte', '20 Tw 20 100 Td (A A) Tj', [(20, 100, 'A'), (88, 100, 'A')], fu=cid(' 14 0 R', mas={14: cmap(UNB + '2 begincidrange<41><41>1<20><20>4 endcidrange')}))
def t3(proc, fm='.001 0 0 .001 0 0', w=600, res=''): return {10: f'<</Type/Font/Subtype/Type3/FontBBox[0 0 0 0]/FontMatrix[{fm}]/FirstChar 65/LastChar 65/Widths[{w}]/Encoding<</Differences[65/a]>>/CharProcs<</a 11 0 R>>{res}>>', 11: flujo('', proc)}
tx('Type3 con d1: el color del texto', '1 0 0 rg 20 100 Td (AA) Tj', None, R(20, 100, 20, 20, ROJO) + R(44, 100, 20, 20, ROJO), t3('600 0 0 0 500 500 d1 0 0 1 rg 0 0 500 500 re f')); tx('Type3 con d0: su propio color', '1 0 0 rg 20 100 Td (A) Tj', None, R(20, 100, 20, 20, AZUL), t3('600 0 d0 0 0 1 rg 0 0 500 500 re f')); tx('Type3 con otra FontMatrix', '20 100 Td (AA) Tj', None, R(20, 100, 20, 20) + R(60, 100, 20, 20), t3('1 0 0 0 1 1 d1 0 0 .5 .5 re f', '1 0 0 1 0 0', 1)); tx('Type3 con sus recursos', '20 100 Td (A) Tj', None, R(20, 100, 40, 40, ROJO), t3('1000 0 d0 1000 0 0 1000 0 0 cm /I Do', res='/Resources<</XObject<</I 12 0 R>>>>') | {12: img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8', b'\xff\0\0')}); tx('Type3 en modo invisible', '3 Tr 20 100 Td (A) Tj', None, '', t3('600 0 d0 0 0 500 500 re f'))

# --------------------------------------------------------------------------------------------------------------- 8.10 formularios, 8.11 capas
tema('formularios')
caso('Matrix y BBox', '/F Do', R(50, 50, 80, 40, ROJO), XF, {10: GF('/Matrix[2 0 0 2 50 50]', R(-50, -50, 300, 300, ROJO), bb='0 0 40 20')}); caso('no deja cambios fuera', '/F Do 50 50 100 100 re f', Q('0 0 0'), XF, {10: GF('', '1 0 0 rg 1 0 0 1 20 20 cm q')}); caso('hereda el color de fuera', '1 0 0 rg /F Do', Q(ROJO), XF, {10: GF('', C)}); caso('sin recursos: los de la página', '/F Do', Q(ROJO), XF + '/ColorSpace<</E/DeviceRGB>>', {10: flujo('/Type/XObject/Subtype/Form/BBox[0 0 200 200]', '/E cs 1 0 0 sc ' + C)}); caso('uno dentro de otro', '/F Do', R(70, 70, 40, 40, ROJO), XF, {10: GF('/Matrix[1 0 0 1 20 20]', '/F Do', '/XObject<</F 11 0 R>>'), 11: GF('/Matrix[1 0 0 1 50 50]', R(0, 0, 40, 40, ROJO))}); caso('uno que se llama a sí mismo', '/F Do', Q(ROJO), XF, {10: GF('', Q(ROJO) + '/F Do', XF)}); caso('BBox girado', '/F Do', '1 0 0 rg 100 20 m 180 100 l 100 180 l 20 100 l f', XF, {10: GF('/Matrix[.8 .8 -.8 .8 100 20]', R(-50, -50, 300, 300, ROJO), bb='0 0 100 100')})
tema('capas')
def capa(nombre, contenido, se_ve, d='', ocgs='11 0 R 12 0 R', extra=None, mc='11 0 R', res='', cat=''):
    caso(nombre, contenido + R(0, 0, 20, 20, AZUL), (Q(ROJO) if se_ve else '') + R(0, 0, 20, 20, AZUL), f'/Properties<</O {mc}>>{res}', {11: '<</Type/OCG/Name(a)>>', 12: '<</Type/OCG/Name(b)>>', **(extra or {})}, catalogo=f'/OCProperties<</OCGs[{ocgs}]/D<<{d}>>{cat}>>')
BDC = '/OC/O BDC ' + Q(ROJO) + 'EMC '
capa('encendida', BDC, 1); capa('apagada', BDC, 0, '/OFF[11 0 R]'); capa('BaseState OFF', BDC, 0, '/BaseState/OFF'); capa('BaseState OFF y ON', BDC, 1, '/BaseState/OFF/ON[11 0 R]'); capa('anidada en una apagada', '/OC/O BDC /P BMC EMC ' + Q(ROJO) + 'EMC ', 0, '/OFF[11 0 R]'); capa('apagada, pero el estado sigue', '/OC/O BDC 1 0 0 rg EMC ' + C + ' ', 1, '/OFF[11 0 R]'); capa('formulario con OC', '/F Do ', 0, '/OFF[11 0 R]', extra={10: GF('/OC 11 0 R', Q(ROJO))}, res=XF); capa('imagen con OC', PON, 0, '/OFF[11 0 R]', extra={10: img(1, 1, '/ColorSpace/DeviceRGB/BitsPerComponent 8/OC 11 0 R', b'\xff\0\0')}, res=XI)
for pol, ve in (('AllOn', 0), ('AnyOn', 1), ('AnyOff', 1), ('AllOff', 0)): capa(f'OCMD {pol}', BDC, ve, '/OFF[11 0 R]', mc=f'<</Type/OCMD/OCGs[11 0 R 12 0 R]/P/{pol}>>')
for n, ve, v in (('And', '[/And 11 0 R 12 0 R]', 0), ('Or', '[/Or 11 0 R 12 0 R]', 1), ('Not', '[/Not 11 0 R]', 1), ('anidada', '[/And[/Not 11 0 R][/Or 12 0 R 11 0 R]]', 1)): capa(f'expresión de visibilidad {n}', BDC, v, '/OFF[11 0 R]', mc=f'<</Type/OCMD/VE{ve}>>')
for n in ('And', 'Or'): capa(f'expresión {n} que se contiene ocho veces: acaba y se ve', BDC, 1, mc='<</Type/OCMD/VE 13 0 R>>', extra={13: f'[/{n}' + ' 13 0 R' * 8 + ']'})
capa('expresión compartida en 30 pisos: acaba', BDC, 1, mc='<</Type/OCMD/VE 13 0 R>>', extra={**{i: f'[/And {i + 1} 0 R {i + 1} 0 R]' for i in range(13, 43)}, 43: '[/And 11 0 R]'})
capa('OCMD sin grupos: se ve', BDC, 1, mc='<</Type/OCMD/OCGs[]>>')

# --------------------------------------------------------------------------------------------------------------------------- 12.5 anotaciones
tema('anotaciones')
def anot(nombre, igual, d='', ap='/AP<</N 11 0 R>>', forma=None, sub='Stamp', extra=None, **k): caso(nombre, '', igual, '', {10: f'<</Type/Annot/Subtype/{sub}/Rect[50 50 150 150]{ap}{d}>>', 11: forma or GF('', R(0, 0, 100, 100, ROJO), bb='0 0 100 100'), **(extra or {})}, pagina='/Annots[10 0 R]', **k)
anot('apariencia normal', Q(ROJO)); anot('BBox se estira al Rect', Q(ROJO), forma=GF('', R(0, 0, 10, 20, ROJO), bb='0 0 10 20')); anot('con Matrix girada', R(50, 50, 100, 50, ROJO), forma=GF('/Matrix[0 1 -1 0 0 0]', R(0, 0, 50, 100, ROJO), bb='0 0 100 100')); anot('oculta', '', '/F 2'); anot('NoView', '', '/F 32'); anot('Print no la quita de la pantalla', Q(ROJO), '/F 4'); anot('estados con AS', Q(ROJO), '/AS/Si', '/AP<</N<</Si 11 0 R/No 12 0 R>>>>', sub='Widget', extra={12: GF('', R(0, 0, 100, 100, AZUL), bb='0 0 100 100')}); anot('estado que no existe: nada', '', '/AS/Off', '/AP<</N<</Si 11 0 R>>>>', sub='Widget')
anot('campo de texto', Q(ROJO), '/FT/Tx/T(a)', sub='Widget'); anot('en una capa apagada', '', '/OC 13 0 R', extra={13: '<</Type/OCG/Name(a)>>'}, catalogo='/OCProperties<</OCGs[13 0 R]/D<</OFF[13 0 R]>>>>'); anot('Popup no se pinta', '', sub='Popup'); caso('van encima del contenido y en orden', Q(AZUL), Q(ROJO) + R(50, 50, 50, 50, VERDE), '', {10: '<</Type/Annot/Subtype/Stamp/Rect[50 50 150 150]/AP<</N 12 0 R>>>>', 11: '<</Type/Annot/Subtype/Stamp/Rect[50 50 100 100]/AP<</N 13 0 R>>>>', 12: GF('', R(0, 0, 9, 9, ROJO), bb='0 0 9 9'), 13: GF('', R(0, 0, 9, 9, VERDE), bb='0 0 9 9')}, pagina='/Annots[10 0 R 11 0 R]')
for s in ('Highlight', 'FreeText', 'Ink', 'Line', 'Square', 'Link'): anot(f'{s} con apariencia', Q(ROJO), sub=s)

# --------------------------------------------------------------------------------------------------------------------------- 7.5 y 7.7 el fichero
tema('página'); ESQ = R(0, 0, 60, 30, ROJO) + R(150, 150, 50, 50, AZUL)
for g_, ig in ((90, R(0, 140, 30, 60, ROJO) + R(150, 0, 50, 50, AZUL)), (180, R(140, 170, 60, 30, ROJO) + R(0, 0, 50, 50, AZUL)), (270, R(170, 0, 30, 60, ROJO) + R(0, 150, 50, 50, AZUL)), (-90, R(170, 0, 30, 60, ROJO) + R(0, 150, 50, 50, AZUL)), (450, R(0, 140, 30, 60, ROJO) + R(150, 0, 50, 50, AZUL))): caso(f'Rotate {g_}', ESQ, ig, pagina=f'/Rotate {g_}')
caso('CropBox', R(50, 50, 100, 100, ROJO) + R(50, 50, 50, 50, AZUL), R(0, 0, 200, 200, ROJO) + R(0, 0, 100, 100, AZUL), pagina='/CropBox[50 50 150 150]'); caso('CropBox mayor que MediaBox', ESQ, ESQ, pagina='/CropBox[-50 -50 900 900]'); caso('MediaBox que no empieza en cero', R(-100, -100, 60, 30, ROJO), R(0, 0, 60, 30, ROJO), caja='-100 -100 100 100'); caso('MediaBox con las esquinas cambiadas', ESQ, ESQ, caja='200 200 0 0'); caso('UserUnit', ESQ, ESQ, pagina='/UserUnit 2')
o = objetos('/E cs 1 0 0 sc ' + C); o[2] = '<</Type/Pages/Kids[5 0 R]/Count 1/MediaBox[0 0 200 200]/Rotate 180/Resources<</ColorSpace<</E/DeviceRGB>>>>>>'; o[5] = '<</Type/Pages/Parent 2 0 R/Kids[3 0 R]/Count 1/Rotate 0>>'; o[3] = '<</Type/Page/Parent 5 0 R/Contents 4 0 R>>'; caso('atributos heredados', arma(o), Q(ROJO))
def partes(*p): o = objetos(''); o[3] = o[3].replace('/Contents 4 0 R', '/Contents[' + ' '.join(f'{20 + i} 0 R' for i in range(len(p))) + ']'); o.update({20 + i: flujo('', x) for i, x in enumerate(p)}); return arma(o)
caso('contenido en varios flujos', partes('1 0 0 rg 50 50 100', '100 re', 'f'), Q(ROJO)); caso('un corte entre flujos separa', partes('1 0 0 rg 50 50 100 1', '00 re f 50 50 100 100 re f'), Q(ROJO)); caso('contenido vacío', partes(), '')
tema('fichero'); O = lambda: objetos(Q(ROJO)); BASE = arma(O())
def xref_flujo(o, dentro=(), pred=False):
    """La tabla en un flujo y los objetos de `dentro`, en un flujo de objetos."""
    s = bytearray(b'%PDF-1.7\n'); f = {0: (0, 0, 65535)}; o = dict(o); m = max(o) + 1
    if dentro:
        c, d = b'', b''
        for n in dentro: c += b'%d %d ' % (n, len(d)); d += b(o.pop(n)) + b' '
        o[m] = flujo(f'/Type/ObjStm/N {len(dentro)}/First {len(c)}/Filter/FlateDecode', zlib.compress(c + d)); f.update({n: (2, m, i) for i, n in enumerate(dentro)}); m += 1
    for n in sorted(o): f[n] = (1, len(s), 0); s += b'%d 0 obj\n' % n + b(o[n]) + b'\nendobj\n'
    x = len(s); f[m] = (1, x, 0); t = [struct.pack('>BIH', *f.get(n, (0, 0, 0))) for n in range(m + 1)]; d = b''.join(t)
    if pred: d = png(2, d, 7, 1)
    return bytes(s + b'%d 0 obj\n' % m + flujo(f'/Type/XRef/Size {m + 1}/W[1 4 2]/Root 1 0 R/Filter/FlateDecode' + ('/DecodeParms<</Predictor 12/Columns 7>>' if pred else ''), zlib.compress(d)) + b'\nendobj\nstartxref\n%d\n%%%%EOF' % x)
caso('xref en un flujo', xref_flujo(O()), Q(ROJO)); caso('objetos dentro de un flujo', xref_flujo(O(), (1, 2, 3)), Q(ROJO)); caso('xref en un flujo con predictor', xref_flujo(O(), (1, 2), True), Q(ROJO))
def anade(base, o, borra=()):
    s = bytearray(base + b'\n'); prev = int(base[base.rindex(b'startxref') + 9:].split()[0]); e = b''
    for n in borra: e += b'%d 1\n0000000000 00001 f \n' % n
    for n in o: e += b'%d 1\n%010d 00000 n \n' % (n, len(s)); s += b'%d 0 obj\n' % n + b(o[n]) + b'\nendobj\n'
    x = len(s); return bytes(s + b'xref\n' + e + b'trailer<</Size 9/Root 1 0 R/Prev %d>>\nstartxref\n%d\n%%%%EOF' % (prev, x))
caso('actualización incremental', anade(BASE, {4: flujo('', Q(AZUL))}), Q(AZUL)); caso('dos actualizaciones', anade(anade(BASE, {4: flujo('', Q(AZUL))}), {4: flujo('', Q(VERDE))}), Q(VERDE)); caso('objeto borrado: es nulo', anade(BASE, {}, (4,)), '')
caso('basura delante de %PDF', b'basura\n' * 5 + BASE, Q(ROJO)); caso('sin tabla xref', BASE[:BASE.rindex(b'xref\n0')], Q(ROJO)); caso('startxref equivocado', BASE.replace(b'startxref\n', b'startxref\n9'), Q(ROJO)); caso('finales de línea CR', arma(O()).replace(b'endobj\n', b'endobj\r').replace(b'0 obj\n', b'0 obj\r'), Q(ROJO))
o = O(); o[4] = flujo('', Q(ROJO)).replace(b'/Length %d' % len(Q(ROJO)), b'/Length 7 0 R'); o[7] = str(len(Q(ROJO))); caso('Length indirecto', arma(o), Q(ROJO)); caso('nombres con #', pdf('/A#20b cs 1 0 0 sc ' + C, '/ColorSpace<</A#20b/Device#52GB>>'), Q(ROJO)); o = O(); o[3] = o[3][:-2] + '/Rotate null/CropBox null>>'; caso('un valor nulo es como si no estuviera', arma(o), Q(ROJO)); o = O(); o[4] = flujo('/Filter null', Q(ROJO)); caso('Filter nulo', arma(o), Q(ROJO))
caso('contenido comprimido en cadena', arma({**O(), 4: flujo('/Filter[/ASCII85Decode/LZWDecode]', a85(lzw(b(Q(ROJO)))))}), Q(ROJO)); o = O(); o[1] = '<</Type/Catalog/Pages 2 0 R/Version/1.4>>'; caso('Version en el catálogo', arma(o), Q(ROJO))

# --------------------------------------------------------------------------------------------------------------------------- 7.6 cifrado
tema('cifrado')
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
def aes(k, iv, d, relleno=True):
    if relleno: n = 16 - len(d) % 16; d += bytes([n]) * n
    e = Cipher(algorithms.AES(k), modes.CBC(iv)).encryptor(); return e.update(d) + e.finalize()
def rc4(k, d):
    s = list(range(256)); j = 0; r = bytearray()
    for i in range(256): j = (j + s[i] + k[i % len(k)]) & 255; s[i], s[j] = s[j], s[i]
    i = j = 0
    for c in d: i = (i + 1) & 255; j = (j + s[i]) & 255; s[i], s[j] = s[j], s[i]; r.append(c ^ s[(s[i] + s[j]) & 255])
    return bytes(r)
REL = bytes.fromhex('28BF4E5E4E758A4164004E56FFFA01082E2E00B6D0683E802F0CA9FE6453697A'); IDF = b'0123456789abcdef'; md5 = lambda x: hashlib.md5(x).digest(); IV = bytes(range(16))
def cifrado(modo, claro=True, id_=False):
    v, r, n = {'rc4-40': (1, 2, 5), 'rc4-128': (2, 3, 16), 'cf-rc4': (4, 4, 16), 'aes-128': (4, 4, 16)}[modo]; k = md5(REL)
    if r > 2: 
        for _ in range(50): k = md5(k[:n])
    O_ = rc4(k[:n], REL)
    if r > 2: 
        for i in range(1, 20): O_ = rc4(bytes(c ^ i for c in k[:n]), O_)
    K = md5(REL + O_ + struct.pack('<i', -4) + IDF + (b'\xff' * 4 if r == 4 and not claro else b''))
    if r > 2: 
        for _ in range(50): K = md5(K[:n])
    K = K[:n]; U = rc4(K, REL)
    if r > 2:
        U = rc4(K, md5(REL + IDF))
        for i in range(1, 20): U = rc4(bytes(c ^ i for c in K), U)
        U += bytes(16)
    ko = md5(K + b'\4\0\0\0\0' + (b'sAlT' if modo == 'aes-128' else b''))[:min(n + 5, 16)]; d = b(Q(ROJO)); d = d if id_ else IV + aes(ko, IV, d) if modo == 'aes-128' else rc4(ko, d); f = '' if v < 4 else f'/CF<</StdCF<</CFM/{"AESV2" if modo == "aes-128" else "V2"}/AuthEvent/DocOpen/Length 16>>>>/StmF/{"Identity" if id_ else "StdCF"}/StrF/StdCF'
    o = O(); o[4] = flujo('', d); o[9] = f'<</Filter/Standard/V {v}/R {r}/Length {n * 8}/P -4/O<{O_.hex()}>/U<{U.hex()}>{f}{"" if claro else "/EncryptMetadata false"}>>'; return arma(o, f'/Encrypt 9 0 R/ID[<{IDF.hex()}><{IDF.hex()}>]')
def h6(p, sal, u=b''):
    k = hashlib.sha256(p + sal + u).digest(); i = 0
    while True:
        e = Cipher(algorithms.AES(k[:16]), modes.CBC(k[16:32])).encryptor().update((p + k + u) * 64); k = (hashlib.sha256, hashlib.sha384, hashlib.sha512)[sum(e[:16]) % 3](e).digest(); i += 1
        if i >= 64 and e[-1] <= i - 32: return k[:32]
def aes256(r):
    h = h6 if r == 6 else lambda p, s, u=b'': hashlib.sha256(p + s + u).digest(); K = bytes(range(32)); U = h(b'', b'validaci') + b'validaciclaveclv'; UE = aes(h(b'', b'claveclv'), bytes(16), K, False); O_ = h(b'x', b'validacj', U) + b'validacjclaveclw'; OE = aes(h(b'x', b'claveclw', U), bytes(16), K, False); q = Cipher(algorithms.AES(K), modes.ECB()).encryptor().update(struct.pack('<i', -4) + b'\xff' * 4 + b'Tadb' + bytes(4))
    o = O(); o[4] = flujo('', IV + aes(K, IV, b(Q(ROJO)))); o[9] = f'<</Filter/Standard/V 5/R {r}/Length 256/P -4/O<{O_.hex()}>/U<{U.hex()}>/OE<{OE.hex()}>/UE<{UE.hex()}>/Perms<{q.hex()}>/CF<</StdCF<</CFM/AESV3/AuthEvent/DocOpen/Length 32>>>>/StmF/StdCF/StrF/StdCF>>'; return arma(o, f'/Encrypt 9 0 R/ID[<{IDF.hex()}><{IDF.hex()}>]')
for m in ('rc4-40', 'rc4-128', 'cf-rc4', 'aes-128'): caso(m, cifrado(m), Q(ROJO))
caso('EncryptMetadata false', cifrado('aes-128', claro=False), Q(ROJO)); caso('flujos con Identity', cifrado('aes-128', id_=True), Q(ROJO)); caso('AES-256, revisión 5', aes256(5), Q(ROJO)); caso('AES-256, revisión 6', aes256(6), Q(ROJO))


def dibuja(datos, base):
    open(base + '.pdf', 'wb').write(datos); s = base + '_p1.ppm'
    r = subprocess.run([os.path.abspath(A.legio), base + '.pdf', str(PX), base, '1'], capture_output=True, timeout=60); e = r.stderr.decode('utf8', 'replace'); aviso = next((l for l in e.splitlines() if 'Sanitizer' in l or 'runtime error' in l), '')
    if not os.path.exists(s): return None, aviso or 'no hay dibujo'
    d = open(s, 'rb').read(); w, h = map(int, d.split(None, 4)[1:3]); return np.frombuffer(d[-w * h * 3:], np.uint8).reshape(h, w, 3).astype(float), aviso
def fuera(x, y):
    """Cuánto se sale cada píxel de x de lo que hay en y a un píxel de distancia: un borde corrido un píxel no cuenta."""
    v = np.pad(y, ((1, 1), (1, 1), (0, 0)), 'edge'); v = np.stack([v[i:i + PX, j:j + PX] for i in range(3) for j in range(3)]); return np.maximum(np.maximum(x - v.max(0), v.min(0) - x), 0)
def juzga(k):
    i, (tema_, nombre, a, ig, tol) = k; x, av = dibuja(a, os.path.join(CARPETA, f'{i:03}a')); y, av2 = dibuja(ig, os.path.join(CARPETA, f'{i:03}b'))
    if av or av2: return av or av2
    if x.shape != y.shape: return f'tamaño {x.shape} y no {y.shape}'
    d = np.maximum(fuera(x, y), fuera(y, x)).reshape(PX // 8, 8, PX // 8, 8, 3).mean((1, 3)).max(2); return f'{d.max():.0f} de diferencia en {int((d > tol).sum())} cuadros' if d.max() > tol else ''


CASOS = [c for c in CASOS if A.solo in f'{c[0]}: {c[1]}']; mal = 0
with tempfile.TemporaryDirectory() as t:
    CARPETA = A.guarda or t; os.makedirs(CARPETA, exist_ok=True)
    with cf.ThreadPoolExecutor(4) as ex:
        for i, (c, f) in enumerate(zip(CASOS, ex.map(juzga, enumerate(CASOS)))):
            if f: mal += 1; print(f'MAL  {i:03} {c[0]}: {c[1]} | {f}')
print(f'{len(CASOS)} casos, {mal} mal'); sys.exit(mal > 0)
