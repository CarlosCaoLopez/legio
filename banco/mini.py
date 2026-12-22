#!/usr/bin/env python3
"""Versiones pequeñas de los casos de la arena: el dibujo de una semilla, escrito con otra.

  banco/mini.py CARPETA --dibujo 777001 --escritura 1 [caso ...]

La escritura cambia nombres, formas de escribir los números, orden de lo que no se pisa... y no lo que hay que ver.
"""
import argparse
import contextlib
import io
import os
import random
import sys

RAIZ = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
sys.path.insert(0, os.path.join(RAIZ, '.trabajo', 'arena'))
import generar as g  # noqa: E402

CASOS = {
    'fractal': lambda f, p: g.gen_fractal(f, 5, 60, p), 'babel': lambda f, p: g.gen_babel(f, 6, pluma=p),
    'oraculo': lambda f, p: g.gen_oraculo(f, 300, pluma=p), 'firmamento': lambda f, p: g.gen_firmamento(f, 700, pluma=p),
    'enigma': lambda f, p: g.gen_enigma(f, 400, pluma=p), 'guiones': lambda f, p: g.gen_guiones(f, 120, pluma=p),
    'ovillo': lambda f, p: g.gen_ovillo(f, 90000, pluma=p), 'cebolla': lambda f, p: g.gen_cebolla(f, 1, pluma=p),
    'pergamino': lambda f, p: g.gen_pergamino(f, 6, pluma=p), 'helipuerto': lambda f, p: g.gen_helipuerto(f, 400, pluma=p),
    'abismo': lambda f, p: g.gen_abismo(f, 4, 12, pluma=p), 'malla': lambda f, p: g.gen_malla(f, 80, pluma=p),
    'infinito': lambda f, p: g.gen_infinito(f, 1500, True, 2, 50, pluma=p), 'gigapixel': lambda f, p: g.gen_gigapixel(f, 1700, pluma=p),
}


def pluma(dibujo, escritura, caso):
    p = g.Pluma(escritura, caso)   # nombres y azar, los de la escritura
    p.semilla = dibujo             # lo que se ve, lo del dibujo
    p.r = random.Random(f'{dibujo}/{escritura}:{caso}')
    return p


def escribe(carpeta, dibujo, escritura, casos=None):
    os.makedirs(carpeta, exist_ok=True)
    for c in casos or CASOS:
        with contextlib.redirect_stdout(io.StringIO()):
            CASOS[c](os.path.join(carpeta, f'{c}.pdf'), pluma(dibujo, escritura, c))


if __name__ == '__main__':
    a = argparse.ArgumentParser()
    a.add_argument('carpeta')
    a.add_argument('--dibujo', type=int, default=777001)
    a.add_argument('--escritura', type=int, default=1)
    a.add_argument('casos', nargs='*')
    a = a.parse_args()
    escribe(a.carpeta, a.dibujo, a.escritura, a.casos)
