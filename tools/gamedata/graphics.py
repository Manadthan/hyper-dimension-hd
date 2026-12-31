"""Graphismes du jeu dans la ROM de l'utilisateur : ressources, palettes, combattants et décors.

Formats et adresses relevés dans le code (docs/graphics_pipeline.md). Un numéro d'image, de ressource ou de palette
est toujours celui que le jeu utilise.
"""
from __future__ import annotations

from functools import lru_cache
from typing import NamedTuple

from snes.compression import decode_lz16
from snes.graphics import Image, colors, tile

from .tables import GameTables

RESOURCES, RESOURCE_COUNT = 0x088000, 2662
PALETTES = 0x098000
FIGHTER_DEFINITIONS, FIGHTER_GRAPHICS = 0x0987D2, 0x0987F0    # un pointeur de 3 octets par personnage
FIGHTER_BOXES, BOX_SIZE, ABSENT = 0x2A9AA5, 32, 0x80          # pointeurs, puis 8 rectangles d'octets signés par image
BOX_ROLES = ("corps", "corps", "attaque", "attaque", "garde", "garde", "touchable", "touchable")
STAGES, STAGE_COUNT = 0x00BBE0, 18
END_OF_PIECES = 0x80
# Graphismes d'un objet de Mr. Buu, non compressés. Ses images 69 à 74 les désignent, mais aucun script ne les affiche.
OBJECT_RESOURCES = {2361, 2362}
MAX_PIECES = 128                                              # taille de l'OAM


class Piece(NamedTuple):
    """Morceau d'un sprite composé, relatif au point d'ancrage. `tile` compte depuis la base du combattant."""
    x: int
    y: int
    tile: int
    size: int      # 8 ou 16 pixels
    palette: int   # combiné par OU exclusif au numéro de palette du combattant
    flip_x: bool
    flip_y: bool


class Resource(NamedTuple):
    address: int
    size: int      # 0 = compressé
    palette: int   # adresse
    palette_size: int
    kind: int


class Box(NamedTuple):
    left: int
    top: int
    right: int
    bottom: int


class Stage(NamedTuple):
    resource: int
    palette: int
    map: int
    mode: int      # mode vidéo
    layout: int    # taille des plans, bits de $2107-$2108
    routine: int   # défilement et effets


def pieces_from(data: bytes) -> list[Piece] | None:
    """Liste de morceaux de 4 octets close par $80 ; None si elle ne se termine pas."""
    out = []
    for i in range(0, min(len(data) - 3, 4 * MAX_PIECES), 4):
        x, y, word = data[i], data[i + 1], data[i + 2] | data[i + 3] << 8
        if x == END_OF_PIECES:
            return out
        out.append(Piece(x - (x >> 7 << 8), y - (y >> 7 << 8), word & 0x1FF, 16 if word & 0x1000 else 8,
                         word >> 9 & 7, bool(word & 0x4000), bool(word & 0x8000)))
    return out if len(data) > 4 * len(out) and data[4 * len(out)] == END_OF_PIECES else None


def compose(pieces: list[Piece], tiles: dict[int, bytes], origin: tuple[int, int], size: tuple[int, int]) -> Image:
    """Dessine un sprite composé. `tiles` : première tuile -> données 4 bits/pixel. Le premier morceau est devant."""
    bases = sorted(tiles, reverse=True)

    @lru_cache(maxsize=None)
    def rows(number: int) -> list[bytes]:
        base = next((b for b in bases if number >= b), None)
        return [bytes(8)] * 8 if base is None else tile(tiles[base], number - base)

    image = Image(*size)
    for p in reversed(pieces):
        cells = p.size // 8
        for cy in range(cells):
            for cx in range(cells):
                # La console prend les tuiles d'un sprite 16 × 16 dans la même rangée de 16, puis dans la suivante.
                n = (p.tile & 0x1F0) + (cy << 4) & 0x1F0 | (p.tile + cx & 15)
                x = p.x + 8 * (cells - 1 - cx if p.flip_x else cx)
                y = p.y + 8 * (cells - 1 - cy if p.flip_y else cy)
                image.draw(rows(n), origin[0] + x, origin[1] + y, p.palette << 4, p.flip_x, p.flip_y)
    return image


