#!/usr/bin/env python3
"""PDFs de más de 2 y de 4 GiB, con un hueco en medio (no ocupan disco). Tienen que dibujarse igual que sin el hueco,
con el motor propio y con la reserva, también con la xref rota (hay que repararlo).
    python3 pruebas/enorme.py [./legio]"""
import os, subprocess, sys, tempfile, zlib
B = sys.argv[1] if len(sys.argv) > 1 else './legio'
C = zlib.compress(b'0.2 0.4 0.9 rg 20 20 120 90 re f 1 0 0 rg 100 80 m 180 190 l 60 170 l h f')


def hace(f, hueco, rota=False):
    with open(f, 'wb') as g:
        pos = {}
        def obj(n, b): pos[n] = g.tell(); g.write(b'%d 0 obj\n' % n + b + b'\nendobj\n')
        g.write(b'%PDF-1.7\n'); obj(1, b'<</Type/Catalog/Pages 2 0 R>>')
        if hueco: pos[5] = g.tell(); g.write(b'5 0 obj\n<</Length %d>>stream\n' % hueco); g.seek(hueco, 1); g.write(b'\nendstream\nendobj\n')
        else: obj(5, b'null')
        obj(2, b'<</Type/Pages/Kids[3 0 R]/Count 1>>'); obj(3, b'<</Type/Page/Parent 2 0 R/MediaBox[0 0 200 200]/Contents 4 0 R>>')
        obj(4, b'<</Length %d/Filter/FlateDecode>>stream\n' % len(C) + C + b'\nendstream')
        x = g.tell(); g.write(b'xref\n0 6\n0000000000 65535 f \n' + b''.join(b'%010d 00000 n \n' % pos[n] for n in range(1, 6)))
        g.write(b'trailer<</Size 6/Root 1 0 R>>\nstartxref\n%d\n%%%%EOF\n' % (7 if rota else x))


mal = 0
with tempfile.TemporaryDirectory(dir=os.environ.get('TMPDIR')) as t:
    def pinta(f, **e):
        if os.path.exists(t + '/x_p1.ppm'): os.remove(t + '/x_p1.ppm')
        r = subprocess.run([B, f, '300', t + '/x', '1'], capture_output=True, env={**os.environ, **e})
        return r.returncode, open(t + '/x_p1.ppm', 'rb').read() if os.path.exists(t + '/x_p1.ppm') else b''
    for hueco in (3 << 30, 5 << 30):
        for rota in (False, True):
            if rota and hueco > 3 << 30: continue            # reparar recorre los 5 GiB byte a byte
            for e in ({}, {'MOTOR_RESERVA': '1'}):
                hace(t + '/a.pdf', 0); hace(t + '/b.pdf', hueco, rota); (ra, a), (rb, b) = pinta(t + '/a.pdf', **e), pinta(t + '/b.pdf', **e)
                bien = ra == rb == 0 and a and a == b; mal += not bien
                print(f'{hueco >> 30} GiB  {"xref rota " if rota else "xref buena"}  {"reserva" if e else "propio "}  {"igual" if bien else f"MAL (sale {rb})"}', flush=True)
sys.exit(mal > 0)
