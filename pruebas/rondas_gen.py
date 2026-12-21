#!/usr/bin/env python3
"""Compila rondas de Feistel mod p a la forma normal t' = t^2 + b*u + d (lean/Rondas.lean).

Genera rondas al azar (mitad cuadráticas, mitad lineales), las compila, comprueba la igualdad con
enteros exactos y escribe rondas.bin y normal.bin para rondas.c.

  python3 rondas_gen.py [rondas] [primo] [semilla]
"""
import random
import struct
import sys


def inverso(a, p):
    return pow(a % p, p - 2, p)


def lineal(N, w, c, k, p):
    """(x, y) = N*v + w  tras la ronda lineal (x, y) -> (y, x + c*y + k)."""
    return ([N[1], [(N[0][0] + c * N[1][0]) % p, (N[0][1] + c * N[1][1]) % p]],
            [w[1], (w[0] + c * w[1] + k) % p])


def bloques(rondas, p):
    """Prefijo lineal y, después, un bloque por cuadrado con las lineales que lo siguen."""
    i, N, w = 0, [[1, 0], [0, 1]], [0, 0]
    while i < len(rondas) and rondas[i][0]:
        N, w = lineal(N, w, *rondas[i], p)
        i += 1
    ini, bl = (N, w), []
    while i < len(rondas):
        k, N, w = rondas[i][1], [[1, 0], [0, 1]], [0, 0]
        i += 1
        while i < len(rondas) and rondas[i][0]:
            N, w = lineal(N, w, *rondas[i], p)
            i += 1
        bl.append((k, N, w))
    return ini, bl


def compila(ini, bl, p):
    """Coeficientes (b, d) de cada paso. El último bloque de cada tramo no necesita n22 != 0."""
    medio = inverso(2, p)
    al, be, ga, laP, muP, la = 0, 1, 0, 1, 0, 1
    prog = []
    for j, (k, N, w) in enumerate(bl):
        (n11, n12), (n21, n22), (w1, w2) = N[0], N[1], w
        if j == len(bl) - 1:
            C, D, E, F = 1, al, be, (ga + k) % p                         # deja z = x + a^2 + k
        else:
            C, D, E, F = n22, (n21 + n22 * al) % p, n22 * be % p, (n22 * (ga + k) + w2) % p
        la2 = la * la * inverso(C, p) % p
        mu = D * la * medio * inverso(C, p) % p
        if prog:
            prog[-1][1] = (prog[-1][1] + mu) % p                         # el desplazamiento del siguiente
        else:
            entrada = (laP, muP, la, mu)
        b = la2 * E * inverso(laP, p) % p
        prog.append([b, (la2 * F - mu * mu - b * muP) % p])
        if j == len(bl) - 1:
            return ini, entrada, prog, (la, mu, la2, N, w)
        i22 = inverso(n22, p)
        al, be, ga = n12 * i22 % p, (n11 - n12 * n21 * i22) % p, (w1 - n12 * w2 * i22) % p
        laP, muP, la = la, mu, la2


def tramos(rondas, p):
    """Corta donde n22 = 0 mod p (uno de cada p bloques): ahí el paso normal no existe."""
    ini, bl = bloques(rondas, p)
    if not bl:
        raise SystemExit("hace falta al menos una ronda cuadrática")
    sal, act = [], []
    for j, b in enumerate(bl):
        act.append(b)
        if b[1][1][1] == 0 or j == len(bl) - 1:
            sal.append(compila(ini, act, p))
            ini, act = ([[1, 0], [0, 1]], [0, 0]), []
    return sal


def afines(tr, p):
    """Entrada (u, t) y salida (x, y) de un tramo como aplicaciones afines."""
    (N, w), (laP, muP, la, mu), _, (lf, mf, lz, N2, w2) = tr
    ia, iz = inverso(lf, p), inverso(lz, p)
    return [[laP * N[0][0], laP * N[0][1], laP * w[0] + muP], [la * N[1][0], la * N[1][1], la * w[1] + mu],
            [N2[0][0] * ia, N2[0][1] * iz, w2[0] - N2[0][0] * ia * mf],
            [N2[1][0] * ia, N2[1][1] * iz, w2[1] - N2[1][0] * ia * mf]]


def normal(trs, p, x, y):
    for tr in trs:
        A = afines(tr, p)
        u, t = ((f[0] * x + f[1] * y + f[2]) % p for f in A[:2])
        for b, d in tr[2]:
            u, t = t, (t * t + b * u + d) % p
        x, y = ((f[0] * u + f[1] * t + f[2]) % p for f in A[2:])
    return x, y


def directo(rondas, p, x, y):
    for c, k in rondas:
        x, y = y, (x + (c * y if c else y * y) + k) % p
    return x, y


def main():
    n, p, semilla = (int(v) for v in (sys.argv[1:] + ["100000", "4093", "777"][len(sys.argv) - 1:]))
    r = random.Random(semilla)
    rondas = [(r.randrange(2, p) if r.random() < 0.5 else 0, r.randrange(p)) for _ in range(n)]
    trs = tramos(rondas, p)
    mal = sum(normal(trs, p, x, y) != directo(rondas, p, x, y)
              for x, y in ((r.randrange(p), r.randrange(p)) for _ in range(20)))
    print(f"p={p}  {n} rondas -> {sum(len(t[2]) for t in trs)} pasos en {len(trs)} tramos; errores: {mal} de 20")
    cen = lambda v: float((v % p) - p if (v % p) > p // 2 else v % p)
    with open("rondas.bin", "wb") as f:
        f.write(struct.pack("<ii", p, n) + b"".join(struct.pack("<ff", cen(c), cen(k)) for c, k in rondas))
    with open("normal.bin", "wb") as f:
        f.write(struct.pack("<ii", p, len(trs)))
        for tr in trs:
            f.write(struct.pack("<i12f", len(tr[2]), *(cen(v) for fila in afines(tr, p) for v in fila)))
            f.write(b"".join(struct.pack("<ff", cen(b), cen(d)) for b, d in tr[2]))
    raise SystemExit(mal != 0)


if __name__ == "__main__":
    main()
