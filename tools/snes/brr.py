"""Échantillons BRR du processeur sonore : blocs de 9 octets, 16 valeurs de 4 bits."""
from __future__ import annotations

import struct

BLOCK = 9


def length(data: bytes, start: int = 0) -> int:
    """Taille en octets jusqu'au bloc marqué « fin » compris."""
    at = start
    while at + BLOCK <= len(data):
        at += BLOCK
        if data[at - BLOCK] & 1:
            return at - start
    raise ValueError("échantillon sans bloc de fin")


def decode(data: bytes) -> list[int]:
    """Valeurs 16 bits signées, calculées comme la puce S-DSP (arrondis et débordements compris)."""
    if len(data) % BLOCK:
        raise ValueError("la taille n'est pas un multiple de 9 octets")
    out: list[int] = []
    p1 = p2 = 0                                 # deux valeurs précédentes, sur 15 bits
    for at in range(0, len(data), BLOCK):
        shift, kind = data[at] >> 4, data[at] >> 2 & 3
        for i in range(16):
            nibble = data[at + 1 + (i >> 1)] >> (0 if i & 1 else 4) & 15
            nibble -= (nibble & 8) << 1
            value = nibble << shift >> 1 if shift <= 12 else (-2048 if nibble < 0 else 0)
            if kind == 1:
                value += p1 + (-p1 >> 4)
            elif kind == 2:
                value += (p1 << 1) + (-(p1 * 3) >> 5) - p2 + (p2 >> 4)
            elif kind == 3:
                value += (p1 << 1) + (-(p1 * 13) >> 6) - p2 + (p2 * 3 >> 4)
            value = max(-0x8000, min(0x7FFF, value))
            value = (value & 0x7FFF) - ((value & 0x4000) << 1)
            p1, p2 = value, p1
            out.append(value << 1)
    return out


def wav(samples: list[int], rate: int) -> bytes:
    """Fichier WAV mono 16 bits."""
    body = struct.pack(f"<{len(samples)}h", *samples)
    return (b"RIFF" + struct.pack("<I", 36 + len(body)) + b"WAVEfmt "
            + struct.pack("<IHHIIHH", 16, 1, 1, rate, 2 * rate, 2, 16) + b"data" + struct.pack("<I", len(body)) + body)
