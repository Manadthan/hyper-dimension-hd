"""Textes du jeu : messages composés de numéros de glyphes, dessinés avec les deux polices de 16 × 16 pixels.

Un numéro désigne quatre tuiles : n, n+1, n+16 et n+17 des deux planches mises bout à bout ($02:8AAD). Aucune table
vers Unicode n'existe dans la ROM : les messages sont donc gardés en numéros et rendus en images.
"""
from __future__ import annotations

from functools import cached_property
from typing import NamedTuple

from snes.graphics import Image, tile

from .graphics import GraphicsTables
from .screens import FONT, FONT_KANJI

MESSAGES, MESSAGE_COUNT, MESSAGE_BANK = 0x068386, 122, 0x060000
PAUSE, NEW_PAGE, WAIT, END = 0xFFF0, 0xFFF4, 0xFFF8, 0xFFFF   # à partir de $FFF0, ce sont des commandes
QUOTES, QUOTE_BASE = 0x02BDFA, 0x4E             # message de victoire : table [gagnant][perdant]
TOURNAMENT_BASE = 0x70                          # message du vainqueur du tournoi, dans l'ordre de l'écran de sélection
_GLYPH = 16


class Message(NamedTuple):
    pages: list[list[int]]                      # glyphes de chaque page, dans l'ordre d'affichage ; 0 = espace
    columns: int


class TextTables(GraphicsTables):
    def message_words(self, number: int) -> list[int]:
        """Mots de 16 bits, commande de fin comprise."""
        address, out = MESSAGE_BANK | self.word(MESSAGES + 2 * number), []
        while not out or out[-1] < PAUSE or out[-1] in (PAUSE, NEW_PAGE, WAIT):
            out.append(self.word(address + 2 * len(out)))
        return out

    def message(self, number: int) -> Message:
        pages: list[list[int]] = [[]]
        for word in self.message_words(number):
            if word < PAUSE:
                pages[-1].append(word)
            elif word in (NEW_PAGE, WAIT):
                pages.append([])
        pages = [p for p in pages if p]
        return Message(pages, self.columns(number, max(map(len, pages))))

    @staticmethod
    def columns(number: int, longest: int) -> int:
        """Largeur du cadre, en glyphes ($02:EE2B) : 14 pour une citation, 10 pour le récit, 9 pour un dialogue.

        Les scènes de l'histoire ($02:DA7C) choisissent le récit pour les messages 1 et 15, et pour tous ceux dont une
        page dépasse les 36 glyphes d'un cadre de dialogue.
        """
        return 14 if number >= QUOTE_BASE else 10 if number in (1, 15) or longest > 36 else 9

    def quote(self, winner: int, loser: int) -> int:
        """Numéro du message de victoire."""
        return QUOTE_BASE + self.bytes(QUOTES + 10 * winner + loser, 1)[0]

    @cached_property
    def font(self) -> bytes:
        return self.lzss(FONT) + self.lzss(FONT_KANJI)

    def draw_glyph(self, image: Image, glyph: int, x: int, y: int) -> None:
        for i, step in enumerate((0, 1, 16, 17)):
            image.draw(tile(self.font, glyph + step, 2), x + 8 * (i & 1), y + 8 * (i >> 1))

    def page(self, glyphs: list[int], columns: int) -> Image:
        image = Image(_GLYPH * columns, _GLYPH * -(-len(glyphs) // columns))
        for i, glyph in enumerate(glyphs):
            if glyph:
                self.draw_glyph(image, glyph, _GLYPH * (i % columns), _GLYPH * (i // columns))
        return image
