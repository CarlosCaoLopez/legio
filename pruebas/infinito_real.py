#!/usr/bin/env python3
"""Comprueba en un PDF de verdad la condición de lean/Cadena.lean: ir a una página sin bajar por el árbol.

  python3 infinito_real.py singularidad_infinito.pdf

Laboratorio, no código del motor: busca los object streams a pelo, sin leer la tabla xref.
"""
import re
import sys
import zlib


def nodos(d):
    """{objeto: (primer hijo, segundo hijo o None, /Count)} de cada nodo /Pages que esté en un object stream."""
    sal = {}
    kids, count = re.compile(rb"/Kids\s*\[\s*(\d+)\s+0\s+R\s*(?:(\d+)\s+0\s+R\s*)?\]"), re.compile(rb"/Count\s+(\d+)")
    for m in re.finditer(rb"<<((?:(?!>>).){0,300}?/ObjStm(?:(?!>>).){0,300}?)>>\s*stream\r?\n", d, re.S):
        n, primero, largo = (int(re.search(rb"/" + k + rb"\s+(\d+)", m.group(1)).group(1)) for k in (b"N", b"First", b"Length"))
        x = zlib.decompress(d[m.end():m.end() + largo])
        cab = list(map(int, x[:primero].split()))
        pos = cab[1::2] + [len(x) - primero]
        for i in range(n):
            o = x[primero + pos[i]:primero + pos[i + 1]]
            k = kids.search(o)
            if k:
                sal[cab[2 * i]] = (int(k.group(1)), int(k.group(2)) if k.group(2) else None, int(count.search(o).group(1)))
    return sal


def main():
    t = nodos(open(sys.argv[1], "rb").read())
    # Lo que se comprueba en cada nodo, sin orden (en paralelo): su /Count es el de su hijo más 1, y no se repite.
    # El hijo que es un nodo puede ser el primero o el segundo.
    hijo = {i: next((h for h in (a, b) if h in t), None) for i, (a, b, _) in t.items()}
    mal = sum(c != (t[hijo[i]][2] + 1 if hijo[i] is not None else 1) for i, (_, _, c) in t.items())
    tabla = {c: i for i, (_, _, c) in t.items()}
    print(f"{len(t)} nodos; fallan la comprobación local: {mal}; /Count repetidos: {len(t) - len(tabla)}")
    total = max(tabla)
    i, nivel, distintos = tabla[total], 0, 0
    while i is not None:                                        # la bajada en serie, para comparar
        distintos += tabla[total - nivel] != i
        i, nivel = hijo[i], nivel + 1
    print(f"{nivel} niveles bajando en serie; distintos del acceso directo: {distintos}")
    raise SystemExit(bool(mal or distintos or len(t) != len(tabla) or nivel != len(t)))


if __name__ == "__main__":
    main()
