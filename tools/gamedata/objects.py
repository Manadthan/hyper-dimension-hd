"""Objets du combat dans la ROM de l'utilisateur : projectiles, effets et ombres.

Un objet ne contient que des numéros de tuiles. Les tuiles viennent de ce que le jeu a chargé en mémoire vidéo :
graphismes du personnage, complément propre à la technique, effets communs, ou image courante du combattant.
"""
from __future__ import annotations

from functools import cached_property
from typing import NamedTuple

from .animation import AnimationTables, Frame, Spawn, Wait
from .graphics import MAX_PIECES, GraphicsTables, Piece, pieces_from
from .tables import CHARACTERS

KINDS, SHADOWS = 0x09B258, 0x09B26E            # un mot par genre ; un mot par personnage
OBJECTS_END = NO_SPRITE = 0x09BBB8             # liste vide, commune aux objets sans sprite
OBJECT_GRAPHICS, OBJECT_PALETTES = 0x01848B, 0x01849F   # un mot par personnage
COMMON = len(CHARACTERS)                       # genres 0 à 9 : personnages ; 10 : effets communs
SHADOW_SIZES = 4
SHADOW_IMAGES = 0x0082F6                       # un mot par personnage : un bit par image, le plus faible en premier
FIGHTER_PALETTES, PALETTE_BY_STAGE = 64, 0x018304   # 16 palettes par personnage ; variante selon le décor
CHARACTER_BASE = 8                             # base de tuiles / 16 des graphismes du personnage ; 0 = image du combattant

# Effets communs, chargés par $0E:8004 au début du combat : première tuile -> ressource.
COMMON_TILES = {0x50: 48, 0x150: 49}
COMMON_PALETTES = {2: 34, 3: 227}              # palette de sprites -> numéro de palette, même routine
# Compléments chargés par les techniques ($01:84B3) au-dessus des tuiles du personnage : genre -> (première tuile,
# ressource). Chaque appel a été rattaché aux états qui l'exécutent, donc aux objets que crée leur script.
_OVERLAY = {0: (0x40, 81), 1: (0x40, 79), 3: (0x30, 73), 4: (0x40, 82), 7: (0x40, 78), 9: (0x40, 80)}
_OVERLAY_BY_SEQUENCE = {
    **{(1, s): (0x40, 77) for s in range(10, 14)}, (3, 6): (0x30, 74), **{(9, s): (0x40, 69) for s in range(14, 26)},
    (8, 20): (0x00, 2361), (8, 21): (0x00, 2361),
    **{(COMMON, s): (0x40, 50) for s in (14, 19, 20, 21, 22)}, **{(COMMON, s): (0x40, 51) for s in range(25, 30)},
    (COMMON, 30): (0x30, 52), (COMMON, 31): (0x30, 52),
}

_FIGHTER_IMAGE = {(9, 0): 25}                  # objet créé par le code, dessiné avec les tuiles des images 25 à 31
_COMMON_GRAPHICS = {(8, 12), (8, 13), (8, 14)}   # suites d'un personnage dessinées avec les tuiles communes
# Palettes que les techniques chargent à la place de celle du personnage ($01:84EF).
_PALETTE_BY_SEQUENCE = {
    (0, 7): 81, (9, 8): None, **{(1, s): 304 for s in range(10, 14)}, **{(9, s): 263 for s in range(14, 26)},
    **{(COMMON, s): 304 for s in (14, 19, 20, 21, 22)}, **{(COMMON, s): 226 for s in range(25, 30)},
}


class SpawnedObject(NamedTuple):
    """Les 14 octets d'une création d'objet, tels que $01:873F les range en $3300."""
    kind: int
    timer: int      # quatre bits hauts du premier octet, sans le bit d'activité : rôle propre à chaque genre
    sequence: int
    frame: int
    base: int       # base de tuiles / 16
    attributes: int
    x: int
    y: int
    extra: int
    speed_x: int
    speed_y: int
    by_player: bool # vrai : tuiles et palette dépendent du joueur


def spawned(data: bytes) -> SpawnedObject:
    def word(i: int) -> int:
        return int.from_bytes(data[i:i + 2], "little", signed=True)
    return SpawnedObject(data[0] & 15, data[0] >> 4 & 7, data[1], data[2], data[3] & 0x7F, data[4] & 0x7F, word(5), word(7),
                         data[9], word(10), word(12), bool(data[3] & 0x80))


