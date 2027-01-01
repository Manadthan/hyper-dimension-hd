"""Données sonores : blocs envoyés au processeur sonore, instruments, échantillons, voix et partitions.

Formats lus dans le pilote SPC700 du jeu et dans la banque $00 (docs/audio.md). `SoundTables.memory` reproduit les
envois du jeu ; elle est comparée à la mémoire sonore de l'émulateur par tests/regression/test_rendering.py.
"""
from __future__ import annotations

from typing import NamedTuple

from disassembler import spc700
from snes.brr import BLOCK, length

from .tables import GameTables

BLOCKS, BLOCK_COUNT = 0x00DC30, 36
SONG_BLOCKS, SONG_COUNT = 0x00DCA8, 21          # numéro de bloc de chaque morceau ; 0 = silence
SONG_BANKS = 0x0098D6                           # banque d'échantillons de chaque morceau (bloc 2, 3 ou 4)
FIGHTER_SOUNDS = 0x00DD48                       # par personnage : tables joueur 1, tables joueur 2, échantillons
FIGHTER_SAMPLES = (0x4000, 0x5600)              # adresse des échantillons du joueur 1 et du joueur 2
VOICES, VOICE_COUNT = 0x00DB98, 46
VOICE_BUFFER, VOICE_EFFECT = 0x3700, 0x36       # tampon des voix et effet sonore qui le joue
DRIVER, EFFECTS_BLOCK, SHARED_BANK = 0, 1, 3

# Dans la mémoire du processeur sonore.
DRIVER_START, DRIVER_END = 0x0800, 0x19BC
DIRECTORY, INSTRUMENTS = 0x1A00, 0x1AA0         # 4 et 6 octets par entrée
SONG_POINTERS, EFFECT_POINTERS = 0x1B90, 0x1B92
HANDLERS = ((0x1187, 32), (0x182C, 24))         # routines des commandes de partition $E0-$FF et des ordres $80-$97
VELOCITIES, GATES, PITCHES, SIZES = 0x0F91, 0x0FA1, 0x0F3F, 0x0F71

COMMANDS = {
    0xE0: "instrument", 0xE1: "panoramique", 0xE2: "glissement de panoramique", 0xE3: "vibrato", 0xE4: "fin de vibrato",
    0xE5: "volume général", 0xE6: "glissement de volume général", 0xE7: "tempo", 0xE8: "glissement de tempo",
    0xE9: "transposition générale", 0xEA: "transposition", 0xEB: "trémolo", 0xEC: "fin de trémolo", 0xED: "volume",
    0xEE: "glissement de volume", 0xEF: "répéter un passage", 0xF0: "montée du vibrato",
    0xF1: "glissement après la note", 0xF2: "glissement vers la note", 0xF3: "fin de glissement", 0xF4: "accord fin",
    0xF5: "écho", 0xF6: "fin d'écho", 0xF7: "réglage d'écho", 0xF8: "glissement d'écho", 0xF9: "glisser vers",
    0xFA: "première percussion", 0xFB: "sans relâchement", 0xFC: "bruit", 0xFD: "enveloppe", 0xFE: "échantillon direct",
    0xFF: "rien",
}


class Instrument(NamedTuple):
    sample: int
    adsr1: int
    adsr2: int
    gain: int
    pitch: float      # multiplicateur de hauteur


class Event(NamedTuple):
    """`kind` : note, tenue, silence, percussion ou nom d'une commande."""
    kind: str
    value: int | None = None
    ticks: int = 0
    gate: int = 0          # part de la durée jouée, sur 256
    velocity: int = 0
    data: bytes = b""


class Song(NamedTuple):
    patterns: list[list[int]]                    # huit adresses de piste par motif ; 0 = piste muette
    order: list[tuple[str, int, int]]            # ("motif", index, 0) ou ("répéter", position, nombre), 255 = sans fin
    tracks: dict[int, list[Event]]               # par adresse, passages répétés compris


