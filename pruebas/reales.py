#!/usr/bin/env python3
"""PDFs mínimos con lo que se encuentra en ficheros de verdad: estructura estropeada, imágenes rotas y fuentes que faltan.

    python3 pruebas/reales.py [./legio]

De cada uno se sabe qué color tiene que haber en cada sitio. Con ./legio-asan, además, no puede haber avisos.
"""
import io, os, struct, subprocess, sys, tempfile, zlib
import numpy as np
from PIL import Image

LEGIO = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '../legio'))
LADO = 400; BLANCO = (255, 255, 255); NEGRO = (0, 0, 0); ROJO = (255, 0, 0); AZUL = (0, 0, 255)


def flujo(dic, datos, largo=None): return b'<<%s/Length %d>>stream\n' % (dic.encode(), len(datos) if largo is None else largo) + datos + b'\nendstream'
def arma(o, solo=None):
    """solo: los objetos que salen en la tabla (todos, si no se dice)."""
    s = bytearray(b'%PDF-1.7\n'); pos = {}
    for n in sorted(o): pos[n] = len(s); s += b'%d 0 obj\n' % n + o[n] + b'\nendobj\n'
    x = len(s); m = max(o) + 1; s += b'xref\n0 %d\n0000000000 65535 f \n' % m
    for n in range(1, m): s += b'%010d 00000 n \n' % pos[n] if n in pos and n in (solo or pos) else b'0000000000 00000 f \n'
    return bytes(s + b'trailer<</Size %d/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % (m, x))
def pdf(contenido, recursos='', objetos=None, solo=None):
    o = {1: b'<</Type/Catalog/Pages 2 0 R>>', 2: b'<</Type/Pages/Kids[3 0 R]/Count 1>>',
         3: f'<</Type/Page/Parent 2 0 R/MediaBox[0 0 {LADO} {LADO}]/Resources<<{recursos}>>/Contents 4 0 R>>'.encode(), 4: flujo('', contenido.encode())}
    o.update(objetos or {}); return arma(o, solo)


def tabla(cajas, letras):
    """Un TrueType en el que cada glifo es una caja (x0, y0, x1, y1) en milésimas; letras: {código: glifo}."""
    glifos = [b''] + [struct.pack('>hhhhhHH4B', 1, *c, 3, 0, 1, 1, 1, 1) + struct.pack('>4h', c[0], 0, c[2] - c[0], 0) + struct.pack('>4h', c[1], c[3] - c[1], 0, c[1] - c[3]) for c in cajas]
    glifos = [g + b'\0' * (-len(g) % 4) for g in glifos]; n = len(glifos); loca = [0]
    for g in glifos: loca.append(loca[-1] + len(g))
    cods = sorted(letras); k = len(cods) + 1
    sub = struct.pack('>HHHHHHH', 4, 16 + 8 * k, 0, 2 * k, 2, 0, 2 * k - 2) + struct.pack(f'>{k}H', *cods, 65535) + b'\0\0' + struct.pack(f'>{k}H', *cods, 65535)
    sub += struct.pack(f'>{k}H', *[(letras[c] - c) & 65535 for c in cods], 1) + struct.pack(f'>{k}H', *[0] * k)
    t = {b'cmap': struct.pack('>HHHHI', 0, 1, 3, 1, 12) + sub, b'glyf': b''.join(glifos), b'loca': struct.pack(f'>{n + 1}I', *loca),
         b'head': struct.pack('>IIIIHHQQhhhhHHhhh', 65536, 65536, 0, 0x5F0F3CF5, 0, 1000, 0, 0, 0, 0, 1000, 1000, 0, 8, 2, 1, 0),
         b'hhea': struct.pack('>IhhhHhhhhhh4hhH', 65536, 800, -200, 0, 1000, 0, 0, 1000, 1, 0, 0, 0, 0, 0, 0, 0, n),
         b'hmtx': struct.pack('>Hh', 1000, 0) * n, b'maxp': struct.pack('>IHHHHHHHHHHHHHH', 65536, n, 4, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0)}
    s = struct.pack('>IHHHH', 65536, len(t), 64, 2, 48); pos = 12 + 16 * len(t); d = b''
    for e in sorted(t): s += struct.pack('>4sIII', e, 0, pos + len(d), len(t[e])); d += t[e] + b'\0' * (-len(t[e]) % 4)
    return s + d


def jbig2(refs):
    """Página de 64x64 toda negra: una región MMR cuya cabecera nombra `refs` segmentos."""
    bits = '001' + '00110101' + '0000001111' + '0000110111' + '11' * 63 + '000000000001' * 2; bits += '0' * (-len(bits) % 8)
    region = struct.pack('>IIIIB', 64, 64, 0, 0, 0) + b'\1' + int(bits, 2).to_bytes(len(bits) // 8, 'big')
    cuenta = bytes([refs << 5]) if refs < 5 else struct.pack('>I', 0xE0000000 | refs) + b'\0' * ((refs + 8) // 8)
    return struct.pack('>IBBBI', 0, 48, 0, 1, 19) + struct.pack('>IIIIBH', 64, 64, 0, 0, 0, 0) + struct.pack('>IB', 1, 38) + cuenta + b'\0' * refs + struct.pack('>BI', 1, len(region)) + region


CASOS = []
def caso(nombre, datos, *puntos, **k): CASOS.append((nombre, datos, puntos, k))   # puntos: (x, y, color), en puntos de PDF
CUADRO = '1 0 0 rg 100 100 200 200 re f '; DENTRO, FUERA = (200, 200), (30, 30)

# Estructura
hoja = f'<</Type/Page/MediaBox[0 0 {LADO} {LADO}]/Contents 4 0 R>>'.encode()
caso('la raíz del árbol es la página', arma({1: b'<</Type/Catalog/Pages 3 0 R>>', 3: hoja, 4: flujo('', CUADRO.encode())}), (*DENTRO, ROJO), (*FUERA, BLANCO))
caso('la tabla no lleva al árbol de páginas', pdf(CUADRO, solo=(1,)), (*DENTRO, ROJO), (*FUERA, BLANCO))
IM = '/XObject<</I 10 0 R>>'; PON = 'q 200 0 0 200 100 100 cm /I Do Q'
lisa = zlib.compress(bytes([255, 0, 0]) * (300 * 300), 9); dic = '/Type/XObject/Subtype/Image/Width 300/Height 300/BitsPerComponent 8/ColorSpace/DeviceRGB'
for n in (len(lisa), 0, 5):
    caso(f'imagen con /Length {"bueno" if n > 5 else n}', pdf(PON, IM, {10: flujo(dic + '/Filter/FlateDecode', lisa, n)}), *((x, y, ROJO) for x in (110, 290) for y in (110, 200, 290)), (*FUERA, BLANCO))
    caso(f'imagen que dibuja la reserva, con /Length {"bueno" if n > 5 else n}', pdf('BT 3 Tr ET ' + PON + ' 0 0 0 0 k 0 0 5 5 re f', IM, {10: flujo(dic + '/Filter/FlateDecode', lisa, n)}), *((x, y, ROJO) for x in (110, 290) for y in (110, 200, 290)), (*FUERA, BLANCO))

# un JPEG dentro de un Flate: lo último que se lee, unos pocos bytes, da mucho más de lo que cabe en un paso
f = io.BytesIO(); Image.new('RGB', (3000, 3000), ROJO).save(f, 'JPEG'); doble = zlib.compress(f.getvalue(), 9)
for n in (len(doble), 0, 5): caso(f'JPEG en Flate con /Length {"bueno" if n > 5 else n}', pdf(PON, IM, {10: flujo('/Type/XObject/Subtype/Image/Width 3000/Height 3000/BitsPerComponent 8/ColorSpace/DeviceRGB/Filter[/FlateDecode/DCTDecode]', doble, n)}),
                                  *((x, y, (254, 0, 0)) for x in (110, 290) for y in (110, 200, 290)), (*FUERA, BLANCO))

# Imágenes
for r in (0, 4, 5, 7, 8, 15, 16): caso(f'JBIG2: cabecera con {r} referencias', pdf(PON, IM, {10: flujo('/Type/XObject/Subtype/Image/Width 64/Height 64/BitsPerComponent 1/ColorSpace/DeviceGray/Filter/JBIG2Decode', jbig2(r))}), (*DENTRO, NEGRO), (*FUERA, BLANCO))
caso('un JPEG que no lo es no pinta', pdf(CUADRO + PON.replace('200 0 0 200', '100 0 0 100'), IM, {10: flujo('/Type/XObject/Subtype/Image/Width 50/Height 50/BitsPerComponent 8/ColorSpace/DeviceRGB/Filter/DCTDecode', b'1234')}), (150, 150, ROJO), (250, 250, ROJO))

# Sombreados
def eje(domi, size): return {10: b'<</ShadingType 2/ColorSpace/DeviceRGB/Coords[0 0 400 0]/Domain[0 1]/Function 11 0 R/Extend[true true]>>',
                             11: flujo(f'/FunctionType 0/Domain[{domi}]/Range[0 1 0 1 0 1]/Size[{size}]/BitsPerSample 8', bytes([255, 0, 0]) * 4)}
caso('sombreado', pdf('/S sh', '/Shading<</S 10 0 R>>', eje('0 1', '2')), (*DENTRO, ROJO))
caso('sombreado con una función de dos entradas: no pinta', pdf('/S sh 0 0 1 rg 0 0 100 100 re f', '/Shading<</S 10 0 R>>', eje('0 1 0 1', '2 2')), (*DENTRO, BLANCO), (*FUERA, AZUL))

# Lo que un formulario deja a medias acaba con él
def forma(c): return {10: flujo('/Type/XObject/Subtype/Form/BBox[0 0 400 400]', c.encode())}
for nombre, resto in (('W sin pintar', '0 0 5 5 re f W'), ('trazado sin pintar', '300 300 80 80 re')):
    for otro in ('', 'BT 3 Tr ET 0 0 0 0 k 390 0 5 5 re f '):
        caso(f'formulario con un {nombre}{", en la reserva" if otro else ""}', pdf(otro + '/F Do 1 0 0 rg 100 100 50 50 re f 0 0 1 rg 200 200 50 50 re f', '/XObject<</F 10 0 R>>', forma(resto)), (125, 125, ROJO), (225, 225, AZUL), (340, 340, BLANCO))

# Máscara de transparencia con función: también vale fuera de su grupo, y para todo lo que se pinte con ella
def masca(c0, c1): return {10: b'<</SMask<</S/Alpha/G 11 0 R/TR 12 0 R>>>>', 11: flujo('/Type/XObject/Subtype/Form/BBox[100 100 200 200]/Group<</S/Transparency/CS/DeviceGray>>', b'0 g 100 100 100 100 re f'),
                           12: f'<</FunctionType 2/Domain[0 1]/N 1/C0[{c0}]/C1[{c1}]>>'.encode()}
DOS = '/G gs 0 0 1 rg 0 0 400 250 re f 1 0 0 rg 0 250 400 150 re f'
caso('máscara de alfa sin función que la cambie', pdf(DOS, '/ExtGState<</G 10 0 R>>', masca(0, 1)), (150, 150, AZUL), (*FUERA, BLANCO), (150, 350, BLANCO))
caso('máscara de alfa con 0,5 fuera', pdf(DOS, '/ExtGState<</G 10 0 R>>', masca(.5, 1)), (150, 150, AZUL), (*FUERA, (127, 127, 255)), (150, 350, (255, 127, 127)))
caso('máscara de alfa al revés', pdf(DOS, '/ExtGState<</G 10 0 R>>', masca(1, 0)), (150, 150, BLANCO), (*FUERA, AZUL), (150, 350, ROJO))

# Fuentes. Glifo 1: caja baja; glifo 2: caja alta, y sin letra
TTF = tabla([(0, 0, 1000, 300), (0, 0, 1000, 900)], {65: 1}); TEXTO = 'BT /F 200 Tf 100 100 Td (A) Tj ET'; BAJA, ALTA = (200, 130), (200, 250)
def desc(n, fich=''): return f'<</Type/FontDescriptor/FontName/{n}/Flags 32/Ascent 900/Descent 0/CapHeight 900/ItalicAngle 0/StemV 80/FontBBox[0 0 1000 900]{fich}>>'.encode()
def simple(n, enc='/WinAnsiEncoding', f=None): return {10: f'<</Type/Font/Subtype/TrueType/BaseFont/{n}/FirstChar 65/LastChar 65/Widths[1000]/Encoding {enc}/FontDescriptor 11 0 R>>'.encode(),
                                                     11: desc(n, '/FontFile2 12 0 R' if f is not None else ''), **({12: flujo('', f)} if f is not None else {})}
FU = '/Font<</F 10 0 R>>'
caso('TrueType incrustada', pdf(TEXTO, FU, simple('Caja', f=TTF)), (*BAJA, NEGRO), (*ALTA, BLANCO))
for g in ('g2', 'gid2', 'glyph2'): caso(f'glifo por su número: /{g}', pdf(TEXTO, FU, simple('Caja', f'<</BaseEncoding/WinAnsiEncoding/Differences[65/{g}]>>', TTF)), (*BAJA, NEGRO), (*ALTA, NEGRO))
for g in ('g3', 'g99999999999', 'g', 'g2x'): caso(f'un nombre que no es de ningún glifo: /{g}', pdf(TEXTO, FU, simple('Caja', f'<</BaseEncoding/WinAnsiEncoding/Differences[65/{g}]>>', TTF)), (*ALTA, BLANCO))
# las del sistema: por la familia y el estilo. En la carpeta de la prueba solo está "Caja Alta Bold", con la A en el glifo 2
for n, hay in (('CajaAlta-Bold', 1), ('ABCDEF+CajaAlta,Bold', 1), ('CajaAltaPS-BoldMT', 1), ('CajaAlta#20Bold', 1)): caso(f'fuente del sistema: {n}', pdf(TEXTO, FU, simple(n)), (110, 270, NEGRO), (290, 270, NEGRO))
for n in ('CajaAlta', 'CajaAlta-BoldItalic', 'Otra-Bold', '-', ',', 'X' * 400): caso(f'no es la del sistema: {n[:20]}', pdf(TEXTO, FU, simple(n)), (110, 270, BLANCO), (290, 270, BLANCO))
caso('incrustada rota: la del sistema', pdf(TEXTO, FU, simple('CajaAlta-Bold', f=TTF[:150])), (110, 270, NEGRO), (290, 270, NEGRO))
# sin incrustar y sin nada en el sistema: Times es Times aunque el descriptor no diga que tiene remates. La I de Times-Bold los tiene; la de Helvetica, no
mapa = b'/CIDInit/ProcSet findresource begin 12 dict begin begincmap/CMapName/U def/CMapType 2 def 1 begincodespacerange<0000><FFFF>endcodespacerange 1 beginbfchar<0001><0049>endbfchar endcmap end end'
def cid(n): return {10: f'<</Type/Font/Subtype/Type0/BaseFont/{n}/Encoding/Identity-H/DescendantFonts[13 0 R]/ToUnicode 14 0 R>>'.encode(), 11: desc(n),
                    13: f'<</Type/Font/Subtype/CIDFontType2/BaseFont/{n}/CIDSystemInfo<</Registry(Adobe)/Ordering(Identity)/Supplement 0>>/DW 389/FontDescriptor 11 0 R>>'.encode(), 14: flujo('', mapa)}
I = 'BT /F 400 Tf 100 50 Td <0001> Tj ET'
caso('CID sin incrustar: TimesNewRoman,Bold', pdf(I, FU, cid('TimesNewRoman,Bold')), (178, 180, NEGRO), (118, 56, NEGRO), (118, 180, BLANCO))


def dibuja(datos, carpeta):
    p = os.path.join(carpeta, 'x.pdf'); open(p, 'wb').write(datos); s = os.path.join(carpeta, 'x_p1.ppm')
    if os.path.exists(s): os.remove(s)
    r = subprocess.run([LEGIO, p, str(LADO), os.path.join(carpeta, 'x'), '1'], capture_output=True, timeout=120, env=dict(os.environ, MOTOR_FUENTES=os.path.join(carpeta, 'fuentes')))
    e = r.stderr.decode('utf8', 'replace'); aviso = next((l for l in e.splitlines() if 'Sanitizer' in l or 'runtime error' in l), '')
    if not os.path.exists(s): return None, aviso or r.stdout.decode('utf8', 'replace').splitlines()[-1]
    return np.frombuffer(open(s, 'rb').read()[-LADO * LADO * 3:], np.uint8).reshape(LADO, LADO, 3).astype(int), aviso


mal = 0
with tempfile.TemporaryDirectory() as t:
    os.mkdir(os.path.join(t, 'fuentes')); open(os.path.join(t, 'fuentes', 'Caja Alta Bold.ttf'), 'wb').write(tabla([(0, 0, 1000, 300), (0, 0, 1000, 900)], {65: 2}))
    for nombre, datos, puntos, k in CASOS:
        a, dice = dibuja(datos, t); falla = [dice] if dice or a is None else []
        for x, y, c in puntos if a is not None else ():
            v = a[LADO - 1 - y, x]
            if abs(v - np.array(c)).max() > 3: falla.append(f'({x},{y}) es {tuple(int(q) for q in v)} y no {c}')
        if falla: mal += 1; print('MAL ', nombre, '|', '; '.join(falla)[:200])
print(f'{len(CASOS)} casos, {mal} mal'); sys.exit(mal > 0)
