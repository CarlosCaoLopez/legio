#!/usr/bin/env bash
# banco/espera.sh N ORDEN...   ejecuta ORDEN N veces, cada una solo con la máquina libre antes y después; las demás no cuentan y se repiten
# Libre: 98 % o más ociosa durante dos segundos, tres veces seguidas. Espera hasta ESPERA segundos (4 horas).
set -uo pipefail
n=$1; shift; hasta=$((SECONDS + ${ESPERA:-14400}))
ociosa() { LC_ALL=C top -bn2 -d2 | grep 'Cpu(s)' | tail -1 | sed 's/.*, *\([0-9.]*\) id.*/\1/' | awk '{ exit !($1 >= 98) }'; }
while [ "$n" -gt 0 ]; do
  k=0; while [ $k -lt 3 ]; do if ociosa; then k=$((k + 1)); else k=0; sleep 5; fi; [ $SECONDS -lt $hasta ] || { echo "la máquina no ha quedado libre; faltan $n"; exit 1; }; done
  s=$("$@" 2>&1); if ociosa; then printf '%s\n' "$s"; n=$((n - 1)); else echo "(toma descartada: la máquina no seguía libre)" >&2; fi
done
