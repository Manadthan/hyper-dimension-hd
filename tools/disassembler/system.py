"""Analyse conjointe du S-CPU et du SA-1.

Le SA-1 n'a pas de vecteurs en ROM : son point de départ est écrit par le S-CPU dans
$2203-$2208. On trace donc le S-CPU, on relève ces écritures, on trace le SA-1, et on
recommence tant qu'il y a du nouveau. Les pointeurs de saut placés en I-RAM ou BW-RAM peuvent
être écrits par l'un et lus par l'autre : leurs écritures sont mises en commun.
"""
from __future__ import annotations

from dataclasses import dataclass, field

from snes.bus import MAIN, MMC_RESET, SA1, Sa1Bus
from snes.header import CartHeader
from snes.rom import RomImage

from .annotations import Annotations
from .opcodes import OPCODES
from .tracer import (DEDUCED, HYPOTHESIS, LEVELS, TRACED, Access, CellSource, Dispatch, RomByte, RomWord, State,
                     TableSource, Tracer, interrupt_state, join_word, reset_state)

# registre bas du vecteur -> (processeur concerné, nom)
VECTOR_REGISTERS = {0x2203: (SA1, "RESET"), 0x2205: (SA1, "NMI"), 0x2207: (SA1, "IRQ"),
                    0x220C: (MAIN, "NMI (SA-1 $220C)"), 0x220E: (MAIN, "IRQ (SA-1 $220E)")}
MMC_REGISTERS = (0x2220, 0x2221, 0x2222, 0x2223)
# Instructions sans effet sur les interruptions : tant que le mode émulation n'exécute rien
# d'autre après RESET (I = 1, NMI coupée), ses vecteurs d'interruption sont inatteignables.
_HARMLESS = frozenset("clc sec cld sei xce rep sep nop".split())
_NEAR = 24  # distance maximale (octets de code) entre les écritures des octets d'un même pointeur


@dataclass
class DynamicVector:
    cpu: str
    name: str
    register: int
    address: int
    written_at: list[int]
    written_by: str


@dataclass
class SystemAnalysis:
    rom: RomImage
    header: CartHeader
    bus: Sa1Bus
    tracers: dict[str, Tracer]
    annotations: Annotations
    dynamic_vectors: list[DynamicVector] = field(default_factory=list)
    skipped_vectors: dict[str, str] = field(default_factory=dict)
    accesses: dict[str, list[Access]] = field(default_factory=dict)
    mmc_writes: dict[int, dict] = field(default_factory=dict)


def byte_writes(bus: Sa1Bus, cpu: str, accesses: list[Access], kinds) -> dict[tuple, list]:
    """(mémoire, offset) -> [(pc, octet abstrait)] ; une écriture 16 bits touche deux cases."""
    out: dict[tuple, list] = {}
    for a in accesses:
        if a.write and a.addr is not None and not a.indexed:
            loc = bus.resolve(cpu, a.addr)
            if loc.kind in kinds and loc.offset is not None:
                for i in range(a.size or 1):
                    out.setdefault((loc.kind, loc.offset + i), []).append((a.pc, a.value[i]))
    return out


def _nearest(writes: list, pc: int):
    """Octet écrit au plus près de `pc` (même banque), pour recomposer un pointeur."""
    near = [(abs(p - pc), p, b) for p, b in writes if p >> 16 == pc >> 16 and abs(p - pc) <= _NEAR]
    return min(near, key=lambda t: t[:2])[2] if near else None


