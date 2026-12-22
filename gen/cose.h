// GENERADO por lean/Emisor.lean a partir de Flate.cose. No se edita a mano: ./genera.sh lo vuelve a escribir.
#pragma once
#include <stdint.h>
// ¿Empieza un trozo justo donde acabó el anterior? (Emisor.cose_ok, Flate.trozos_ok)
// No se desborda si cada argumento vale como mucho 4611686018427387904 en valor absoluto (Emisor.B.sana_ok).
static inline int cose_(int64_t a, int64_t b) {
    return (a == b);
}
static inline int cose(uint64_t a, uint64_t b) { return a < (UINT64_C(1) << 62) && b < (UINT64_C(1) << 62) && cose_((int64_t)a, (int64_t)b); }
