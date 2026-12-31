"""Place de chaque ressource connue dans la ROM : la carte des données, et ce qui reste à identifier.

Une plage n'est listée que si sa taille est connue : table de taille fixée par le code, liste close par une marque, ou
flux compressé lu jusqu'à son dernier octet utile.
"""
from __future__ import annotations

from collections.abc import Iterator
from typing import NamedTuple

from snes.compression import decode_lz16, decode_lzss
from snes.rom import RomImage

from . import sound
from .animation import ANIMATIONS, STATES, decode
from .graphics import (BOX_SIZE, FIGHTER_BOXES, FIGHTER_DEFINITIONS, FIGHTER_GRAPHICS, OBJECT_RESOURCES, PALETTES, RESOURCE_COUNT,
                       RESOURCES, STAGE_COUNT, STAGES)
from .objects import COMMON, KINDS, OBJECT_GRAPHICS, PALETTE_BY_STAGE, SHADOW_IMAGES, SHADOW_SIZES, SHADOWS, ObjectTables
from .screens import LAYERS, PORTRAIT_PALETTES, PORTRAITS, SHEETS
from .sound import SoundTables
from .stages import StageTables
from .tables import CHARACTERS
from .text import MESSAGE_COUNT, MESSAGES, QUOTES, TextTables

PALETTE_COUNT = 400
# Entrées dont la taille ne correspond pas aux données : elles désignent un flux compressé avec une taille non nulle, ou
# débordent sur la suite. Aucun code connu ne s'en sert.
WRONG_RESOURCES = {70, 128, 130, 131}
_FADE_PALETTES = {number for layer in LAYERS for number, _ in layer.palettes if number >= 0x8000}


class Region(NamedTuple):
    offset: int
    size: int
    kind: str


