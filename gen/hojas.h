/* GENERADO por lean/Emisor.lean a partir de Hojas: no tocar. */
#pragma once
#include <stdint.h>

/* Bit alto de cada byte que no es '0'..'9' (Hojas.noDigito_ok). */
static inline uint64_t no_digito(uint64_t v) {
    return (((((v ^ UINT64_C(0x3030303030303030)) & UINT64_C(0x7f7f7f7f7f7f7f7f)) + UINT64_C(0x7676767676767676)) | (v ^ UINT64_C(0x3030303030303030))) & UINT64_C(0x8080808080808080));
}

/* Valor de 8 digitos ASCII; el primero, en el byte bajo (Hojas.ocho_ok). */
static inline uint64_t ocho_digitos(uint64_t v) {
    return (((((((((v & UINT64_C(0x0f0f0f0f0f0f0f0f)) * UINT64_C(0x0000000000000a01)) >> 8) & UINT64_C(0x00ff00ff00ff00ff)) * UINT64_C(0x0000000000640001)) >> 16) & UINT64_C(0x0000ffff0000ffff)) * UINT64_C(0x0000271000000001)) >> 32);
}

/* El bit i del byte i, juntos en el byte bajo (Hojas.juntaBits_ok). */
static inline uint64_t junta_bits(uint64_t v) {
    return (((v & UINT64_C(0x8040201008040201)) * UINT64_C(0x0101010101010101)) >> 56);
}

/* x/255 redondeado en 4 canales de 16 bits, cada uno <= 65025 (Hojas.entre255_ok). */
static inline uint64_t entre255x4(uint64_t v) {
    return ((((v + UINT64_C(0x0080008000800080)) + (((v + UINT64_C(0x0080008000800080)) >> 8) & UINT64_C(0x00ff00ff00ff00ff))) >> 8) & UINT64_C(0x00ff00ff00ff00ff));
}

