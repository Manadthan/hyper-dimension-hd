"""Scripts d'animation des combattants, lus comme le fait la routine $01:85FD.

Un script est une suite de commandes ; `Frame` est la seule qui dure. À chaque trame, le jeu relit le script depuis
le début et cherche la commande qui correspond au temps écoulé : les autres commandes sont donc rejouées, sauf les
sons et les objets, qu'un compteur limite à un seul déclenchement.
"""
from __future__ import annotations

from typing import NamedTuple

from .tables import CHARACTERS, GameTables

ANIMATIONS = 0x0188DE      # un pointeur de 3 octets par personnage
STATES = 256
KEEP = 0xEEEE              # garde l'image précédente
_WORD = 2


class Frame(NamedTuple):
    duration: int          # trames
    image: int | None      # None : image inchangée


class Wait(NamedTuple):
    """Montre `image` jusqu'à ce que le code du coup porte son signal ($4B) au-delà de `signal`."""
    signal: int
    image: int


class Attributes(NamedTuple):
    """Retournements ajoutés à l'orientation : $40 horizontal, $80 vertical."""
    flip: int


class Offset(NamedTuple):
    """Décalage du dessin, X positif vers l'avant. Les rectangles de collision ne bougent pas."""
    x: int
    y: int


class Flags(NamedTuple):
    value: int             # recopié dans le champ $96


class Spawn(NamedTuple):
    """Crée un objet : `order` est son rang dans le script, `data` l'objet de 14 octets, position relative."""
    order: int
    data: bytes


class Beam(NamedTuple):
    """Prépare un rayon : genre, position relative, deux paramètres."""
    order: int
    kind: int
    x: int
    y: int
    a: int
    b: int


class Sound(NamedTuple):
    order: int
    number: int


class Voice(NamedTuple):
    """Échantillon envoyé pendant le combat ($00:DE9F)."""
    order: int
    number: int


class OpponentImages(NamedTuple):
    """Projection : par personnage adverse, l'adresse d'une copie de la suite du script avec les images de la victime.

    Le jeu y lit l'image au même décalage que dans le script de l'attaquant, ces 21 octets en moins ($01:86D7) ; voir `opponent_images`.
    """
    lists: tuple[int, ...]


class End(NamedTuple):
    loops: bool            # vrai : le temps repart de zéro ; faux : la dernière image reste


Command = Frame | Wait | Attributes | Offset | Flags | Spawn | Beam | Sound | Voice | OpponentImages | End


class AnimationError(ValueError):
    pass


def _signed(raw: bytes) -> int:
    return int.from_bytes(raw, "little", signed=True)


def decode(data: bytes) -> tuple[list[Command], int]:
    """Rend (commandes, octets lus)."""
    out: list[Command] = []
    i = 0

    def take(count: int) -> bytes:
        nonlocal i
        if i + count > len(data):
            raise AnimationError("script tronqué")
        i += count
        return data[i - count:i]

    while True:
        op = take(1)[0]
        if op in (0x00, 0x90):
            out.append(End(op == 0))
            return out, i
        if op < 0x80:
            image = int.from_bytes(take(_WORD), "little")
            out.append(Frame(op, None if image == KEEP else image))
        elif op == 0x80:
            raw = take(_WORD * len(CHARACTERS))
            out.append(OpponentImages(tuple(raw[k] | raw[k + 1] << 8 for k in range(0, len(raw), _WORD))))
        elif op == 0xA0:
            out.append(Sound(*take(2)))
        elif op == 0xA1:
            out.append(Voice(*take(2)))
        elif op == 0xB0:
            out.append(Spawn(take(1)[0], take(14)))
        elif op == 0xB1:
            order, kind = take(2)
            out.append(Beam(order, kind, _signed(take(_WORD)), _signed(take(_WORD)), *take(2)))
        elif op == 0xC0:
            out.append(Flags(take(1)[0]))
        elif op == 0xD0:
            out.append(Offset(_signed(take(_WORD)), _signed(take(_WORD))))
        elif op == 0xE0:
            out.append(Attributes(take(1)[0]))
        elif op >= 0xF0:
            out.append(Wait(op, int.from_bytes(take(_WORD), "little")))
        else:
            raise AnimationError(f"commande inconnue ${op:02X}")


SIZES = {Frame: 3, Wait: 3, Attributes: 2, Offset: 5, Flags: 2, Spawn: 16, Beam: 9, Sound: 3, Voice: 3, OpponentImages: 21,
         End: 1}           # octets de chaque commande, code compris


class AnimationTables(GameTables):
    def animation_set(self, character: int) -> int:
        return self._pointer(ANIMATIONS + 3 * character)

    def animation_address(self, character: int, state: int) -> int:
        table = self.animation_set(character)
        return table & 0xFF0000 | self.word(table + 2 * state)

    def animation(self, character: int, state: int) -> list[Command]:
        return decode(self.bytes(self.animation_address(character, state), 0x400))[0]

    def opponent_images(self, character: int, state: int) -> list[list[int | None]]:
        """Images imposées à la victime : une liste par personnage, un élément par `Frame` du script.

        None : la victime garde son image, parce que l'attaquant garde la sienne. Un `Wait` ne la change pas non plus
        ($01:86F0). Rend une liste vide si l'état n'impose rien.

        Piccolo, état $D8, est le seul script où la commande n'est pas la première : le code lirait 9 octets trop loin.
        Dans l'essai où cet état a été forcé, le jeu passe à $D9 pendant l'attente qui précède ; la liste est ignorée ici.
        """
        first, *others = self.animation(character, state)
        if not isinstance(first, OpponentImages):
            return []
        bank = self.animation_address(character, state) & 0xFF0000
        out: list[list[int | None]] = [[] for _ in first.lists]
        at = 0                                                   # décalage dans la copie
        for command in others:
            if isinstance(command, Frame):
                for images, address in zip(out, first.lists):
                    images.append(None if command.image is None else self.word(bank | address + at + 1))
            at += SIZES[type(command)]
        return out
