"""Recompose une image de jeu à partir d'un vidage de hd_trace, avec les mêmes fonctions que l'extracteur.

Sert à prouver que le décodage des tuiles, palettes, cartes et sprites est juste : le résultat est comparé pixel par
pixel à la capture de l'émulateur. Ce n'est pas un moteur : modes 1, 2 et 7, HDMA, fenêtres, dégradés et
couleur fixe, sans mosaïque ni second écran.
"""
from __future__ import annotations

import zlib
from functools import lru_cache
from pathlib import Path

from snes.bus import Sa1Bus
from snes.graphics import colors, rgb, tile
from snes.rom import RomImage

from .traces import Dump

WIDTH, HEIGHT = 256, 224
SPRITES_PER_LINE, TILES_PER_LINE = 32, 34
_HDMA_BYTES = {0: (0,), 1: (0, 1), 2: (0, 0), 3: (0, 0, 1, 1), 4: (0, 1, 2, 3)}
_SCROLL = {0x210D + i: i for i in range(8)}
_MATRIX = {0x211B + i: 8 + i for i in range(4)}
# Du plus proche au plus lointain : (plan, priorité) ; plan 0 = sprites.
_ORDER = {
    1: ((0, 3), (1, 1), (2, 1), (0, 2), (1, 0), (2, 0), (0, 1), (3, 1), (0, 0), (3, 0)),
    2: ((0, 3), (1, 1), (0, 2), (2, 1), (0, 1), (1, 0), (0, 0), (2, 0)),
    7: ((0, 3), (0, 2), (0, 1), (1, 0), (0, 0)),
}
_DEPTH = {1: (4, 4, 2), 2: (4, 4), 7: ()}


class Unsupported(ValueError):
    """L'image utilise une fonction que ce rendu ne reproduit pas."""


