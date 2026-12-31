"""Confronte l'exécution observée à l'analyse statique : ce que l'une prédit, l'autre doit le montrer."""
from __future__ import annotations

from collections import defaultdict
from dataclasses import dataclass, field

from disassembler.opcodes import OPCODES, length
from disassembler.system import SystemAnalysis

from .traces import CPU, Trace

INDIRECT = {0x6C, 0x7C, 0xDC, 0xFC}
RETURNS = {0x60, 0x6B, 0x40}


@dataclass
class CpuComparison:
    static: int = 0                 # instructions connues de l'analyse statique
    executed: int = 0               # instructions distinctes exécutées en ROM
    confirmed: int = 0              # exécutées, connues, avec des largeurs de registres prévues
    unknown: dict[int, int] = field(default_factory=dict)     # pc -> modes : code absent de l'analyse
    width: dict[int, tuple] = field(default_factory=dict)     # pc -> (modes observés, modes prévus)
    outside_rom: list[int] = field(default_factory=list)
    jumps: int = 0                  # couples (origine, destination) de sauts indirects observés
    bad_jumps: list[tuple[int, int]] = field(default_factory=list)  # non prévus


def _expected_modes(states) -> dict[int, set[int]]:
    """pc -> combinaisons M/X prévues (4 et plus en mode émulation) ; un drapeau inconnu admet 0 et 1."""
    out: dict[int, set[int]] = defaultdict(set)
    for (_, pc, e, m, x) in states:
        for me in ((0, 1) if m is None else (m,)):
            for xe in ((0, 1) if x is None else (x,)):
                for ee in ((0, 1) if e is None else (e,)):
                    out[pc].add(4 * ee | me << 1 | xe)
    return out


def compare(a: SystemAnalysis, trace: Trace) -> dict[str, CpuComparison]:
    out = {}
    for cpu in CPU:
        t, c = a.tracers[cpu], CpuComparison()
        expected = _expected_modes(t.states)
        c.static = len(t.sizes)
        for (who, pc), run in trace.code.items():
            if who != cpu:
                continue
            if a.bus.rom_offset(pc) is None:
                c.outside_rom.append(pc)
                continue
            c.executed += 1
            seen = {i for i in range(8) if run.modes >> i & 1}
            if pc not in t.sizes:
                c.unknown[pc] = run.modes
            elif not seen <= expected[pc]:
                c.width[pc] = (seen, expected[pc])
            else:
                c.confirmed += 1
        known: dict[int, set[int]] = defaultdict(set)
        for (pc, _), d in t.dispatches.items():
            known[pc] |= d.targets
        for pc, targets in t.jumps.items():
            known[pc] |= set(targets)
        for (who, pc, target) in trace.edges:
            if who != cpu or (off := a.bus.rom_offset(pc)) is None or a.rom.data[off] not in INDIRECT:
                continue
            c.jumps += 1
            if target not in known[pc]:
                c.bad_jumps.append((pc, target))
        out[cpu] = c
    return out


def blocks(a: SystemAnalysis, unknown: dict[int, int]) -> list[tuple[int, int, int]]:
    """Regroupe les instructions inconnues contiguës : (début, fin incluse, nombre)."""
    out = []
    for pc in sorted(unknown):
        op = a.rom.data[a.bus.rom_offset(pc)]
        mode = next(i for i in range(8) if unknown[pc] >> i & 1)
        size = length(op, mode >> 1 & 1, mode & 1)
        if out and out[-1][1] + 1 == pc:
            out[-1] = (out[-1][0], pc + size - 1, out[-1][2] + 1)
        else:
            out.append((pc, pc + size - 1, 1))
    return out
