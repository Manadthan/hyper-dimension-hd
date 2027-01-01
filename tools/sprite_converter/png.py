"""Lit et écrit les PNG des dessins : 8 bits par composante, sans entrelacement, comme tous les logiciels de dessin savent les écrire."""
from __future__ import annotations

import struct
import zlib
from typing import NamedTuple

SIGNATURE = b"\x89PNG\r\n\x1a\n"
_CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}         # gris, RVB, palette, gris et transparence, RVBA


class PngError(ValueError):
    pass


class Picture(NamedTuple):
    width: int
    height: int
    pixels: bytes                                  # RVBA


def _unfilter(data: bytes, width: int, height: int, size: int) -> bytes:
    stride, out, last = width * size, bytearray(), bytearray(width * size)
    for y in range(height):
        kind, row = data[y * (stride + 1)], bytearray(data[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride if kind else 0):
            left, up, corner = row[i - size] if i >= size else 0, last[i], last[i - size] if i >= size else 0
            if kind == 1:
                guess = left
            elif kind == 2:
                guess = up
            elif kind == 3:
                guess = (left + up) // 2
            elif kind == 4:
                a, b, c = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
                guess = left if a <= b and a <= c else up if b <= c else corner
            else:
                raise PngError("PNG abîmé")
            row[i] = row[i] + guess & 255
        out += row
        last = row
    return bytes(out)


def read_png(data: bytes) -> Picture:
    if data[:8] != SIGNATURE:
        raise PngError("ce n'est pas un PNG")
    chunks: dict[bytes, bytes] = {}
    at = 8
    while at + 8 <= len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        chunks[kind] = chunks.get(kind, b"") + data[at + 8:at + 8 + size]
        at += size + 12
    try:
        width, height, depth, color, _, _, interlaced = struct.unpack(">IIBBBBB", chunks[b"IHDR"])
        if depth != 8 or interlaced or color not in _CHANNELS:
            raise PngError("PNG à enregistrer en 8 bits par composante, sans entrelacement")
        size, limit = _CHANNELS[color], 1 << 26
        raw = zlib.decompressobj().decompress(chunks[b"IDAT"], limit)
    except (KeyError, struct.error, zlib.error) as error:
        raise PngError("PNG abîmé") from error
    if len(raw) != height * (width * size + 1):
        raise PngError("PNG abîmé ou trop grand")
    flat = _unfilter(raw, width, height, size)
    if color == 6:
        return Picture(width, height, flat)
    clear, out = chunks.get(b"tRNS", b""), bytearray(4 * width * height)
    if color == 3:
        palette = chunks.get(b"PLTE", b"")
        red, green, blue = (palette[i::3].ljust(256, b"\0") for i in range(3))
        planes = [flat.translate(red), flat.translate(green), flat.translate(blue), flat.translate(clear.ljust(256, b"\xff"))]
    elif clear:
        raise PngError("PNG à enregistrer avec un canal de transparence, ou avec une palette")
    else:
        opaque = flat[size - 1::size] if color == 4 else b"\xff" * (width * height)
        planes = [*(flat[min(i, size - 1) if color == 2 else 0::size] for i in range(3)), opaque]
    for i, plane in enumerate(planes):
        out[i::4] = plane
    return Picture(width, height, bytes(out))


def write_png(picture: Picture) -> bytes:
    def chunk(kind: bytes, body: bytes) -> bytes:
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))
    stride = 4 * picture.width
    rows = b"".join(b"\0" + picture.pixels[y:y + stride] for y in range(0, stride * picture.height, stride))
    return (SIGNATURE + chunk(b"IHDR", struct.pack(">IIBBBBB", picture.width, picture.height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