class ObjectTables(GraphicsTables, AnimationTables):
    def _list(self, table: int, index: int) -> int:
        return KINDS & 0xFF0000 | self.word(table + 2 * index)

    def sequences(self, kind: int) -> list[list[int]]:
        """Adresses des sprites composés, une liste par suite d'images. Les listes se suivent sans trou."""
        table = self._list(KINDS, kind)
        starts = [self._list(table, i) for i in range((self._list(table, 0) - table) // 2)]
        limits = sorted({*starts, self._list(KINDS, kind + 1) if kind < COMMON else OBJECTS_END})
        return [[self.pointer(a) for a in range(s, next(x for x in limits if x > s) - 2, 3)] for s in starts]

    def shadows(self, character: int) -> list[int]:
        """Ombre au sol, de la plus proche du sol à la plus haute."""
        table = self._list(SHADOWS, character)
        return [self.pointer(table + 3 * i) for i in range(SHADOW_SIZES)]

    def has_shadow(self, character: int, image: int) -> bool:
        """Lu par le SA-1 ($00:8212). L'ombre n'apparaît que si le combattant est entre les lignes $79 et $CA."""
        return bool(self.bytes(self.word(SHADOW_IMAGES + 2 * character) + (image >> 3), 1)[0] >> (image & 7) & 1)

    def fighter_palette(self, character: int, stage: int, second: bool = False) -> int:
        """`second` : joueur 2, quand les deux combattants auraient la même palette."""
        return FIGHTER_PALETTES + 16 * character + (self.bytes(PALETTE_BY_STAGE + stage, 1)[0] & 15) + second

    def pieces(self, address: int) -> list[Piece] | None:
        return pieces_from(self.bytes(address, 4 * MAX_PIECES + 4))

    @cached_property
    def spawns(self) -> dict[tuple[int, int], list[tuple[int, int, SpawnedObject, int | None]]]:
        """(genre, suite) -> créations par script : (personnage, état, objet, image du combattant à cet instant)."""
        out: dict = {}
        for character in range(len(CHARACTERS)):
            for state in range(256):
                commands = self.animation(character, state)
                for i, command in enumerate(commands):
                    if isinstance(command, Spawn):
                        o = spawned(command.data)
                        image = next((c.image for c in commands[i:] if isinstance(c, (Frame, Wait)) and c.image is not None), None)
                        out.setdefault((o.kind, o.sequence), []).append((character, state, o, image))
        return out

    def tiles(self, kind: int, sequence: int) -> dict[int, bytes]:
        """Première tuile -> données, pour dessiner une suite avec `graphics.compose`."""
        overlay = _OVERLAY_BY_SEQUENCE.get((kind, sequence), _OVERLAY.get(kind))
        if kind == COMMON or (kind, sequence) in _COMMON_GRAPHICS:
            sources = COMMON_TILES if overlay is None else dict([overlay])
            return {base: self.resource_data(r) for base, r in sources.items()}
        if (kind, sequence) in _FIGHTER_IMAGE:
            return {0: self.fighter_tiles(kind, _FIGHTER_IMAGE[kind, sequence])}
        for character, _, o, image in self.spawns.get((kind, sequence), ()):
            if o.base == 0 and image is not None:
                return {0: self.fighter_tiles(character, image)}
        sources = {0: self.word(OBJECT_GRAPHICS + 2 * kind)} | (dict([overlay]) if overlay else {})
        return {base: self.resource_data(r) for base, r in sources.items()}

    def object_palette(self, kind: int, sequence: int) -> int | None:
        """Numéro de palette ; None quand l'objet prend celle du combattant."""
        if (kind, sequence) in _PALETTE_BY_SEQUENCE:
            return _PALETTE_BY_SEQUENCE[kind, sequence]
        slot = next((o.attributes >> 1 & 7 for _, _, o, _ in self.spawns.get((kind, sequence), ())), None)
        if slot in COMMON_PALETTES:
            return COMMON_PALETTES[slot]
        if slot is not None and slot & 4:
            return None
        if kind == COMMON or (kind, sequence) in _COMMON_GRAPHICS:
            return COMMON_PALETTES[3 if sequence in (30, 31) else 2]
        return self.word(OBJECT_PALETTES + 2 * kind)
