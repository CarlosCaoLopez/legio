#!/usr/bin/env python3
"""Compara dos binarios alternando tomas: un proceso nuevo por toma.

    python3 banco/tiempos.py A B [-n 9] [--casos guiones:1,babel:2] [--lado 1000]

Guarda cada fila en medidas/tiempos.jsonl y dice si la diferencia de las medianas llega al 2 %.
"""
import argparse, datetime, glob, json, os, platform, re, statistics, subprocess, sys, tempfile

AQUI = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SALIDA = os.path.join(AQUI, ".trabajo/arena/out")


def casos_todos():
    r = []
    for f in sorted(glob.glob(os.path.join(SALIDA, "singularidad_*.pdf"))):
        r.append((os.path.basename(f)[len("singularidad_"):-4], 1))
    return r


def toma(binario, pdf, lado, pagina, tope):
    with tempfile.TemporaryDirectory(dir=os.path.join(AQUI, ".trabajo")) as d:
        try:
            p = subprocess.run([binario, pdf, str(lado), os.path.join(d, "x"), str(pagina)], capture_output=True, text=True, timeout=tope)
        except subprocess.TimeoutExpired:
            return None
        s = 0.0
        for linea in p.stdout.splitlines():
            o = json.loads(linea)
            if "error" in o:
                return None
            s += o.get("s", 0.0)      # abrir + página: así no se esconde nada en la apertura
        return s if p.returncode == 0 else None


def chip():
    if os.path.exists("/proc/cpuinfo"):
        m = re.search(r"model name\s*:\s*(.*)", open("/proc/cpuinfo").read())
        if m:
            return m.group(1)
    return platform.processor() or platform.machine()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("a"); ap.add_argument("b")
    ap.add_argument("-n", type=int, default=9)
    ap.add_argument("--casos", default="")
    ap.add_argument("--lado", type=int, default=1000)
    ap.add_argument("--tope", type=float, default=300)
    ap.add_argument("--nota", default="")
    x = ap.parse_args()
    if x.n < 9:
        print("aviso: con menos de 9 tomas no vale como medida", file=sys.stderr)
    casos = [(c.split(":")[0], int((c.split(":") + ["1"])[1])) for c in x.casos.split(",") if c] or casos_todos()
    carga = os.getloadavg()[0]
    if carga > 2:
        print(f"aviso: la máquina no está libre (carga {carga:.1f})", file=sys.stderr)
    commit = subprocess.run(["git", "-C", AQUI, "describe", "--always", "--dirty"], capture_output=True, text=True).stdout.strip()
    comun = dict(fecha=datetime.datetime.now().isoformat(timespec="seconds"), commit=commit, chip=chip(), sistema=platform.platform(),
                 hilos=os.environ.get("MOTOR_HILOS", ""), lado=x.lado, nota=x.nota)
    with open(os.path.join(AQUI, "medidas/tiempos.jsonl"), "a") as f:
        for caso, pag in casos:
            pdf = os.path.join(SALIDA, f"singularidad_{caso}.pdf"); t = {"a": [], "b": []}
            for i in range(x.n):
                for k in ("ab" if i % 2 == 0 else "ba"):
                    t[k].append(toma(getattr(x, k), pdf, x.lado, pag, x.tope))
            fila = dict(comun, caso=caso, pagina=pag, n=x.n)
            for k in "ab":
                bien = [v for v in t[k] if v is not None]
                fila[k] = dict(binario=getattr(x, k), min=min(bien, default=None), mediana=statistics.median(bien) if bien else None, fallos=x.n - len(bien))
            f.write(json.dumps(fila, ensure_ascii=False) + "\n"); f.flush()
            A, B = fila["a"], fila["b"]
            if A["mediana"] and B["mediana"]:
                r = A["mediana"] / B["mediana"]
                v = "B gana" if r >= 1.02 else "A gana" if r <= 1 / 1.02 else "empate"
                print(f"{caso:12s} p{pag:<7d} A {A['min']*1e3:9.1f} {A['mediana']*1e3:9.1f}   B {B['min']*1e3:9.1f} {B['mediana']*1e3:9.1f} ms   {r:6.2f}x  {v}", flush=True)
            else:
                print(f"{caso:12s} p{pag:<7d} A {A}  B {B}", flush=True)


main()
