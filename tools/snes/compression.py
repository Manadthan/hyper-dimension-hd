"""Trois formats de compression du jeu, relevés dans les commandes 7, 11 et 13 du SA-1.

Chaque flux commence par la taille décompressée sur 16 bits. `decode_*` rend (données, octets lus).
La routine $00:D7C8 du S-CPU lit le même format que la commande 7.
"""
from __future__ import annotations


class CompressionError(ValueError):
    pass


def _size(src: bytes) -> int:
    if len(src) < 2:
        raise CompressionError("flux trop court")
    return src[0] | src[1] << 8


def _word(src: bytes, i: int) -> bytes:
    if i + 2 > len(src):
        raise CompressionError("flux tronqué")
    return src[i:i + 2]


def decode_lzss(src: bytes) -> tuple[bytes, int]:
    """Commande 7 ($00:8A68) et $00:D7C8 : un bit par élément, 1 = octet brut, 0 = copie de 3 à 18 octets."""
    size, i, out, flags, left = _size(src), 2, bytearray(), 0, 0
    try:
        while len(out) < size:
            if not left:
                flags, left, i = src[i], 8, i + 1
            left -= 1
            literal, flags = flags & 1, flags >> 1
            if literal:
                out.append(src[i])
                i += 1
                continue
            word = src[i] | src[i + 1] << 8
            i += 2
            start = len(out) - (word >> 4)
            for k in range((word & 15) + 3):    # une copie qui commence avant le début donne des zéros
                out.append(out[start + k] if start + k >= 0 else 0)
    except IndexError:
        raise CompressionError("flux tronqué") from None
    return bytes(out[:size]), i


def decode_rle16(src: bytes) -> tuple[bytes, int]:
    """Commande 11 ($00:8E01) : mots de 16 bits, bit 7 = répétition, sinon copie brute."""
    size, i, out = _size(src), 2, bytearray()
    while len(out) < size:
        if i >= len(src):
            raise CompressionError("flux tronqué")
        code, i = src[i], i + 1
        count = (code & 0x7F) + 1
        if code & 0x80:
            out += _word(src, i) * count
            i += 2
        else:
            for _ in range(count):
                out += _word(src, i)
                i += 2
    return bytes(out), i


def decode_lz16(src: bytes) -> tuple[bytes, int]:
    """Commande 13 ($00:8E5A) : mots de 16 bits ; bit 7 = copie arrière, bit 6 = répétition, sinon copie brute."""
    size, i, out = _size(src), 2, bytearray()
    while len(out) < size:
        if i >= len(src):
            raise CompressionError("flux tronqué")
        code, i = src[i], i + 1
        if code & 0x80:
            # La longueur occupe deux octets ; la routine ignore le second.
            start, length, i = len(out) - 2 * ((code & 0x7F) + 1), 2 * (_word(src, i)[0] + 1), i + 2
            if start < 0:
                raise CompressionError("copie avant le début")
            for k in range(length):
                out.append(out[start + k])
        elif code & 0x40:
            out += _word(src, i) * ((code & 0x3F) + 1)
            i += 2
        else:
            for _ in range(code + 1):
                out += _word(src, i)
                i += 2
    return bytes(out), i
