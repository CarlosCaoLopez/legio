// PROVISIONAL: lo tiene que emitir Lean.
#pragma once
#include <stdint.h>
typedef struct { int64_t k, n11, n12, n21, n22, w1, w2; } BloqueR;
typedef struct { int64_t lam, mu, lamP, muP, al, be, ga; } Coord;
static inline int enlace(int64_t p, Coord c, BloqueR bl, Coord c2, int64_t b, int64_t d) {
    #define R(v) (((v) % p + p) % p)
    #define X(a, b) R((a) * (b))
    return X(c2.lam, bl.n22) == X(c.lam, c.lam) && X(c2.lam, R(bl.n21 + X(bl.n22, c.al))) == R(2 * X(c.lam, c.mu)) && X(c2.lam, X(bl.n22, c.be)) == X(b, c.lamP)
        && R(X(c2.lam, R(X(bl.n22, R(c.ga + bl.k)) + bl.w2)) + c2.mu) == R(X(c.mu, c.mu) + X(b, c.muP) + d) && c2.lamP == c.lam && c2.muP == c.mu
        && X(c2.al, bl.n22) == bl.n12 && c2.be == R(bl.n11 - X(c2.al, bl.n21)) && c2.ga == R(bl.w1 - X(c2.al, bl.w2));
    #undef R
    #undef X
}
