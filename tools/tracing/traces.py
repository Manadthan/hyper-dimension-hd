"""Lecture des fichiers binaires de hd_trace et cumul de plusieurs scénarios.

Les adresses restent celles vues par le processeur, sauf les accès mémoire, ramenés par hd_trace à une adresse
canonique : WRAM en $7E-$7F, I-RAM en $00:3000, BW-RAM en $40, registres en banque $00.
"""
from __future__ import annotations

import struct
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from pathlib import Path
from typing import Iterator, NamedTuple

from snes.bus import MAIN, SA1

CPU = (MAIN, SA1)
SNAP_WRAM, SNAP_IRAM, SNAP_BWRAM = 0x2000, 0x800, 0x2000
_SNAP = 4 + SNAP_WRAM + SNAP_IRAM + SNAP_BWRAM


class Executed(NamedTuple):
    count: int
    modes: int   # bit n : exécutée avec M/X = n ; bits 4 à 7 : idem en mode émulation
    cycles: int  # horloge maître pour le S-CPU, cycles SA-1 (10,74 MHz) pour le SA-1


class Dma(NamedTuple):
    frame: int
    pc: int
    source: int
    dest: int
    size: int
    channel: int
    control: int
    target: int
    hdma: int


class Write(NamedTuple):
    clock: int   # horloge maître, 21,477 MHz
    frame: int
    pc: int
    addr: int
    cpu: str
    value: int
    line: int


@dataclass
class Trace:
    names: list[str] = field(default_factory=list)
    code: dict[tuple[str, int], Executed] = field(default_factory=dict)
    edges: Counter = field(default_factory=Counter)       # (cpu, origine, destination)
    interrupts: Counter = field(default_factory=Counter)  # (cpu, "IRQ" ou "NMI", destination)
    access: Counter = field(default_factory=Counter)      # (cpu, écriture, instruction, adresse canonique)
    rom_readers: dict[int, tuple[str, int]] = field(default_factory=dict)  # offset -> premier lecteur
    dma: list[Dma] = field(default_factory=list)

    def add(self, folder: Path) -> "Trace":
        self.names.append(folder.name)
        for cpu, modes, _, pc, count, _, cycles in struct.iter_unpack("<BBHIIIQ", (folder / "exec.bin").read_bytes()):
            key, old = (CPU[cpu], pc), Executed(0, 0, 0)
            old = self.code.get(key, old)
            self.code[key] = Executed(old.count + count, old.modes | modes, old.cycles + cycles)
        for key, count in struct.iter_unpack("<QI", (folder / "edges.bin").read_bytes()):
            cpu, kind = CPU[(key >> 60) - 1], key >> 56 & 15
            if kind:
                self.interrupts[cpu, ("", "IRQ", "NMI")[kind], key & 0xFFFFFF] += count
            else:
                self.edges[cpu, key >> 24 & 0xFFFFFF, key & 0xFFFFFF] += count
        for key, count in struct.iter_unpack("<QI", (folder / "access.bin").read_bytes()):
            self.access[CPU[(key >> 60) - 1], bool(key >> 56 & 15), key >> 24 & 0xFFFFFF, key & 0xFFFFFF] += count
        raw = (folder / "rom_reads.bin").read_bytes()
        for offset, (reader,) in enumerate(struct.iter_unpack("<I", raw)):
            if reader:
                self.rom_readers.setdefault(offset, (CPU[(reader >> 24) - 1], reader & 0xFFFFFF))
        self.dma += read_dma(folder)
        return self


def read_dma(folder: Path) -> list[Dma]:
    return [Dma(*r) for r in struct.iter_unpack("<IIIIHBBBBxx", (folder / "dma.bin").read_bytes())]


def read_watch(folder: Path) -> list[Write]:
    return [Write(clock, frame, pc, addr, CPU[cpu], value, line) for clock, frame, pc, addr, cpu, value, line
            in struct.iter_unpack("<QIIIBBH", (folder / "watch.bin").read_bytes())]


class Snapshot(NamedTuple):
    frame: int
    wram: bytes
    iram: bytes
    bwram: bytes

    def byte(self, addr: int) -> int:
        """Octet de WRAM basse ($0000-$1FFF) ou d'I-RAM ($3000-$37FF)."""
        return self.iram[addr - 0x3000] if addr >= 0x3000 else self.wram[addr]

    def word(self, addr: int) -> int:
        return self.byte(addr) | self.byte(addr + 1) << 8


def snapshots(folder: Path) -> Iterator[Snapshot]:
    with open(folder / "snap.bin", "rb") as f:
        while len(raw := f.read(_SNAP)) == _SNAP:
            a, b = 4 + SNAP_WRAM, 4 + SNAP_WRAM + SNAP_IRAM
            yield Snapshot(struct.unpack_from("<I", raw)[0], raw[4:a], raw[a:b], raw[b:])


def interruptions(folder: Path) -> list[tuple[int, int, bool]]:
    """(image, graine aléatoire à l'entrée, trame précédente pas finie) de chaque interruption d'affichage du S-CPU."""
    raw = struct.iter_unpack("<II", (folder / "interruptions.bin").read_bytes())
    return [(frame, state & 0xFFFF, bool(state >> 16)) for frame, state in raw]


_DUMP = (("wram", 0x20000), ("iram", 0x800), ("bwram", 0x2000), ("vram", 0x10000), ("cgram", 0x200), ("oam", 0x220),
         ("registers", 0x2300), ("aram", 0x10000), ("dsp", 0x80), ("ppu", 34))


class Dump:
    """Mémoires complètes à la fin d'une image (commande « dump »), avant l'interruption d'affichage suivante."""

    def __init__(self, path: Path):
        raw, start = path.read_bytes(), 0
        for name, size in _DUMP:
            setattr(self, name, raw[start:start + size])
            start += size
        if start != len(raw):
            raise ValueError(f"{path} : taille inattendue, à refaire avec le programme de trace actuel")

    wram: bytes
    iram: bytes
    bwram: bytes
    vram: bytes
    cgram: bytes
    oam: bytes
    registers: bytes
    aram: bytes
    dsp: bytes
    ppu: bytes

    def byte(self, addr: int) -> int:
        """WRAM basse ou I-RAM, comme `Snapshot.byte`."""
        return self.iram[addr - 0x3000] if 0x3000 <= addr < 0x3800 else self.wram[addr]

    def word(self, addr: int) -> int:
        return self.byte(addr) | self.byte(addr + 1) << 8

    def register(self, addr: int) -> int:
        """Dernière valeur écrite dans un registre $2100-$43FF."""
        return self.registers[addr - 0x2100]


def writers(trace: Trace) -> dict[int, dict[str, set[int]]]:
    """Adresse canonique -> processeur -> instructions qui y écrivent."""
    out: dict[int, dict[str, set[int]]] = defaultdict(lambda: defaultdict(set))
    for (cpu, write, pc, addr) in trace.access:
        if write:
            out[addr][cpu].add(pc)
    return out
