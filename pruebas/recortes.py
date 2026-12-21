#!/usr/bin/env python3
"""Datos y comparación para recortes.c, con el generador y la respuesta de la arena.

  python3 recortes.py ../../pdf-arena [semilla]             escribe recortes.bin
  python3 recortes.py ../../pdf-arena [semilla] --compara   compara recortes_img.bin con su referencia (un minuto o dos)

Laboratorio: el motor saca los recortes leyendo el PDF.
"""
import sys

import numpy as np


def main():
    arg = [a for a in sys.argv[1:] if a != "--compara"]
    sys.path[:0] = [arg[0], arg[0] + "/medir"]
    import generar as g
    sem = int(arg[1]) if len(arg) > 1 else 777001
    if "--compara" in sys.argv:
        import referencia
        a = referencia.ref_cebolla(semilla=sem).astype(np.float32)
        d = np.abs(a - np.fromfile("recortes_img.bin", np.float32).reshape(a.shape)) * 255
        print(f"frente a la respuesta de la arena: diferencia media {d.mean():.3f} de 255, p99 {np.percentile(d, 99):.2f}")
        return
    prm = g.cebolla_params(sem)
    ox, oy, r, rho, th = g.cebolla_vueltas(prm=prm)
    k, t = np.meshgrid(np.arange(g.CEBOLLA_PASOS), np.arange(g.CEBOLLA_VUELTAS))
    a = th[t] + 2 * np.pi * k / g.CEBOLLA_PASOS
    m = np.stack([ox[t] + rho[t] * np.cos(a), oy[t] + rho[t] * np.sin(a), r[t]], 2).reshape(-1, 3)
    np.concatenate([m, g.cebolla_colores(prm=prm)], 1).astype(np.float32).tofile("recortes.bin")
    print(f"recortes.bin: {len(m)} recortes circulares y el color que se pinta después de cada uno")


if __name__ == "__main__":
    main()
