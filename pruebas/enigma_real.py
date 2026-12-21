#!/usr/bin/env python3
"""Aplica la forma normal (lean/Rondas.lean) a la función PostScript de un PDF de verdad.

  python3 enigma_real.py singularidad_enigma.pdf

Laboratorio, no código del motor. No reconoce ninguna plantilla: ejecuta la función en simbólico (polinomios sobre
los valores anteriores), y de cada `mod` saca su definición. Si todas son x + (y^2 | c*y) + k (mod p) con los dos
valores anteriores, compila; si no, lo dice y ahí acaba: en el motor, eso es volver al camino normal.
"""
import random
import re
import sys
import zlib

import flujo
import rondas_gen as G


def suma(p, q, s=1):
    r = dict(p)
    for m, c in q.items():
        r[m] = r.get(m, 0) + s * c
        if r[m] == 0:
            del r[m]
    return r


def producto(p, q):
    r = {}
    for m, c in p.items():
        for n, d in q.items():
            k = tuple(sorted(m + n))
            r[k] = r.get(k, 0) + c * d
    return {m: c for m, c in r.items() if c}


def ejecuta(texto):
    """Definiciones [(p, polinomio)] de cada `mod`, hasta la primera división (el color)."""
    toks = re.sub(r"%[^\n]*", "", texto).replace("{", " ").replace("}", " ").split()
    pila, defs = [{("X",): 1}, {("Y",): 1}], []
    n = lambda: pila.pop().get((), 0)
    for t in toks:
        if re.fullmatch(r"[-+]?(\d+\.?\d*|\.\d+)", t):
            v = float(t)
            if v != int(v):
                raise ValueError(f"constante no entera antes del color: {t}")
            pila.append({(): int(v)} if v else {})
        elif t in ("cvi", "truncate", "floor"):
            pass
        elif t == "dup":
            pila.append(pila[-1])
        elif t == "exch":
            pila[-1], pila[-2] = pila[-2], pila[-1]
        elif t == "pop":
            pila.pop()
        elif t in ("add", "sub"):
            b, a = pila.pop(), pila.pop()
            pila.append(suma(a, b, 1 if t == "add" else -1))
        elif t == "mul":
            b, a = pila.pop(), pila.pop()
            pila.append(producto(a, b))
        elif t == "neg":
            pila.append({m: -c for m, c in pila.pop().items()})
        elif t == "index":
            pila.append(pila[-1 - n()])
        elif t == "copy":
            k = n()
            pila += pila[-k:]
        elif t == "roll":
            j, k = n(), n()
            s, j = pila[-k:], j % k
            pila[-k:] = s[-j:] + s[:-j] if j else s
        elif t == "mod":
            p = pila.pop()
            if set(p) != {()}:
                raise ValueError("módulo que no es constante")
            defs.append((p[()], pila.pop()))
            pila.append({(len(defs) - 1,): 1})
        elif t == "div":
            return len(toks), defs
        else:
            raise ValueError(f"operador fuera del patrón: {t}")
    return len(toks), defs


def rondas(defs):
    """[(c, k)] con c = 0 si es cuadrática; ValueError si alguna definición no encaja."""
    ps = {p for p, _ in defs}
    if len(ps) != 1:
        raise ValueError("más de un módulo")
    p, sal, ent = ps.pop(), [], None
    for i, (_, a) in enumerate(defs):
        if min(a.values()) < 0:                                 # `mod` conserva el signo del dividendo: tiene que ser >= 0
            raise ValueError(f"la ronda {i} puede dividir un negativo")
        cuad = [m for m in a if len(m) == 2]
        lin = {m[0]: c for m, c in a.items() if len(m) == 1}
        k = a.get((), 0) % p
        if len(cuad) == 1 and cuad[0][0] == cuad[0][1] and a[cuad[0]] == 1 and list(lin.values()) == [1]:
            x, y, c = next(iter(lin)), cuad[0][0], 0
        elif not cuad and len(lin) == 2 and 1 in lin.values():
            y = i - 1 if i - 1 in lin else next(v for v in lin if lin[v] != 1)
            x = next(v for v in lin if v != y)
            c = lin[y] % p
            if lin[x] != 1 or not c:
                raise ValueError(f"ronda {i} fuera del patrón")
        else:
            raise ValueError(f"ronda {i} fuera del patrón")
        if i == 0:
            ent = (x, y)
        elif (x, y) != ((ent[1] if i == 1 else i - 2), i - 1):
            raise ValueError(f"la ronda {i} no usa los dos valores anteriores")
        sal.append((c, k))
    return p, ent, sal


def main():
    n, defs = ejecuta(zlib.decompress(flujo.mayor(sys.argv[1])).decode("latin-1"))
    p, ent, r = rondas(defs)
    trs = G.tramos(r, p)
    print(f"{n} operadores -> {len(r)} rondas mod {p} ({sum(c == 0 for c, _ in r)} cuadráticas)"
          f" -> {sum(len(t[2]) for t in trs)} pasos en {len(trs)} tramos")
    az, mal = random.Random(1), 0
    for _ in range(10):
        v = {"X": az.randrange(1000), "Y": az.randrange(1000)}
        x, y = v[ent[0]], v[ent[1]]
        for i, (q, a) in enumerate(defs):                       # la función tal cual, con enteros exactos
            z = 0
            for m, c in a.items():
                for w in m:
                    c *= v[w]
                z += c
            v[i] = z % q
        mal += G.normal(trs, p, x, y) != (v[len(defs) - 2], v[len(defs) - 1])
    print(f"puntos distintos: {mal} de 10")
    raise SystemExit(mal != 0)


if __name__ == "__main__":
    main()
