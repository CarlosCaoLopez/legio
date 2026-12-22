// GENERADO por lean/Emisor.lean a partir de Cadena.Local. No se edita a mano: ./genera.sh lo vuelve a escribir.
#pragma once
#include <stdint.h>
// El /Count de un nodo contra el de su hijo (Emisor.local_ok, Cadena.directo).
// No se desborda si cada argumento vale como mucho 1099511627776 en valor absoluto (Emisor.B.sana_ok).
static inline int cadena_local(int64_t tiene, int64_t count, int64_t hijo) {
    return ((tiene == INT64_C(0)) ? (count == INT64_C(1)) : (count == (hijo + INT64_C(1))));
}
