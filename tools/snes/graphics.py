"""Graphismes de la Super Famicom : tuiles, couleurs, images indexées et fichiers PNG.

Une image garde les indices de couleur d'origine : (numéro de palette << 4) | couleur. La couleur 0 d'une palette
est transparente. Rien n'est lissé ni remis à l'échelle.
"""
from __future__ import annotations

import struct
import zlib

_BITS = [int.from_bytes(bytes(b >> (7 - x) & 1 for x in range(8)), "big") for b in range(256)]
Rgb = tuple[int, int, int]


def tile(data: bytes, number: int, bpp: int = 4) -> list[bytes]:
    """Les 8 lignes de 8 indices de la tuile `number` ; une tuile au-delà des données est vide."""
    start, rows = 8 * bpp * number, []
    raw = data[start:start + 8 * bpp].ljust(8 * bpp, b"\0")
    for y in range(8):
        value = 0
        for plane in range(bpp):
            value |= _BITS[raw[16 * (plane >> 1) + 2 * y + (plane & 1)]] << plane
        rows.append(value.to_bytes(8, "big"))
    return rows


def colors(data: bytes) -> list[int]:
    """Mots BGR555 : 0bbbbbgg gggrrrrr."""
    return [data[i] | data[i + 1] << 8 for i in range(0, len(data) - 1, 2)]


def rgb(word: int) -> Rgb:
    """5 bits vers 8 bits, en recopiant les bits hauts : même calcul que les captures de hd_trace."""
    r, g, b = word & 31, word >> 5 & 31, word >> 10 & 31
    return r << 3 | r >> 2, g << 3 | g >> 2, b << 3 | b >> 2


class Image:
    """Image indexée, un octet par pixel ; 0 = transparent."""

    def __init__(self, width: int, height: int):
        self.width, self.height = width, height
        self.rows = [bytearray(width) for _ in range(height)]

    def draw(self, rows: list[bytes], x: int, y: int, base: int = 0, flip_x: bool = False, flip_y: bool = False) -> None:
        """Pose une tuile dont la couleur 0 a l'indice `base`. Les pixels transparents ou hors de l'image sont ignorés."""
        for dy, row in enumerate(reversed(rows) if flip_y else rows):
            if not 0 <= y + dy < self.height or not any(row):
                continue
            target = self.rows[y + dy]
            for dx, value in enumerate(reversed(row) if flip_x else row):
                if value and 0 <= x + dx < self.width:
                    target[x + dx] = base | value

    def crop(self, left: int, top: int, width: int, height: int) -> "Image":
        out = Image(width, height)
        out.rows = [row[left:left + width] for row in self.rows[top:top + height]]
        return out

    def bounds(self) -> tuple[int, int, int, int] | None:
        """(gauche, haut, droite, bas) des pixels visibles, bornes droite et basse exclues."""
        used = [y for y, row in enumerate(self.rows) if any(row)]
        if not used:
            return None
        lines = [self.rows[y] for y in used]
        left = min(self.width - len(row.lstrip(b"\0")) for row in lines)
        return left, used[0], max(len(row.rstrip(b"\0")) for row in lines), used[-1] + 1

    def pixels(self) -> bytes:
        return b"".join(self.rows)

    def png(self, palette: list[int]) -> bytes:
        """PNG indexé ; `palette` donne les mots BGR555 des indices 0 et suivants."""
        def chunk(kind: bytes, body: bytes) -> bytes:
            return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
        words = (palette + [0] * 256)[:max(max(self.pixels(), default=0) + 1, min(len(palette), 256))]
        alpha = bytes(0 if i % 16 == 0 else 255 for i in range(len(words)))
        return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", self.width, self.height, 8, 3, 0, 0, 0))
                + chunk(b"PLTE", b"".join(bytes(rgb(w)) for w in words)) + chunk(b"tRNS", alpha)
                + chunk(b"IDAT", zlib.compress(b"".join(b"\0" + row for row in self.rows), 9)) + chunk(b"IEND", b""))
