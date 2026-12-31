"""Décors de combat, recomposés à partir de leur entrée de $00:BBE0 comme le fait $00:B680 (stage_load)."""
from __future__ import annotations

from functools import lru_cache
from typing import NamedTuple

from snes.graphics import Image, tile

from .graphics import Stage
from .screens import ScreenTables, draw_map

_SCREEN = 0x800                                # octets d'un écran de 32 × 32 cellules
_FLOOR_TILES, _FLOOR_PALETTE = 128, 0x20       # tuiles converties pour le mode 7, et première couleur ajoutée


class StagePicture(NamedTuple):
    stage: Stage
    layers: dict[str, Image]                   # « plan1 » devant, « plan2 » derrière, « sol » en mode 7
    palette: list[int]


class StageTables(ScreenTables):
    @lru_cache(maxsize=4)
    def stage_picture(self, number: int) -> StagePicture:
        stage = self.stage(number)
        tiles, raw = self.resource_data(stage.resource), self.lzss(stage.map)
        palette = self.cgram(((stage.palette, 0x60 if number == 12 else 0x40),))
        screens = [[raw[i] | raw[i + 1] << 8 for i in range(at, at + _SCREEN, 2)] for at in range(0, len(raw), _SCREEN)]
        wide = 2 if stage.layout & 1 else 1

        def plane(first: int) -> Image:
            rows = [w for y in range(32) for s in screens[first:first + wide] for w in s[32 * y:32 * y + 32]]
            return draw_map(rows, 32 * wide, {0: tiles}, 4)

        if stage.mode == 7:
            return StagePicture(stage, {"plan1": plane(0), "sol": self._floor(tiles, screens[2:])}, palette)
        return StagePicture(stage, {"plan1": plane(0), "plan2": plane(2)}, palette)

    @staticmethod
    def _floor(tiles: bytes, screens: list[list[int]]) -> Image:
        """Sol tournant : 64 × 64 tuiles, dont seul l'octet bas du numéro sert."""
        image = Image(512, 512)
        for s, words in enumerate(screens):
            for i, word in enumerate(words):
                number = word & 0xFF
                if number < _FLOOR_TILES:
                    x, y = 256 * (s & 1) + 8 * (i % 32), 256 * (s >> 1) + 8 * (i // 32)
                    image.draw(tile(tiles, number), x, y, _FLOOR_PALETTE)
        return image