class SoundTables(GameTables):
    def block_at(self, address: int) -> list[tuple[int, bytes]]:
        """Suite (longueur, destination, données) close par une longueur nulle."""
        out = []
        while size := self.word(address):
            out.append((self.word(address + 2), self.bytes(address + 4, size)))
            address += 4 + size
        return out

    def block(self, number: int) -> list[tuple[int, bytes]]:
        address = self._pointer(BLOCKS + 3 * number)
        return [] if address in (0, 0xFFFFFF) else self.block_at(address)

    def song_block(self, song: int) -> int:
        return self.bytes(SONG_BLOCKS + song, 1)[0]

    def song_bank(self, song: int) -> int:
        return self.bytes(SONG_BANKS + song, 1)[0]

    def fighter_sound(self, character: int, part: int) -> list[tuple[int, bytes]]:
        return self.block_at(self._pointer(FIGHTER_SOUNDS + 9 * character + 3 * part))

    def memory(self, song: int = 0, fighters: tuple[int, ...] = ()) -> bytearray:
        """64 Kio du processeur sonore après les envois du jeu ; `fighters` : joueur 1, puis joueur 2."""
        out = bytearray(0x10000)
        blocks = [*self.block(DRIVER), *self.block(SHARED_BANK), *self.block(EFFECTS_BLOCK),
                  *self.block(self.song_bank(song))]
        if song:
            blocks += self.block(self.song_block(song))
        for side, character in enumerate(fighters):
            blocks += self.fighter_sound(character, side)
            blocks += [(FIGHTER_SAMPLES[side], data) for _, data in self.fighter_sound(character, 2)]
        for at, data in blocks:
            out[at:at + len(data)] = data
        return out

    def voice(self, number: int) -> bytes:
        """Voix en flux : morceaux à la suite, chacun envoyé au même tampon pendant la lecture."""
        address, out = self._pointer(VOICES + 3 * number), b""
        while size := self.word(address):
            out += self.bytes(address + 2, size)
            address += 2 + size
        if len(out) % BLOCK:
            raise ValueError(f"voix {number} : taille inattendue")
        return out


def word(memory: bytes, at: int) -> int:
    return memory[at] | memory[at + 1] << 8


def instrument(memory: bytes, number: int) -> Instrument:
    e = memory[INSTRUMENTS + 6 * number:INSTRUMENTS + 6 * number + 6]
    return Instrument(e[0], e[1], e[2], e[3], e[4] + e[5] / 256)


def sample(memory: bytes, number: int) -> tuple[bytes, int]:
    """(blocs BRR, position de la boucle en octets) d'une entrée du répertoire."""
    start, loop = word(memory, DIRECTORY + 4 * number), word(memory, DIRECTORY + 4 * number + 2)
    return bytes(memory[start:start + length(memory, start)]), loop - start


def pitch(memory: bytes, note: int, multiplier: float = 1.0) -> float:
    """Registre de hauteur du DSP pour une note (0 = do le plus grave) ; $1000 = 32 000 valeurs par seconde."""
    octave, step = divmod(note, 12)
    return word(memory, PITCHES + 2 * step) / 2 ** (5 - octave) * multiplier


def track(memory: bytes, address: int, depth: int = 0) -> list[Event]:
    """Lit une piste jusqu'à son octet $00, comme le pilote."""
    out: list[Event] = []
    ticks, gate, velocity = 6, memory[GATES + 7], memory[VELOCITIES + 15]
    while True:
        code = memory[address]
        address += 1
        if code == 0:
            return out
        if code < 0x80:                            # durée, puis octet facultatif : relâchement et intensité
            ticks = code
            if memory[address] < 0x80:
                gate, velocity = memory[GATES + (memory[address] >> 4)], memory[VELOCITIES + (memory[address] & 15)]
                address += 1
        elif code < 0xC8:
            out.append(Event("note", code - 0x80, ticks, gate, velocity))
        elif code < 0xCA:
            out.append(Event("tenue" if code == 0xC8 else "silence", None, ticks, gate, velocity))
        elif code < 0xE0:
            out.append(Event("percussion", code - 0xCA, ticks, gate, velocity))
        else:
            size = memory[SIZES + code - 0xE0] - 1
            data = bytes(memory[address:address + size])
            address += size
            out.append(Event(COMMANDS[code], None, data=data))
            if code == 0xEF:
                if depth:
                    raise ValueError("passage répété dans un passage répété")
                track(memory, data[0] | data[1] << 8, depth + 1)


