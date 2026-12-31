"""Lecture des tables du jeu dans la ROM de l'utilisateur. Adresses relevées dans le code (docs/gameplay.md)."""
from __future__ import annotations

from typing import NamedTuple

from snes.bus import Sa1Bus
from snes.compression import decode_lz16, decode_lzss
from snes.rom import RomImage

# Numéro lu dans la structure de combattant (+$00) quand l'écran affiche ce personnage.
CHARACTERS = ("Goku", "Vegeta", "Gohan", "Gotenks", "Vegetto", "Piccolo", "Freezer", "Cell", "Mr. Buu", "Buu")

COMMAND_LIST_SIZE = 0x150    # par personnage : sol (+0), air (+$88), vol (+$C8)
FIRST_ATTACK_STATE = 0x90

# Projections et techniques scénarisées : leur routine donne elle-même le dégât, avant attaque et défense, à $0F:B321.
# (personnage, état de l'attaquant) -> dégât relevé dans le code. Les actions communes et les valeurs nulles sont omises.
SCRIPTED_DAMAGE = {
    (0, 0x9D): 40, (0, 0xAE): 118, (1, 0x9D): 40, (1, 0xB2): 150, (2, 0x9D): 40, (2, 0x9E): 40, (2, 0xA9): 32, (2, 0xD1): 32,
    (3, 0x9D): 40, (3, 0x9E): 40, (3, 0xA7): 40, (3, 0xB6): 120, (4, 0x9D): 34, (4, 0xA6): 42, (4, 0xB1): 127, (4, 0xCE): 42,
    (5, 0x9D): 40, (5, 0xA4): 130, (5, 0xBA): 20, (5, 0xBF): 40, (5, 0xD3): 20, (5, 0xD9): 40, (6, 0x9E): 40, (6, 0xAA): 40,
    (7, 0x9D): 40, (7, 0xA6): 43, (8, 0x9D): 40, (8, 0xB1): 130, (9, 0x9D): 58, (9, 0xB8): 100,
}


class Move(NamedTuple):
    """Données d'un coup : les trois premiers octets sont des bits de réaction, encore à détailler."""
    reaction: tuple[int, int, int]
    damage: int
    stun: int


class GameTables:
    def __init__(self, rom: RomImage):
        self.rom, self.bus = rom, Sa1Bus(len(rom.data))

    def bytes(self, addr: int, count: int) -> bytes:
        off = self.bus.rom_offset(addr)
        if off is None:
            raise ValueError(f"${addr:06X} n'est pas en ROM")
        return self.rom.data[off:off + count]

    def word(self, addr: int) -> int:
        return int.from_bytes(self.bytes(addr, 2), "little")

    def _move(self, addr: int) -> Move:
        a, b, c, damage, stun = self.bytes(addr, 5)
        return Move((a, b, c), damage, stun)

    def attack(self, character: int, state: int, phase: int) -> Move:
        """Même recherche que $0D:D7E5 : la première entrée dont la borne de phase atteint `phase`."""
        table = 0x3D0000 | self.word(0x3D8000 + 2 * character)
        addr = 0x3D0000 | self.word(table + 2 * (state - FIRST_ATTACK_STATE))
        while (limit := self.bytes(addr, 1)[0]) != 0xFF and limit < phase:
            addr += 6
        return self._move(addr + 1)

    def projectile(self, kind: int, number: int) -> Move:
        """Table $3D:9624, lue par $0D:D1DA pour les objets de $3300."""
        table = 0x3D0000 | self.word(0x3D9624 + 2 * (kind & 15))
        return self._move(0x3D0000 | self.word(table + 2 * number))

    def technique_cost(self, character: int, state: int) -> int:
        """Ki payé pour lancer `state` : listes de $3D:9EEF, entrées de 8 octets (3 de conditions, coût, manipulation, état...)."""
        start = 0x3D9EEF + self.word(0x0DF5CF + 2 * character)
        entries = self.bytes(start, COMMAND_LIST_SIZE)
        return max((entries[i + 3] for i in range(0, COMMAND_LIST_SIZE, 8) if entries[i + 5] == state), default=0)

    def _pointer(self, addr: int) -> int:
        return int.from_bytes(self.bytes(addr, 3), "little")

    def fighter_image(self, resource: int) -> bytes:
        """Graphismes d'une image de combattant : entrée de $08:8000 (11 octets), format de la commande 13."""
        return decode_lz16(self.bytes(self._pointer(0x088000 + 11 * resource), 0x8000))[0]

    def lzss(self, addr: int) -> bytes:
        return decode_lzss(self.bytes(addr, 0x8000))[0]


def guarded_damage(move: Move) -> int:
    """$0D:CFD1 : un coup bloqué coûte 1/16 ou 1/8 de sa valeur, sans attaque ni défense, ou rien."""
    flags = move.reaction[2]
    return move.damage >> 4 if flags & 0x40 else move.damage >> 3 if flags & 0x20 else 0


def damage(move_damage: int, attack: int, defense: int) -> int:
    """$0D:D12E, hors entraînement : somme sur 16 bits ; un résultat négatif vaut 0, sinon l'octet bas est gardé."""
    return max(0, move_damage + attack - defense) & 0xFF
