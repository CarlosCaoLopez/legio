#!/bin/bash
# Fase 0: comprueba los teoremas, compila las pruebas y las ejecuta en esta máquina.
#
#   ./mide.sh [../../pdf-arena]      deja los resultados en ../medidas/
#
# Con el Mac enchufado, sin modo de bajo consumo y sin nada más trabajando. Si falta algún PDF, se salta esa parte.
set -eo pipefail
cd "$(dirname "$0")"
arena=${1:-../../pdf-arena}
pdf=$arena/out/singularidad_
sal=../medidas
export PYTHONDONTWRITEBYTECODE=1
mkdir -p "$sal"
case $(uname -m) in
    arm64) cpu=-mcpu=apple-m1 ;;
    aarch64) cpu=-mcpu=native ;;
    *) cpu=-march=native ;;
esac
hilos=$(getconf _NPROCESSORS_ONLN)
compila() { /usr/bin/cc -O3 "$cpu" -Wall -Wextra -pthread "${@:2}" "$1.c" -o "$1" -lm; }

echo "== Teoremas"
if ! (cd ../lean && lake build) > "$sal/lean.txt" 2>&1 || grep -q sorryAx "$sal/lean.txt"; then
    tail -20 "$sal/lean.txt"; echo "Lean no lo da por bueno"; exit 1
fi
echo "los ocho ficheros, sin sorry"
lake "+$(cat ../lean/lean-toolchain)" -d ../lean exe emisor "$PWD" > /dev/null    # escribe hojas.h y los demás; la versión, a mano: aquí no manda lean-toolchain

compila sonda; compila hojas; compila flujos; compila lector
compila rondas -ffp-contract=off -fno-math-errno -fno-trapping-math
compila recortes -fno-math-errno

{ sw_vers 2> /dev/null || uname -a; /usr/bin/cc --version | head -1; } > "$sal/entorno.txt"
if [ -f "${pdf}abismo.pdf" ]; then ./sonda "${pdf}abismo.pdf"; else ./sonda; fi | tee "$sal/sonda.txt"

{
    echo "== Hojas demostradas"; ./hojas
    echo "== Forma normal de las rondas"; python3 rondas_gen.py; ./rondas
    echo "== Flujos Deflate a la vez"
    python3 flujo.py; ./flujos flujo.z
    for p in abismo helipuerto malla gigapixel; do
        if [ -f "$pdf$p.pdf" ]; then echo "-- $p"; python3 flujo.py "$pdf$p.pdf"; ./flujos flujo.z; fi
    done
    echo "== Lector"
    python3 flujo.py; ./lector flujo.txt
    for p in abismo helipuerto ovillo cebolla; do
        if [ -f "$pdf$p.pdf" ]; then echo "-- $p"; python3 flujo.py "$pdf$p.pdf"; ./lector flujo.txt; fi
    done
    if [ -f "$arena/generar.py" ]; then
        echo "== Recortes encadenados"; python3 recortes.py "$arena"; ./recortes 1; ./recortes "$hilos"
    fi
    if [ -f "${pdf}enigma.pdf" ]; then echo "== Rondas del PDF"; python3 enigma_real.py "${pdf}enigma.pdf"; fi
    if [ -f "${pdf}infinito.pdf" ]; then echo "== Árbol del PDF"; python3 infinito_real.py "${pdf}infinito.pdf"; fi
} | tee "$sal/pruebas.txt"
rm -f flujo.z flujo.txt
echo "Hecho: $sal/entorno.txt, lean.txt, sonda.txt y pruebas.txt"