class _Analyzer:
    def __init__(self, rom: RomImage, header: CartHeader, mmc, annotations: Annotations):
        self.bus = Sa1Bus(rom.size, mmc)
        self.tracers = {cpu: Tracer(rom.data, self.bus, cpu) for cpu in (MAIN, SA1)}
        self.result = SystemAnalysis(rom, header, self.bus, self.tracers, annotations)
        self.header, self.annotations = header, annotations
        self._annotated_entries = {(a["cpu"], a["address"]) for a in annotations.entries}
        self._annotated_dispatches: dict[tuple, list[TableSource]] = {}
        self._accesses: dict[str, tuple[int, list[Access]]] = {}

    def run(self, last_level: str) -> SystemAnalysis:
        for a in self.annotations.switches:
            self.tracers[a["cpu"]].inline_switches.add(a["address"])
        self._static_vectors()
        for level in LEVELS[:LEVELS.index(last_level) + 1]:
            for t in self.tracers.values():
                t.level = level
            if level == DEDUCED:
                self._apply_annotations()
            while self._advance(level):
                pass
        r = self.result
        for cpu in self.tracers:
            r.accesses[cpu] = self._acc(cpu)
            writes = byte_writes(self.bus, cpu, r.accesses[cpu], ("mmio",))
            for reg in MMC_REGISTERS:
                for pc, val in writes.get(("mmio", reg), []):
                    r.mmc_writes.setdefault(reg, {})[pc] = val if isinstance(val, int) else None
        return r

    def _acc(self, cpu: str) -> list[Access]:
        steps = self.tracers[cpu].steps
        cached = self._accesses.get(cpu)
        if cached is None or cached[0] != steps:
            cached = self._accesses[cpu] = (steps, self.tracers[cpu].accesses())
        return cached[1]

    def _static_vectors(self) -> None:
        main, vectors = self.tracers[MAIN], self.header.vectors
        main.add_entry(vectors["emulation"]["RESET"], reset_state(), "vecteur RESET")
        leaves_emulation = all(
            OPCODES[self.result.rom.data[self.bus.rom_offset(pc)]].mnemonic in _HARMLESS
            for (_, pc, e, _, _) in main.states if e != 0)
        for mode, table in vectors.items():
            for name, addr in table.items():
                label = f"{name} ({mode})"
                if name == "RESET":
                    continue
                if self.bus.rom_offset(addr) is None:
                    self.result.skipped_vectors[label] = "non renseigné ou hors ROM"
                elif mode == "emulation" and leaves_emulation:
                    self.result.skipped_vectors[label] = "inatteignable : le mode émulation est quitté dès RESET"
                elif (MAIN, addr) in self._annotated_entries:
                    self.result.skipped_vectors[label] = "suivi avec l'état fourni par annotation"
                else:
                    main.add_entry(addr, interrupt_state(mode == "emulation"), f"vecteur {label}")

    def _advance(self, level: str) -> bool:
        progress = self._dynamic_vectors()
        if level != TRACED:
            progress |= self._dispatches()
        if level == HYPOTHESIS and not progress:
            for t in self.tracers.values():
                progress |= t.assume_returns()
        return progress

    # Vecteurs écrits dans les registres du SA-1
    def _dynamic_vectors(self) -> bool:
        progress = False
        for writer in self.tracers:
            writes = byte_writes(self.bus, writer, self._acc(writer), ("mmio",))
            for reg, (cpu, name) in VECTOR_REGISTERS.items():
                for pc, lo in writes.get(("mmio", reg), []):
                    addr = join_word(lo, _nearest(writes.get(("mmio", reg + 1), []), pc))
                    if not isinstance(addr, int):
                        continue
                    known = next((v for v in self.result.dynamic_vectors
                                  if (v.register, v.address, v.written_by) == (reg, addr, writer)), None)
                    if known:
                        if pc not in known.written_at:
                            known.written_at.append(pc)
                        continue
                    progress = True
                    self.result.dynamic_vectors.append(DynamicVector(cpu, name, reg, addr, [pc], writer))
                    if self.bus.rom_offset(addr) is not None and (cpu, addr) not in self._annotated_entries:
                        state = reset_state() if name == "RESET" else interrupt_state(False)
                        self.tracers[cpu].add_entry(addr, state, f"vecteur {name} (écrit par {writer})")
        return progress

    def _dispatches(self) -> bool:
        cells: dict[tuple, list] = {}
        for cpu in self.tracers:
            for key, items in byte_writes(self.bus, cpu, self._acc(cpu), ("wram", "iram", "bwram")).items():
                cells.setdefault(key, []).extend(items)
        progress = False
        for t in self.tracers.values():
            # Une case de RAM temporaire sert à plusieurs aiguillages : la provenance locale prime.
            resolved = {pc for pc, source in t.dispatches if isinstance(source, TableSource)}
            for d in list(t.dispatches.values()):
                annotated = self._annotated_dispatches.get((t.cpu, d.pc))
                if annotated:
                    for table in annotated:
                        progress |= t.follow_table(d, table)
                    continue
                if isinstance(d.source, TableSource):
                    progress |= t.follow_table(d, d.source)
                    continue
                if d.pc in resolved:
                    continue
                constants, tables = self._cell_values(cells, d)
                progress |= t.follow(d, sorted(constants), "pointeur en RAM")
                for table in sorted(tables):
                    progress |= t.follow_table(d, table)
        return progress

    def _cell_values(self, cells: dict, d: Dispatch) -> tuple[set[int], set[TableSource]]:
        """Valeurs que peut prendre un pointeur en RAM, d'après toutes les écritures connues."""
        src: CellSource = d.source
        constants, tables = set(), set()
        for pc, lo in cells.get((src.kind, src.offset), []):
            word = join_word(lo, _nearest(cells.get((src.kind, src.offset + 1), []), pc))
            bank = d.pc >> 16
            if src.width == 3:
                bank = _nearest(cells.get((src.kind, src.offset + 2), []), pc)
            if isinstance(word, int) and isinstance(bank, int):
                constants.add(bank << 16 | word)
            elif isinstance(word, RomWord):
                if src.width == 2:
                    tables.add(TableSource(word.addr, 2, 0))
                elif bank == RomByte(word.addr + 2):
                    tables.add(TableSource(word.addr, 3, 0))
        return constants, tables

    def _apply_annotations(self) -> None:
        for a in self.annotations.tables:
            self.tracers[a["cpu"]].annotate_table(a["address"], a["width"], a["count"], a.get("adjust", 0))
            for site in a.get("sites", []):
                key = (a["cpu"], int(site.replace(":", ""), 16))
                self._annotated_dispatches.setdefault(key, []).append(
                    TableSource(a["address"], a["width"], a.get("adjust", 0)))
        for a in self.annotations.entries:
            state = State(a.get("e", 0), a.get("m"), a.get("x"), None, None, None, None, None,
                          a.get("dp"), a.get("db"), ())
            self.tracers[a["cpu"]].add_entry(a["address"], state, "annotation")


def analyze(rom: RomImage, header: CartHeader, mmc=MMC_RESET, annotations: Annotations | None = None,
            last_level: str = HYPOTHESIS) -> SystemAnalysis:
    if not header.is_sa1:
        raise ValueError("Le traçage ne prend en charge que les cartouches SA-1.")
    return _Analyzer(rom, header, mmc, annotations or Annotations()).run(last_level)
