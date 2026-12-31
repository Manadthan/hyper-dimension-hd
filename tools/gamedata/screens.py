"""Écrans hors combat : planches de tuiles, cartes et décors dessinés à partir de la ROM.

Chaque ligne vient du code de l'écran (banque $02) : flux décompressé, adresse vidéo où il est envoyé, palettes chargées
et registres de plans. Les noms décrivent ce que l'on voit ; ce ne sont pas des noms d'origine.
"""
from __future__ import annotations

from typing import NamedTuple

from snes.graphics import Image, tile

from .graphics import GraphicsTables


class Sheet(NamedTuple):
    """Planche de tuiles. `palette` et `row` : entrée de la table et ligne de couleurs utilisées à l'écran."""
    name: str
    address: int
    bpp: int
    palette: int
    row: int = 0


class Layer(NamedTuple):
    """Plan affiché : carte, tuiles (adresse ROM -> mot de VRAM) et palettes (numéro ou adresse -> octet de CGRAM)."""
    name: str
    map: int
    bpp: int
    base: int                                 # mot de VRAM de la tuile 0
    tiles: tuple[tuple[int, int], ...]
    palettes: tuple[tuple[int, int], ...]
    start: int = 0                            # octet de départ dans la carte
    front: bool = False                       # ne garder que les cellules prioritaires, les autres étant cachées


FONT, FONT_KANJI = 0x07877D, 0x07A3AD
SHEETS = (
    Sheet("intro_boules_de_cristal", 0x0383C0, 4, 50), Sheet("intro_dragon", 0x03909A, 4, 48),
    Sheet("selection_vignettes", 0x03B5EA, 4, 51), Sheet("selection_curseurs", 0x03E363, 4, 53),
    Sheet("tournoi_tableau", 0x048152, 4, 59), Sheet("intro_silhouettes", 0x04893F, 4, 60),
    Sheet("intro_fumee", 0x04A4FC, 2, 60), Sheet("titre_logo", 0x04B311, 4, 56, 1),
    Sheet("titre_droits", 0x04C3DD, 2, 57), Sheet("titre_fond", 0x04C9B8, 4, 56, 2),
    Sheet("histoire_fond", 0x04DA02, 4, 45), Sheet("continuer_personnages", 0x04E566, 4, 63),
    Sheet("continuer_texte", 0x04F062, 4, 46), Sheet("menu_curseur", 0x05F1D3, 4, 62),
    Sheet("fin_petites_tuiles", 0x05FDC3, 2, 44), Sheet("police_kana", FONT, 2, 57),
    Sheet("police_kanji", FONT_KANJI, 2, 57), Sheet("fin_lettres", 0x078000, 4, 46),
    Sheet("generique_fond", 0x07CB16, 4, 8, 2), Sheet("generique_lettres", 0x07E574, 4, 9),
)

_LOGO, _BACK, _STORY = (0x04B311, 0x0000), (0x04C9B8, 0x0C00), (0x04DA02, 0x2000)
_SELECT, _SELECT_PALETTES = (0x03B5EA, 0x1000), ((51, 0x80), (52, 0xC0))
_CREDITS = (0x07CB16, 0x0000)
_SKY = ((0x03F5BA, 0x20), (0x03FBBA, 0x40))    # dernier palier du fondu fait par le code
LAYERS = (
    Layer("titre", 0x04D09C, 4, 0, (_LOGO, _BACK), ((56, 0x20),)),
    Layer("titre_suite", 0x04D09C, 4, 0, (_LOGO, _BACK), ((56, 0x20),), 0x800),
    Layer("titre_droits", 0x04D82C, 2, 0x3000, ((0x04C3DD, 0x3000),), ((57, 0), (56, 0x20)), front=True),
    Layer("histoire_cadre", 0x04DD66, 4, 0x2000, (_STORY,), ((45, 0xC0),)),
    Layer("intro_dragon_1", 0x03AC53, 4, 0, ((0x03909A, 0),), _SKY),
    Layer("intro_dragon_2", 0x03AC53, 4, 0, ((0x03909A, 0),), _SKY, 0x800),
    Layer("intro_buste", 0x04823F, 4, 0, ((0x04893F, 0),), ((60, 0), (61, 0x40))),
    Layer("intro_visages", 0x0484D6, 4, 0, ((0x04893F, 0),), ((60, 0), (61, 0x40))),
    Layer("intro_ciel_1", 0x04A0C6, 2, 0x3000, ((0x04A4FC, 0x3000),), ((60, 0),)),
    Layer("intro_ciel_2", 0x04A0C6, 2, 0x3000, ((0x04A4FC, 0x3000),), ((60, 0),), 0x800),
    Layer("selection_1", 0x03E6E3, 4, 0, (_SELECT,), _SELECT_PALETTES),
    Layer("selection_2", 0x03E940, 4, 0, (_SELECT,), _SELECT_PALETTES),
    Layer("selection_3", 0x03EB17, 4, 0, (_SELECT,), _SELECT_PALETTES),
    Layer("selection_4", 0x03EDE4, 4, 0, (_SELECT,), _SELECT_PALETTES),
    Layer("tournoi_tableau", 0x048000, 4, 0x2000, ((0x048152, 0x2000),), ((59, 0xC0),)),
    Layer("continuer", 0x04F65A, 4, 0x2000, ((0x04E566, 0x2000),), ((63, 0x40),)),
    Layer("fin_logo", 0x05F800, 4, 0, (_LOGO,), ((44, 0),)),
    Layer("fin_feuillage", 0x04FDDA, 2, 0x3000, ((0x05FDC3, 0x3000),), ((44, 0),)),
    Layer("generique_fond", 0x05EDA2, 4, 0, (_CREDITS,), ((14, 0), (8, 0x40))),
    Layer("generique_buu", 0x05EF23, 4, 0, (_CREDITS,), ((14, 0), (8, 0x40))),
    Layer("generique_heros", 0x03FC9A, 4, 0, (_CREDITS,), ((14, 0), (8, 0x40))),
)