class Coverage(ObjectTables, StageTables, TextTables, SoundTables):
    def regions(self) -> list[Region]:
        """Plages triées, chacune une seule fois : beaucoup de ressources sont partagées."""
        found = {(self.bus.rom_offset(address), size, kind) for address, size, kind in self._all() if size}
        return [Region(*r) for r in sorted(found)]

    def _stream(self, address: int, decoder=decode_lzss) -> int:
        return decoder(self.bytes(address, 0x8000))[1]

    def _pieces_size(self, address: int) -> int:
        pieces = self.pieces(address)
        return 0 if pieces is None else 4 * len(pieces) + 1

    def _all(self) -> Iterator[tuple[int, int, str]]:
        yield from self._graphics()
        yield from self._fighters()
        yield from self._objects()
        yield from self._screens()
        yield from self._sounds()

    def _graphics(self) -> Iterator[tuple[int, int, str]]:
        fighters = {self.fighter_resource(c, i) for c in range(len(CHARACTERS)) for i in range(self.fighter_image_count(c))}
        yield RESOURCES, 11 * RESOURCE_COUNT, "table"
        for number in range(RESOURCE_COUNT):
            r = self.resource(number)
            if r is None or number in WRONG_RESOURCES:
                continue
            if number in fighters - OBJECT_RESOURCES:
                size = self._stream(r.address, decode_lz16)
            else:
                size = r.size & ~1 or self._stream(r.address)          # certaines tailles comptent un octet de trop
            yield r.address, size, "graphismes"
        yield PALETTES, 5 * PALETTE_COUNT, "table"
        for number in range(PALETTE_COUNT):
            entry = self.bytes(PALETTES + 5 * number, 5)
            address, size = int.from_bytes(entry[:3], "little"), entry[3] | entry[4] << 8
            if address not in (0, 0xFFFFFF):
                yield address, size or self._stream(address), "palettes"
        yield STAGES, 9 * STAGE_COUNT, "table"
        for number in range(STAGE_COUNT):
            address = self.stage(number).map
            yield address, self._stream(address), "cartes de tuiles"

    def _fighters(self) -> Iterator[tuple[int, int, str]]:
        count = len(CHARACTERS)
        for table in (FIGHTER_DEFINITIONS, FIGHTER_GRAPHICS, FIGHTER_BOXES, ANIMATIONS):
            yield table, 3 * count, "table"
        for table in (SHADOW_IMAGES, OBJECT_GRAPHICS, OBJECT_GRAPHICS + 2 * count):
            yield table, 2 * count, "table"
        yield PALETTE_BY_STAGE, STAGE_COUNT, "table"
        for character in range(count):
            images = self.fighter_image_count(character)
            table = self.fighter_definitions(character)
            yield table, 3 * images, "table"
            yield self.pointer(FIGHTER_GRAPHICS + 3 * character), 2 * images, "table"
            yield self.pointer(FIGHTER_BOXES + 3 * character), BOX_SIZE * images, "rectangles"
            yield self.word(SHADOW_IMAGES + 2 * character), -(-images // 8), "table"
            for image in range(images):
                address = self.pointer(table + 3 * image)
                if address not in (0, table):
                    yield address, self._pieces_size(address), "sprites composés"
            yield self.animation_set(character), 2 * STATES, "table"
            for state in range(STATES):
                address = self.animation_address(character, state)
                yield address, decode(self.bytes(address, 0x400))[1], "animations"

    def _objects(self) -> Iterator[tuple[int, int, str]]:
        yield KINDS, 2 * (COMMON + 1), "table"
        yield SHADOWS, 2 * len(CHARACTERS), "table"
        for kind in range(COMMON + 1):
            sequences, table = self.sequences(kind), self._list(KINDS, kind)
            yield table, 2 * len(sequences), "table"
            for i, addresses in enumerate(sequences):
                yield self._list(table, i), 3 * len(addresses), "table"
                for address in addresses:
                    yield address, self._pieces_size(address), "sprites composés"
        for character in range(len(CHARACTERS)):
            yield self._list(SHADOWS, character), 3 * SHADOW_SIZES, "table"
            for address in self.shadows(character):
                yield address, self._pieces_size(address), "sprites composés"

    def _screens(self) -> Iterator[tuple[int, int, str]]:
        for address in {s.address for s in SHEETS} | set(PORTRAITS):
            yield address, self._stream(address), "graphismes"
        for address in {layer.map for layer in LAYERS}:
            yield address, self._stream(address), "cartes de tuiles"
        yield PORTRAIT_PALETTES, 0x40 * len(CHARACTERS), "palettes"
        for address in _FADE_PALETTES:
            yield address, 32, "palettes"
        yield MESSAGES, 2 * MESSAGE_COUNT, "table"
        yield QUOTES, len(CHARACTERS) ** 2, "table"
        for number in range(MESSAGE_COUNT):
            yield 0x060000 | self.word(MESSAGES + 2 * number), 2 * len(self.message_words(number)), "textes"

    def _blocks(self, address: int) -> int:
        return sum(4 + len(data) for _, data in self.block_at(address)) + 4

    def _sounds(self) -> Iterator[tuple[int, int, str]]:
        yield sound.BLOCKS, 3 * sound.BLOCK_COUNT, "table"
        yield sound.SONG_BLOCKS, sound.SONG_COUNT, "table"
        yield sound.SONG_BANKS, sound.SONG_COUNT, "table"
        yield sound.VOICES, 3 * sound.VOICE_COUNT, "table"
        yield sound.FIGHTER_SOUNDS, 9 * len(CHARACTERS), "table"
        addresses = {self.pointer(sound.BLOCKS + 3 * n) for n in range(sound.BLOCK_COUNT)}
        addresses |= {self.pointer(sound.FIGHTER_SOUNDS + 3 * n) for n in range(3 * len(CHARACTERS))}
        for address in addresses - {0, 0xFFFFFF}:
            yield address, self._blocks(address), "son"
        for number in range(sound.VOICE_COUNT):
            address = self.pointer(sound.VOICES + 3 * number)
            size = 0
            while chunk := self.word(address + size):
                size += 2 + chunk
            yield address, size + 2, "son"


def known_regions(rom: RomImage) -> list[Region]:
    return Coverage(rom).regions()
