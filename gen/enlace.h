// GENERADO por lean/Emisor.lean a partir de Rondas.Enlace. No se edita a mano: ./genera.sh lo vuelve a escribir.
#pragma once
#include <stdint.h>
typedef struct { int64_t k, n11, n12, n21, n22, w1, w2; } BloqueR;
typedef struct { int64_t lam, mu, lamP, muP, al, be, ga; } Coord;
// Las nueve igualdades de un paso, módulo p (Emisor.enlace_ok, Rondas.normal_ok).
// No se desborda si cada argumento vale como mucho 10000 en valor absoluto (Emisor.B.sana_ok).
static inline int enlace(int64_t p, Coord c, BloqueR bl, Coord c2, int64_t b, int64_t d) {
    return ((p > 0 && ((c2.lam * bl.n22) - (c.lam * c.lam)) % p == 0)
        && ((p > 0 && ((c2.lam * (bl.n21 + (bl.n22 * c.al))) - (INT64_C(2) * (c.lam * c.mu))) % p == 0)
        && ((p > 0 && ((c2.lam * (bl.n22 * c.be)) - (b * c.lamP)) % p == 0)
        && ((p > 0 && (((c2.lam * ((bl.n22 * (c.ga + bl.k)) + bl.w2)) + c2.mu) - (((c.mu * c.mu) + (b * c.muP)) + d)) % p == 0)
        && ((p > 0 && (c2.lamP - c.lam) % p == 0)
        && ((p > 0 && (c2.muP - c.mu) % p == 0)
        && ((p > 0 && ((c2.al * bl.n22) - bl.n12) % p == 0)
        && ((p > 0 && (c2.be - (bl.n11 - (c2.al * bl.n21))) % p == 0)
        && (p > 0 && (c2.ga - (bl.w1 - (c2.al * bl.w2))) % p == 0)))))))));
}
