"""Paquet d'images HD, tel que le lit engine/graphics/hd/pack.c."""
from __future__ import annotations

import re
import struct
from dataclasses import dataclass, field

MAGIC = b"HDPACK2\n"
MAX_COLORS, MAX_SIDE, MAX_SCALE = 255, 4096, 16
Color = tuple[int, int, int, int]                  # rouge, vert, bleu, couleur d'origine suivie (0 : la plus proche)


def fighter_name(character: int, image: int) -> int:
    return 1 << 28 | character << 16 | image


def object_name(kind: int, sequence: int, image: int) -> int:
    return 2 << 28 | kind << 16 | sequence << 8 | image


def stage_name(stage: int, plane: int) -> int:
    """`plane` : 1 ou 2, ou 3 pour le sol en perspective."""
    return 3 << 28 | stage << 16 | plane


@dataclass
class Art:
    """Une image : `rows` donne les indices, 0 pour un point vide, sinon 1 + le rang dans `colors`."""
    name: int
    scale: int                                     # points HD pour un point d'origine
    anchor: tuple[int, int]                        # en points HD
    colors: list[Color]
    rows: list[bytes] = field(repr=False)
    palette: int = 0                               # numéro de la palette du jeu pour laquelle elle est dessinée ; 0 : inconnue


_RUNS = re.compile(rb"(\0{0,255})([^\0]{0,255})", re.S)


def encode_row(row: bytes) -> bytes:
    """(points vides, points peints, leurs indices), puis 0, 0."""
    return b"".join(bytes((len(m[1]), len(m[2]))) + m[2] for m in _RUNS.finditer(row.rstrip(b"\0")) if m[0]) + b"\0\0"


def build(images: list[Art]) -> bytes:
    images = sorted(images, key=lambda a: a.name)
    if len({a.name for a in images}) != len(images):
        raise ValueError("deux dessins pour la même image")
    data, entries, known = bytearray(), [], {}
    start = len(MAGIC) + 4 + 24 * len(images)

    def place(block: bytes) -> int:
        """Les blocs identiques, par exemple les palettes, ne sont écrits qu'une fois."""
        if block not in known:
            known[block] = start + len(data)
            data.extend(block)
        return known[block]

    for a in images:
        width, height = len(a.rows[0]), len(a.rows)
        if not (0 < width <= MAX_SIDE and 0 < height <= MAX_SIDE and 0 < a.scale <= MAX_SCALE and len(a.colors) <= MAX_COLORS):
            raise ValueError(f"image {a.name:08X} hors limites")
        colors = place(b"".join(map(bytes, a.colors)))
        rows = place(b"".join(struct.pack("<I", place(encode_row(row))) for row in a.rows))
        entries.append(struct.pack("<IBBHHhhHII", a.name, a.scale, len(a.colors), width, height, *a.anchor, a.palette, colors, rows))
    return MAGIC + struct.pack("<I", len(images)) + b"".join(entries) + bytes(data)