class Renderer:
    def __init__(self, dump: Dump, rom: RomImage):
        self.d, self.rom, self.bus = dump, rom, Sa1Bus(len(rom.data))
        self.registers = {a: dump.register(a) for a in range(0x2100, 0x2134)}
        self.words = [int.from_bytes(dump.ppu[i:i + 2], "little") for i in range(0, 34, 2)]
        self.latch: dict[int, int] = {}
        self.colors = colors(dump.cgram)
        self.tile = lru_cache(maxsize=None)(lambda address, bpp: tile(dump.vram[address:address + 8 * bpp], 0, bpp))
        if self.registers[0x2106] & 0xF0 and self.registers[0x2106] & 15:
            raise Unsupported("mosaïque")
        if self.registers[0x2100] != 15:
            raise Unsupported("écran éteint ou fondu")
        self.channels = [self._channel(i) for i in range(8) if dump.register(0x420C) >> i & 1]

    # --- HDMA

    def _read(self, address: int) -> int:
        bank, low = address >> 16, address & 0xFFFF
        if bank in (0x7E, 0x7F):
            return self.d.wram[address - 0x7E0000]
        if bank < 0x40 and low < 0x2000:
            return self.d.wram[low]
        if bank < 0x40 and 0x3000 <= low < 0x3800:
            return self.d.iram[low - 0x3000]
        if bank < 0x40 and 0x6000 <= low < 0x8000:
            return self.d.bwram[low - 0x6000]
        offset = self.bus.rom_offset(address)
        if offset is None:
            raise Unsupported(f"HDMA depuis ${address:06X}")
        return self.rom.data[offset]

    def _channel(self, i: int) -> dict:
        r = [self.d.register(0x4300 + 16 * i + k) for k in range(8)]
        if r[0] & 7 not in _HDMA_BYTES:
            raise Unsupported(f"mode HDMA {r[0] & 7}")
        return {"indirect": bool(r[0] & 0x40), "bytes": _HDMA_BYTES[r[0] & 7], "target": 0x2100 | r[1],
                "table": r[2] | r[3] << 8 | r[4] << 16, "bank": r[7] << 16, "count": 0, "repeat": False, "done": False}

    def _hdma(self) -> None:
        """Transferts d'une fin de ligne : ils agissent sur la ligne suivante."""
        for c in self.channels:
            if c["done"]:
                continue
            first = c["count"] == 0
            if first:
                head = self._read(c["table"])
                c["table"] += 1
                if head == 0:
                    c["done"] = True
                    continue
                c["count"], c["repeat"] = head & 0x7F or 128, head > 0x80
                if c["indirect"]:
                    c["source"] = c["bank"] | self._read(c["table"]) | self._read(c["table"] + 1) << 8
                    c["table"] += 2
            if first or c["repeat"]:
                for k in c["bytes"]:
                    if c["indirect"]:
                        value, c["source"] = self._read(c["source"]), c["source"] + 1
                    else:
                        value, c["table"] = self._read(c["table"]), c["table"] + 1
                    self._write(c["target"] + k, value)
            c["count"] -= 1

    def _write(self, address: int, value: int) -> None:
        slot = _SCROLL.get(address, _MATRIX.get(address))
        if slot is not None:                       # registres écrits en deux fois
            self.words[slot] = value << 8 | self.latch.get(address, 0)
            if address in (0x210D, 0x210E):
                self.words[12 + address - 0x210D] = self.words[slot]
            self.latch[address] = value
        elif address == 0x2132:                    # couleur fixe : intensité et composantes choisies
            for bit, shift in ((0x20, 0), (0x40, 5), (0x80, 10)):
                if value & bit:
                    self.words[16] = self.words[16] & ~(31 << shift) | (value & 31) << shift
        elif address == 0x2121:
            self.latch[address], self.latch[0x2122] = value, None
        elif address == 0x2122:                    # couleur de la palette, en deux écritures
            if self.latch.get(0x2122) is None:
                self.latch[0x2122] = value
            else:
                index = self.latch.get(0x2121, 0)
                self.colors[index] = (value << 8 | self.latch[0x2122]) & 0x7FFF
                self.latch[0x2121], self.latch[0x2122] = index + 1 & 0xFF, None
        else:
            self.registers[address] = value

    # --- Une ligne

    def _background(self, plane: int, bpp: int, y: int) -> tuple[bytearray, bytearray]:
        """Indices de couleur (0 = transparent) et priorités d'une ligne."""
        r, vram = self.registers, self.d.vram
        screen = r[0x2106 + plane]
        base = (r[0x210B + (plane - 1 >> 1)] >> 4 * (plane - 1 & 1) & 15) << 13
        size_x, size_y = 64 if screen & 1 else 32, 64 if screen & 2 else 32
        across, down = self.words[2 * plane - 2] & 0x3FF, self.words[2 * plane - 1]
        fine, columns = across & 7, r[0x2105] & 7 == 2
        out, priority = bytearray(WIDTH + 16), bytearray(WIDTH + 16)
        for cell in range(33):
            sx, sy = across, down + y & 0x3FF
            if columns and cell:                   # mode 2 : le plan 3 donne un défilement par colonne
                for vertical in (0, 8):
                    word = self._column_offset(cell - 1, vertical)
                    if word >> 12 + plane & 1:
                        sx, sy = (sx, word + y & 0x3FF) if vertical else (word & 0x3F8, sy)
            row = sy >> 3 & size_y - 1
            column = (sx >> 3) + cell & size_x - 1
            block = (column >> 5) + (row >> 5) * (2 if size_x == 64 else 1)
            at = ((screen & 0xFC) << 9) + 0x800 * block + 2 * (32 * (row & 31) + (column & 31)) & 0xFFFF
            word = vram[at] | vram[at + 1] << 8
            line = self.tile(base + (word & 0x3FF) * 8 * bpp & 0xFFFF, bpp)[7 - (sy & 7) if word & 0x8000 else sy & 7]
            if any(line):
                palette = (word >> 10 & 7) << bpp
                x = 8 * cell
                out[x:x + 8] = bytes(palette | v if v else 0 for v in (reversed(line) if word & 0x4000 else line))
                if word & 0x2000:
                    priority[x:x + 8] = b"\1" * 8
        return out[fine:fine + WIDTH], priority[fine:fine + WIDTH]

    def _column_offset(self, column: int, vertical: int) -> int:
        screen = self.registers[0x2109]
        x, y = (self.words[4] >> 3) + column, self.words[5] + vertical >> 3
        block = (x >> 5 & screen & 1) + (y >> 5 & screen >> 1 & 1) * (2 if screen & 1 else 1)
        at = ((screen & 0xFC) << 9) + 0x800 * block + 2 * (32 * (y & 31) + (x & 31)) & 0xFFFF
        return self.d.vram[at] | self.d.vram[at + 1] << 8

    def _mode7(self, y: int) -> bytearray:
        def signed(v: int, bits: int) -> int:
            v &= (1 << bits) - 1
            return v - (v >> bits - 1 << bits)
        a, b, c, d = (signed(v, 16) for v in self.words[8:12])
        h, v, cx, cy = (signed(w, 13) for w in self.words[12:16])
        def clip(n: int) -> int:
            return n | ~0x3FF if n & 0x2000 else n & 0x3FF
        if self.registers[0x211A]:
            raise Unsupported("options du mode 7")
        left = (a * clip(h - cx) & ~63) + (b * y & ~63) + (b * clip(v - cy) & ~63) + (cx << 8)
        top = (c * clip(h - cx) & ~63) + (d * y & ~63) + (d * clip(v - cy) & ~63) + (cy << 8)
        out, vram = bytearray(WIDTH), self.d.vram
        for x in range(WIDTH):
            px, py = left + a * x >> 8 & 0x3FF, top + c * x >> 8 & 0x3FF
            number = vram[2 * ((py >> 3) * 128 + (px >> 3))]
            out[x] = vram[2 * (64 * number + 8 * (py & 7) + (px & 7)) + 1]
        return out

    def _sprites(self, y: int) -> tuple[bytearray, bytearray]:
        """Indices 128-255 et priorités + 1. Le sprite de plus petit numéro est devant."""
        oam, select = self.d.oam, self.registers[0x2101]
        if select >> 5:
            raise Unsupported("tailles de sprites")
        base, second = (select & 7) << 14, ((select >> 3 & 3) + 1) << 13
        found = []
        for i in range(128):
            x, top, number, attributes = oam[4 * i:4 * i + 4]
            high = oam[512 + (i >> 2)] >> 2 * (i & 3) & 3
            x -= 256 * (high & 1)
            size = 16 if high & 2 else 8
            line = (y - 1 - top) & 0xFF
            if line < size and x > -size:
                found.append((x, line, number, attributes, size))
                if len(found) == SPRITES_PER_LINE:
                    break
        tiles = []
        for x, line, number, attributes, size in reversed(found):
            row = size - 1 - line if attributes & 0x80 else line
            for k in range(size // 8):
                column = size // 8 - 1 - k if attributes & 0x40 else k
                if x + 8 * k > -8 and x + 8 * k < WIDTH:
                    tiles.append((x + 8 * k, (number + 16 * (row >> 3) & 0xF0) | (number + column & 15), row & 7, attributes))
        out, priority = bytearray(WIDTH), bytearray(WIDTH)
        for x, number, row, attributes in tiles[:TILES_PER_LINE]:
            address = base + 32 * number + (second if attributes & 1 else 0) & 0xFFFF
            line, palette = self.tile(address, 4)[row], 128 | (attributes >> 1 & 7) << 4
            for k, value in enumerate(reversed(line) if attributes & 0x40 else line):
                if value and 0 <= x + k < WIDTH:
                    out[x + k], priority[x + k] = palette | value, (attributes >> 4 & 3) + 1
        return out, priority

    def _window(self, source: int) -> list[bool]:
        """Intérieur de la fenêtre d'un plan : 0-3 plans, 4 sprites, 5 couleur."""
        r = self.registers
        select = r[0x2123 + (source >> 1)] >> 4 * (source & 1) & 15
        logic = r[0x212A + (source >> 2)] >> 2 * (source & 3) & 3
        spans = [(r[0x2126], r[0x2127], select & 1, select & 2), (r[0x2128], r[0x2129], select & 4, select & 8)]
        masks = [[(lo <= x <= hi) != bool(invert) for x in range(WIDTH)] for lo, hi, invert, on in spans if on]
        if len(masks) < 2:
            return masks[0] if masks else [False] * WIDTH
        merge = (lambda p, q: p or q, lambda p, q: p and q, lambda p, q: p != q, lambda p, q: p == q)[logic]
        return [merge(p, q) for p, q in zip(*masks)]

    def _line(self, y: int) -> list[int]:
        r = self.registers
        mode, screens = r[0x2105] & 7, r[0x212C]
        if mode not in _ORDER or r[0x2105] & 0xF0:
            raise Unsupported(f"mode {mode}")
        if r[0x212D] and r[0x2130] & 2:
            raise Unsupported("second écran")
        planes = {}
        if screens & 0x10:
            planes[0] = self._sprites(y)
        for n, bpp in enumerate(_DEPTH[mode], 1):
            if screens >> (n - 1) & 1:
                planes[n] = self._background(n, bpp, y)
        if mode == 7 and screens & 1:
            planes[1] = self._mode7(y), bytearray(WIDTH)
        for n, (values, _) in planes.items():
            source = 4 if n == 0 else n - 1
            if r[0x212E] >> source & 1:
                for x, hidden in enumerate(self._window(source)):
                    if hidden:
                        values[x] = 0
        order = _ORDER[mode]
        if mode == 1 and r[0x2105] & 8:
            order = ((3, 1), *(o for o in order if o != (3, 1)))
        layers = [(n, planes[n][0], planes[n][1], p + 1 if n == 0 else p) for n, p in order if n in planes]
        backdrop, out = self.colors[0], [0] * WIDTH
        math = r[0x2131]
        window = self._window(5) if r[0x2130] & 0xF0 and math & 0x3F else None
        prevent, black = r[0x2130] >> 4 & 3, r[0x2130] >> 6
        fixed = self.words[16]
        for x in range(WIDTH):
            source, color, index = 5, backdrop, 0
            for n, values, priority, wanted in layers:
                if values[x] and priority[x] == wanted:
                    source, index = 4 if n == 0 else n - 1, values[x]
                    color = self.colors[index]
                    break
            inside = window[x] if window else False
            def region(when: int) -> bool:         # 0 jamais, 1 hors fenêtre, 2 dans la fenêtre, 3 toujours
                return when == 3 or when == 2 and inside or when == 1 and not inside
            if region(black):
                color = 0
            if math >> source & 1 and not (source == 4 and index < 192) and not region(prevent):
                color = _blend(color, fixed, bool(math & 0x80), bool(math & 0x40) and not region(black))
            out[x] = color
        return out

    def render(self) -> list[list[int]]:
        """Mots BGR555, ligne par ligne."""
        picture = []
        for y in range(1, HEIGHT + 1):
            self._hdma()
            picture.append(self._line(y))
        return picture


def _blend(a: int, b: int, subtract: bool, half: bool) -> int:
    out = 0
    for shift in (0, 5, 10):
        p, q = a >> shift & 31, b >> shift & 31
        value = max(0, p - q) if subtract else p + q
        out |= min(31, value >> 1 if half else value) << shift
    return out


def read_png(path: Path) -> tuple[int, int, bytes]:
    """(largeur, hauteur, pixels RVB) d'une capture de hd_trace : RVB ou RVBA, 8 bits, sans entrelacement."""
    raw = path.read_bytes()
    width, height, depth, kind = int.from_bytes(raw[16:20], "big"), int.from_bytes(raw[20:24], "big"), raw[24], raw[25]
    step = {2: 3, 6: 4}[kind]
    if depth != 8 or raw[28]:
        raise ValueError(f"{path} : format PNG inattendu")
    data, i = b"", 8
    while i < len(raw):
        size = int.from_bytes(raw[i:i + 4], "big")
        if raw[i + 4:i + 8] == b"IDAT":
            data += raw[i + 8:i + 8 + size]
        i += size + 12
    data, stride, before, out = zlib.decompress(data), width * step, bytearray(width * step), bytearray()
    for y in range(height):
        kind, line = data[y * (stride + 1)], bytearray(data[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for x in range(stride):
            a, b, c = line[x - step] if x >= step else 0, before[x], before[x - step] if x >= step else 0
            if kind == 1:
                line[x] = line[x] + a & 255
            elif kind == 2:
                line[x] = line[x] + b & 255
            elif kind == 3:
                line[x] = line[x] + (a + b >> 1) & 255
            elif kind == 4:
                p, q, s = abs(b - c), abs(a - c), abs(a + b - 2 * c)
                line[x] = line[x] + (a if p <= q and p <= s else b if q <= s else c) & 255
        before = line
        out += line if step == 3 else b"".join(bytes(line[x:x + 3]) for x in range(0, stride, 4))
    return width, height, bytes(out)


def difference(picture: list[list[int]], screenshot: Path) -> int:
    """Nombre de pixels différents."""
    width, height, pixels = read_png(screenshot)
    first = (height - HEIGHT) // 2                  # la capture contient des lignes noires au-dessus et au-dessous
    table = {w: bytes(rgb(w)) for line in picture for w in line}
    wrong = 0
    for y, line in enumerate(picture):
        row = pixels[3 * width * (y + first):3 * width * (y + first + 1)]
        mine = b"".join(table[w] for w in line)
        if mine != row:
            wrong += sum(mine[i:i + 3] != row[i:i + 3] for i in range(0, 3 * WIDTH, 3))
    return wrong
