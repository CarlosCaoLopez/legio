#!/usr/bin/env python3
"""Fase 7: cada ruta apagada, de una en una, a tamaño real. Cuánto cambia el dibujo y cuánto se aleja de la respuesta de la arena.
    python3 banco/una_a_una.py [--tope 120]      segundos por dibujo; sin alguna ruta, varios no acaban"""
import argparse, json, os, re, subprocess, sys, tempfile
AQUI = os.path.abspath(os.path.join(os.path.dirname(__file__), '..'))
p = argparse.ArgumentParser(); p.add_argument('--tope', type=int, default=120); a = p.parse_args()
R = open(AQUI + '/motor/pagina.c').read(); RUTAS = re.findall(r'\{"(\w+)", R_', R)
os.chdir(AQUI + '/.trabajo/arena'); sys.path.insert(0, 'medir')
import arena, numpy as np  # noqa: E402
CASOS = {'puntos': [('helipuerto', 1)], 'rondas': [('enigma', 1)], 'recortes': [('cebolla', 1)], 'cadena': [('infinito', 1), ('infinito', 982335)], 'agujas': [('ovillo', 1)],
         'bucle': [('oraculo', 1), ('firmamento', 1)], 'texturas': [('fractal', 1), ('infinito', 1), ('pergamino', 1)], 'trozos': [('abismo', 1), ('helipuerto', 1)]}
assert set(CASOS) == set(RUTAS), (set(CASOS) ^ set(RUTAS))
with tempfile.TemporaryDirectory(dir=AQUI + '/.trabajo') as t:
    def dibuja(pdf, n, sin):
        f = f'{t}/x_p{n}.ppm'
        if os.path.exists(f): os.remove(f)
        try: r = subprocess.run([AQUI + '/legio', f'out/singularidad_{pdf}.pdf', '1000', t + '/x', str(n)], capture_output=True, text=True, timeout=a.tope, env={**os.environ, 'MOTOR_SIN': sin, 'MOTOR_CRONICA': '1'})
        except subprocess.TimeoutExpired: return None, None, None, f'no acaba en {a.tope} s'
        if not os.path.exists(f): return None, None, None, 'sin dibujo'
        s = sum(json.loads(l).get('s', 0) for l in r.stdout.splitlines() if l.startswith('{'))
        return arena.leer_ppm(f).astype(int), arena.diferencia(f, pdf, n, arena.semilla_de(pdf)), s, 'reserva' if 'a la reserva' in r.stderr else ''
    print(f'{"ruta":10}{"caso":22}{"con ruta":>10}{"sin ella":>10}{"entre sí":>10}{"s con":>8}{"s sin":>8}')
    for ruta in RUTAS:
        for pdf, n in CASOS[ruta]:
            x, dx, sx, _ = dibuja(pdf, n, ''); y, dy, sy, q = dibuja(pdf, n, ruta); v = lambda z: '-' if z is None else f'{z:.3f}'
            print(f'{ruta:10}{pdf + " p" + str(n):22}{v(dx):>10}{v(dy):>10}{v(None if y is None else float(np.abs(x - y).mean())):>10}{v(sx):>8}{v(sy):>8}  {q}', flush=True)