def song(memory: bytes, number: int = 1) -> Song:
    """Ordre des motifs et pistes du morceau chargé."""
    start = at = word(memory, SONG_POINTERS + 2 * (number - 1))
    order, patterns, addresses, positions = [], [], {}, {}
    while True:
        positions[at] = len(order)
        value = word(memory, at)
        at += 2
        if value == 0:
            break
        if value < 0x100:
            target = word(memory, at)
            at += 2
            if target not in positions:
                raise ValueError(f"répétition vers une adresse inconnue : ${target:04X}")
            order.append(("répéter", positions[target], value))
            if value == 0xFF:
                break
            continue
        if value not in addresses:
            addresses[value] = len(patterns)
            patterns.append([word(memory, value + 2 * i) for i in range(8)])
        order.append(("motif", addresses[value], 0))
    tracks = _tracks(memory, {a for p in patterns for a in p if a})
    return Song(patterns, order, tracks)


def effect(memory: bytes, number: int) -> dict[int, list[Event]]:
    """Pistes d'un effet sonore, de 1 à 127."""
    at, out = word(memory, EFFECT_POINTERS + 2 * (number - 1)), []
    while len(out) < 8 and (value := word(memory, at)) != 0x00FF:
        out.append(value)
        at += 2
    return _tracks(memory, {a for a in out if a})


def _tracks(memory: bytes, starts: set[int]) -> dict[int, list[Event]]:
    out, pending = {}, sorted(starts)
    while pending:
        address = pending.pop()
        if address not in out:
            out[address] = events = track(memory, address)
            pending += [e.data[0] | e.data[1] << 8 for e in events if e.kind == COMMANDS[0xEF]]
    return dict(sorted(out.items()))


def _handler_names(memory: bytes) -> dict[int, str]:
    names = {DRIVER_START: "driver_start"}
    for prefix, first, (table, count) in zip(("order", "seq"), (0x80, 0xE0), reversed(HANDLERS)):
        for i in range(count):
            names.setdefault(word(memory, table + 2 * i), f"{prefix}_{first + i:02X}")
    return names


def driver_code(memory: bytes) -> dict:
    """Instructions du pilote, par adresse."""
    return spc700.trace(memory, _handler_names(memory), DRIVER_START, DRIVER_END)


def driver_source(memory: bytes) -> tuple[str, int]:
    """Désassemblage du pilote en syntaxe asar, et nombre d'instructions. Les noms sont des noms de travail."""
    names = _handler_names(memory)
    code = spc700.trace(memory, names, DRIVER_START, DRIVER_END)
    return spc700.listing(memory, code, DRIVER_START, DRIVER_END, names), len(code)


_START_HOOK, _FREE = 0x088D, 0x19BC              # « call $13FA » de l'initialisation ; place libre après le pilote


def spc_file(memory: bytes, title: str, effect: int = 0) -> bytes:
    """Fichier .spc, lisible par les lecteurs de musique Super Famicom : pilote et données d'origine.

    Un lecteur n'a pas de 65C816 pour envoyer la commande « jouer le morceau 1 ». L'appel d'initialisation est donc
    détourné vers seize octets, écrits dans une zone libre, qui donnent cet ordre au pilote, et au besoin celui d'un effet.
    """
    ram = bytearray(memory)
    if ram[_START_HOOK:_START_HOOK + 3] != b"\x3F\xFA\x13" or any(ram[_FREE:_FREE + 16]):
        raise ValueError("pilote sonore inattendu")
    ram[_START_HOOK:_START_HOOK + 3] = b"\x3F" + _FREE.to_bytes(2, "little")
    ram[_FREE:_FREE + 16] = bytes.fromhex(f"3FFA13 E801 C410 C414 3FDF14 8F{effect:02X}18 6F")
    head = bytearray(b"SNES-SPC700 Sound File Data v0.30\x1A\x1A\x1A\x1E".ljust(0x100, b"\0"))
    head[0x25:0x2C] = bytes((0x00, 0x08, 0, 0, 0, 0, 0xEF))      # PC = $0800, registres à zéro
    head[0x2E:0x2E + 32] = title.encode("ascii", "replace")[:32].ljust(32, b"\0")
    dsp = bytearray(0x80)
    dsp[0x6C] = 0xE0                                             # état du DSP à la mise sous tension
    return bytes(head) + bytes(ram) + bytes(dsp) + bytes(0x80)
