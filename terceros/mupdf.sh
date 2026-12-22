#!/usr/bin/env bash
# Baja MuPDF 1.28.7 (AGPL-3.0), comprueba su suma, aplica nuestros parches y compila las bibliotecas.
#   terceros/mupdf.sh DESTINO            deja DESTINO/mupdf-1.28.7-source/build/release/libmupdf.a
#   MUPDF_TAR=fichero.tar.gz             usa un tar ya bajado (la suma se comprueba igual)
#   ASAN=1                               compila con ASan y UBSan en build/sanitize-release
set -euo pipefail
aqui=$(cd "$(dirname "$0")" && pwd)
dest=${1:?uso: mupdf.sh DESTINO}; mkdir -p "$dest"; dest=$(cd "$dest" && pwd)
suma=4052527c5064dc15033f8c2d842665afd409be520c9f52945ef703e5dec9d3ea
src=$dest/mupdf-1.28.7-source
if [ ! -d "$src" ]; then
  tar=${MUPDF_TAR:-$dest/mupdf-1.28.7-source.tar.gz}
  [ -f "$tar" ] || curl -fL --retry 3 -o "$tar" https://mupdf.com/downloads/archive/mupdf-1.28.7-source.tar.gz
  if command -v sha256sum >/dev/null; then real=$(sha256sum "$tar"); else real=$(shasum -a 256 "$tar"); fi
  [ "${real%% *}" = "$suma" ] || { echo "la suma de $tar no es la esperada" >&2; exit 1; }
  tmp=$(mktemp -d "$dest/mupdf.XXXXXX"); tar xzf "$tar" -C "$tmp"
  for p in "$aqui"/*.patch; do patch -d "$tmp/mupdf-1.28.7-source" -p1 --forward < "$p"; done
  mv "$tmp/mupdf-1.28.7-source" "$src"; rmdir "$tmp"
fi
case $(uname -sm) in "Darwin arm64") cpu="-mcpu=apple-m1";; *) cpu="-march=native";; esac
# MuPDF, libjpeg y lcms2 desbordan enteros y llaman a memset(NULL, 0, 0) con ficheros rotos. Con estas opciones está definido qué pasa y el
# compilador no supone que no ocurre. Los errores de memoria los sigue vigilando ASan
def="-fwrapv -fno-delete-null-pointer-checks"
n=$( (nproc || sysctl -n hw.ncpu) 2>/dev/null | head -1)
if [ "${ASAN:-0}" = 1 ]; then
  # sin `shift` (libjpeg desplaza negativos a la izquierda: GCC y clang lo definen) ni `nonnull`; en lo nuestro sí se comprueban
  make -C "$src" -j"$n" build=sanitize-release HAVE_X11=no HAVE_GLUT=no XCFLAGS="$def" SANITIZE_FLAGS="-fsanitize=undefined -fsanitize=address -fno-sanitize=shift,nonnull-attribute" libs
else
  make -C "$src" -j"$n" build=release HAVE_X11=no HAVE_GLUT=no XCFLAGS="-O3 $def $cpu" libs
fi
