"""Una fuente TrueType mínima, para las pruebas."""
import struct


def tabla(cajas, letras):
    """Un TrueType en el que cada glifo es una caja (x0, y0, x1, y1) en milésimas; letras: {código: glifo}."""
    glifos = [b''] + [struct.pack('>hhhhhHH4B', 1, *c, 3, 0, 1, 1, 1, 1) + struct.pack('>4h', c[0], 0, c[2] - c[0], 0) + struct.pack('>4h', c[1], c[3] - c[1], 0, c[1] - c[3]) for c in cajas]
    glifos = [g + b'\0' * (-len(g) % 4) for g in glifos]; n = len(glifos); loca = [0]
    for g in glifos: loca.append(loca[-1] + len(g))
    cods = sorted(letras); k = len(cods) + 1
    sub = struct.pack('>HHHHHHH', 4, 16 + 8 * k, 0, 2 * k, 2, 0, 2 * k - 2) + struct.pack(f'>{k}H', *cods, 65535) + b'\0\0' + struct.pack(f'>{k}H', *cods, 65535)
    sub += struct.pack(f'>{k}H', *[(letras[c] - c) & 65535 for c in cods], 1) + struct.pack(f'>{k}H', *[0] * k)
    t = {b'cmap': struct.pack('>HHHHI', 0, 1, 3, 1, 12) + sub, b'glyf': b''.join(glifos), b'loca': struct.pack(f'>{n + 1}I', *loca),
         b'head': struct.pack('>IIIIHHQQhhhhHHhhh', 65536, 65536, 0, 0x5F0F3CF5, 0, 1000, 0, 0, 0, 0, 1000, 1000, 0, 8, 2, 1, 0),
         b'hhea': struct.pack('>IhhhHhhhhhh4hhH', 65536, 800, -200, 0, 1000, 0, 0, 1000, 1, 0, 0, 0, 0, 0, 0, 0, n),
         b'hmtx': struct.pack('>Hh', 1000, 0) * n, b'maxp': struct.pack('>IHHHHHHHHHHHHHH', 65536, n, 4, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0)}
    s = struct.pack('>IHHHH', 65536, len(t), 64, 2, 48); pos = 12 + 16 * len(t); d = b''
    for e in sorted(t): s += struct.pack('>4sIII', e, 0, pos + len(d), len(t[e])); d += t[e] + b'\0' * (-len(t[e]) % 4)
    return s + d
