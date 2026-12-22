#!/usr/bin/env python3
"""El mismo número escrito de varias formas tiene que dar el mismo dibujo, sin que ninguna salga de sus tablas.

    python3 pruebas/numeros.py [BINARIO]
"""
import os, subprocess, sys, tempfile
AQUI = os.path.dirname(os.path.abspath(__file__)); BIN = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.path.join(AQUI, '../legio'))
C = '0 0 0 rg {} {} {} {} re f'
LLANO = C.format('50', '60', '200', '150')
def peque(n, r): return f'q 0.{"0" * (n - 1)}1 0 0 0.{"0" * (n - 1)}1 0 0 cm 0 0 0 rg 5{"0" * (n + 1)} 6{"0" * (n + 1)} 2{"0" * (n + 2)} 15{"0" * (n + 1)} re f Q'.replace('.', r)
CASOS = {                                          # nombre: (contenido, contenido llano con el mismo dibujo)
    'ceros-delante': (C.format('0' * 40 + '50', '60', '200', '150'), LLANO),
    'ceros-detras': (C.format('50.' + '0' * 60, '60.', '+200', '150.' + '0' * 19), LLANO),
    'nueves': (C.format('49.' + '9' * 50, '60', '200', '150'), LLANO),
    'ceros-y-cifra': (C.format('50.' + '0' * 40 + '7', '60', '200', '150'), LLANO),
    'casi-cero': (C.format('0.' + '0' * 3000 + '1', '-.' + '0' * 30 + '9', '200', '150'), C.format('0', '0', '200', '150')),
    **{f'escala-1e-{n}': (peque(n, '.'), LLANO) for n in (5, 18, 19, 20, 21, 24, 30)}}


def pdf(c):
    c = c.encode(); o = [b'<</Type/Catalog/Pages 2 0 R>>', b'<</Type/Pages/Kids[3 0 R]/Count 1>>', b'<</Type/Page/Parent 2 0 R/MediaBox[0 0 400 400]/Contents 4 0 R>>', b'<</Length %d>>stream\n%s\nendstream' % (len(c), c)]
    s, pos = b'%PDF-1.7\n', []
    for i, x in enumerate(o): pos.append(len(s)); s += b'%d 0 obj\n%s\nendobj\n' % (i + 1, x)
    return s + b'xref\n0 5\n0000000000 65535 f \n' + b''.join(b'%010d 00000 n \n' % p for p in pos) + b'trailer<</Size 5/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % len(s)


mal = 0
with tempfile.TemporaryDirectory() as t:
    def dibuja(c):
        for f in os.listdir(t): os.remove(f'{t}/{f}')
        open(f'{t}/a.pdf', 'wb').write(pdf(c)); q = subprocess.run([BIN, f'{t}/a.pdf', '400', f'{t}/a', '1'], capture_output=True, timeout=120)
        im = [f for f in os.listdir(t) if f != 'a.pdf']
        return (open(f'{t}/{im[0]}', 'rb').read() if im else None), q.returncode, b'runtime error' in q.stderr or b'Sanitizer' in q.stderr
    for n, (a, b) in CASOS.items():
        (x, r, s), (y, _, _) = dibuja(a), dibuja(b); bien = x is not None and x == y and r == 0 and not s; mal += not bien
        print(f'{n:16s} {"bien" if bien else "MAL"}{"  (avisa el sanitizer)" if s else ""}{"  (sin dibujo)" if x is None else ""}')
print(f'{len(CASOS)} números, {mal} mal'); sys.exit(mal > 0)