# Composés d'après le code seul : jamais observés à l'écran pendant les essais.
UNSEEN_LAYERS = {"titre_suite", "intro_visages", "selection_3", "fin_logo", "fin_feuillage", "generique_heros"}

# Portraits : trois flux de tuiles 4 bits/pixel, quatre portraits par flux ; deux palettes de 16 couleurs par portrait.
PORTRAITS, PORTRAIT_PALETTES = (0x058000, 0x05ACBC, 0x05D42C), 0x038140
PORTRAIT_SIZE, PORTRAIT_STEP, PORTRAITS_PER_SHEET = (9, 11), 128, 4


def draw_map(words: list[int], width: int, tiles: dict[int, bytes], bpp: int, first: int = 0) -> Image:
    """Carte de mots « vhopppcc cccccccc ». `tiles` : numéro de première tuile -> données ; hors plage = vide."""
    image = Image(8 * width, 8 * (len(words) // width))
    ranges = sorted(((start, len(data) // (8 * bpp), data) for start, data in tiles.items()), reverse=True,
                    key=lambda r: r[0])
    for i, word in enumerate(words):
        number = (word & 0x3FF) + first
        found = next(((data, number - start) for start, count, data in ranges if start <= number < start + count), None)
        if found:
            image.draw(tile(found[0], found[1], bpp), 8 * (i % width), 8 * (i // width), (word >> 10 & 7) << bpp,
                       bool(word & 0x4000), bool(word & 0x8000))
    return image


class ScreenTables(GraphicsTables):
    def cgram(self, loads: tuple[tuple[int, int], ...]) -> list[int]:
        """Palette de 256 couleurs après ces chargements ; le reste est noir."""
        out = [0] * 256
        for number, offset in loads:
            colors = self.palette(number) if number < 0x8000 else [self.word(number + 2 * i) for i in range(16)]
            out[offset // 2:offset // 2 + len(colors)] = colors
        return out[:256]

    def layer(self, layer: Layer) -> tuple[Image, list[int]]:
        raw = self.lzss(layer.map)[layer.start:layer.start + 0x800]
        words = [raw[i] | raw[i + 1] << 8 for i in range(0, len(raw) - 1, 2)]
        words = words[:len(words) & ~31]
        if layer.front:
            words = [w if w & 0x2000 else 0x3FF for w in words]
        step = 4 * layer.bpp                  # mots de VRAM par tuile
        tiles = {(at - layer.base) // step: self.lzss(address) for address, at in layer.tiles}
        return draw_map(words, 32, tiles, layer.bpp), self.cgram(layer.palettes)

    def portrait(self, character: int, second: bool = False) -> tuple[Image, list[int]]:
        """Portrait de 72 × 88 pixels ; `second` : couleurs du joueur 2 quand les deux personnages sont identiques."""
        data = self.lzss(PORTRAITS[character // PORTRAITS_PER_SHEET])
        first, (width, height) = 1 + PORTRAIT_STEP * (character % PORTRAITS_PER_SHEET), PORTRAIT_SIZE
        image = draw_map([first + i for i in range(width * height)], width, {0: data}, 4)
        address = PORTRAIT_PALETTES + 0x40 * character + (0x20 if second else 0)
        return image, [self.word(address + 2 * i) for i in range(16)]
