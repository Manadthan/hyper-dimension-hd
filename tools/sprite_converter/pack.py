"""Paquet d'images HD, tel que le lit engine/graphics/hd/pack.c."""
from __future__ import annotations

import struct
from dataclasses import dataclass, field

MAGIC = b"HDPACK1\n"
MAX_COLORS, MAX_SIDE, MAX_SCALE = 255, 4096, 16
Color = tuple[int, int, int, int]                  # rouge, vert, bleu, couleur d'origine suivie (0 : la plus proche)


def fighter_name(character: int, image: int) -> int:
    return 1 << 28 | character << 16 | image


@dataclass
class Art:
    """Une image : `rows` donne les indices, 0 pour un point vide, sinon 1 + le rang dans `colors`."""
    name: int
    scale: int                                     # points HD pour un point d'origine
    anchor: tuple[int, int]                        # en points HD
    colors: list[Color]
    rows: list[bytes] = field(repr=False)


def encode_row(row: bytes) -> bytes:
    """(points vides, points peints, leurs indices), puis 0, 0."""
    out, at, width = bytearray(), 0, len(row.rstrip(b"\0"))
    while at < width:
        empty = at
        while row[at] == 0 and at - empty < 255:
            at += 1
        painted = at
        while at < width and row[at] and at - painted < 255:
            at += 1
        out += bytes((painted - empty, at - painted)) + row[painted:at]
    return bytes(out) + b"\0\0"


def build(images: list[Art]) -> bytes:
    images = sorted(images, key=lambda a: a.name)
    if len({a.name for a in images}) != len(images):
        raise ValueError("deux dessins pour la même image")
    data, entries, known = bytearray(), [], {}
    start = len(MAGIC) + 4 + 22 * len(images)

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
        entries.append(struct.pack("<IBBHHhhII", a.name, a.scale, len(a.colors), width, height, *a.anchor, colors, rows))
    return MAGIC + struct.pack("<I", len(images)) + b"".join(entries) + bytes(data)