class GraphicsTables(GameTables):
    def pointer(self, addr: int) -> int:
        return self._pointer(addr)

    def resource(self, number: int) -> Resource | None:
        """Entrée de $08:8000 ; None pour une entrée vide (pointeur nul ou effacé)."""
        e = self.bytes(RESOURCES + 11 * number, 11)
        address = int.from_bytes(e[0:3], "little")
        if number >= RESOURCE_COUNT or address in (0, 0xFFFFFF):
            return None
        return Resource(address, e[3] | e[4] << 8, int.from_bytes(e[5:8], "little"), e[8] | e[9] << 8, e[10])

    def resource_data(self, number: int) -> bytes:
        """Décor, menu ou effets : copie simple ou LZSS, comme $00:B2AB. Les combattants utilisent fighter_tiles."""
        r = self.resource(number)
        if r is None:
            return b""
        return self.bytes(r.address, r.size) if r.size else self.lzss(r.address)

    def palette(self, number: int) -> list[int]:
        """Entrée de $09:8000 (5 octets), comme $00:B2FC."""
        e = self.bytes(PALETTES + 5 * number, 5)
        address, size = int.from_bytes(e[0:3], "little"), e[3] | e[4] << 8
        if address in (0, 0xFFFFFF):
            return []
        return colors(self.bytes(address, size) if size else self.lzss(address))

    # --- Combattants

    def fighter_definitions(self, character: int) -> int:
        return self.pointer(FIGHTER_DEFINITIONS + 3 * character)

    def fighter_image_count(self, character: int) -> int:
        """La table des graphismes suit celle des définitions : l'écart donne le nombre d'images."""
        return (self.pointer(FIGHTER_GRAPHICS + 3 * character) - self.fighter_definitions(character)) // 3

    def fighter_pieces(self, character: int, image: int) -> list[Piece] | None:
        """None pour un numéro inutilisé : son pointeur désigne la table elle-même."""
        table = self.fighter_definitions(character)
        address = self.pointer(table + 3 * image)
        return None if address in (0, table) else pieces_from(self.bytes(address, 4 * MAX_PIECES + 4))

    def fighter_resource(self, character: int, image: int) -> int:
        return self.word(self.pointer(FIGHTER_GRAPHICS + 3 * character) + 2 * image)

    @lru_cache(maxsize=64)
    def fighter_tiles(self, character: int, image: int) -> bytes:
        """Tuiles entières : le jeu n'envoie pas les 2 à 4 octets de bourrage qui suivent parfois la dernière."""
        number = self.fighter_resource(character, image)
        r = None if number in OBJECT_RESOURCES else self.resource(number)
        data = b"" if r is None else decode_lz16(self.bytes(r.address, 0x8000))[0]
        return data[:len(data) & ~31]

    def fighter_boxes(self, character: int, image: int) -> list[Box | None]:
        """8 rectangles relatifs au point d'ancrage, personnage tourné vers la droite : voir BOX_ROLES."""
        table = self.pointer(FIGHTER_BOXES + 3 * character)
        raw = self.bytes(table + BOX_SIZE * image, BOX_SIZE)
        v = [None if b == ABSENT else b - (b >> 7 << 8) for b in raw]
        return [None if None in v[i:i + 4] else Box(*v[i:i + 4]) for i in range(0, BOX_SIZE, 4)]

    # --- Décors

    def stage(self, number: int) -> Stage:
        e = self.bytes(STAGES + 9 * number, 9)
        return Stage(e[0] | e[1] << 8, e[2] | e[3] << 8, int.from_bytes(e[4:7], "little"), e[7] & 7, e[7] >> 4, e[8])
