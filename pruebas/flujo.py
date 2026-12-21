#!/usr/bin/env python3
"""Escribe flujo.z (hasta 64 MB de un flujo zlib) para flujos.c y flujo.txt (hasta 64 MB descomprimidos) para lector.c.

  python3 flujo.py                 un contenido sintético: rectángulos y rayas con coordenadas al azar
  python3 flujo.py fichero.pdf     el flujo Flate más grande de ese PDF

Laboratorio: busca los flujos a pelo, sin leer la tabla xref.
"""
import mmap
import random
import re
import sys
import zlib

TOPE = 64 << 20


def mayor(ruta, tope=None):
    """Los bytes del flujo zlib más grande del PDF (como mucho, `tope`)."""
    with open(ruta, "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as d:
        ini, largo, p = 0, 0, 0
        while (m := re.compile(rb"stream\r?\n").search(d, p)):
            fin = d.find(b"endstream", m.end())
            if fin < 0:
                break
            if d[m.end():m.end() + 1] in (b"\x78", b"\x68", b"\x58") and fin - m.end() > largo:
                ini, largo = m.end(), fin - m.end()
            p = fin + 9
        return d[ini:ini + min(largo, tope or largo)]


def sintetico():
    r = random.Random(1)
    sal = []
    for _ in range(400000):
        x, y = r.uniform(0, 14400), r.uniform(0, 14400)
        if r.random() < .5:
            sal.append(f"{x:.3f} {y:.3f} {r.uniform(1, 40):.3f} {r.uniform(1, 40):.3f} re\n")
        else:
            sal.append(f"{x:.2f} {y:.2f} m {x + r.uniform(-9, 9):.2f} {y + r.uniform(-9, 9):.2f} l S\n")
    return zlib.compress("".join(sal).encode(), 6)


def main():
    z = mayor(sys.argv[1], TOPE) if len(sys.argv) > 1 else sintetico()
    t = zlib.decompressobj().decompress(z, TOPE)
    with open("flujo.z", "wb") as f:
        f.write(z)
    with open("flujo.txt", "wb") as f:
        f.write(t)
    print(f"flujo.z: {len(z) / 1e6:.1f} MB; flujo.txt: {len(t) / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
