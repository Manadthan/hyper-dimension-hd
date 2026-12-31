"""Rattache l'exécution observée aux routines : appels, cycles, premier appelant."""
from __future__ import annotations

from bisect import bisect_right
from collections import defaultdict
from dataclasses import dataclass, field

from disassembler.listing import make_labels
from disassembler.system import SystemAnalysis

from .traces import CPU, Trace


@dataclass
class Routine:
    cpu: str
    address: int
    name: str
    named: bool              # nom de travail justifié dans decomp/annotations.json
    instructions: int = 0    # instructions statiques
    executed: int = 0        # dont observées
    calls: int = 0
    cycles: int = 0          # hors sous-routines
    callers: set[int] = field(default_factory=set)   # routines appelantes observées


def entries(a: SystemAnalysis, cpu: str) -> set[int]:
    """Débuts de routines : cibles d'appels, et cibles d'aiguillages (modes, états, commandes) atteintes par un saut."""
    t = a.tracers[cpu]
    return set(t.functions) | {pc for d in t.dispatches.values() for pc in d.targets if pc in t.sizes}


def owners(a: SystemAnalysis, cpu: str) -> dict[int, int]:
    """Instruction -> routine : le début le plus proche avant elle, parmi ceux que le même appel peut atteindre."""
    funcs: dict[int, set[int]] = defaultdict(set)
    for (func, pc, *_) in a.tracers[cpu].states:
        funcs[pc].add(func[0])
    starts, out = sorted(entries(a, cpu)), {}
    for pc, fs in funcs.items():
        i = bisect_right(starts, pc) - 1
        while i >= 0 and not funcs[starts[i]] & fs:
            i -= 1
        out[pc] = starts[i] if i >= 0 else min(fs)
    return out


def routines(a: SystemAnalysis, trace: Trace) -> dict[tuple[str, int], Routine]:
    out: dict[tuple[str, int], Routine] = {}
    for cpu in CPU:
        owner, labels = owners(a, cpu), make_labels(a, cpu)
        named = {n["address"] for n in a.annotations.names if n["cpu"] == cpu}
        for addr in entries(a, cpu):
            out[cpu, addr] = Routine(cpu, addr, labels.get(addr, f"{addr:06X}"), addr in named)
        for pc, func in owner.items():
            r = out[cpu, func]
            r.instructions += 1
            if run := trace.code.get((cpu, pc)):
                r.executed += 1
                r.cycles += run.cycles
        for (who, pc, target), count in trace.edges.items():
            if who == cpu and (cpu, target) in out and pc in owner:
                r = out[cpu, target]
                r.calls += count
                r.callers.add(owner[pc])
        for (who, _, target), count in trace.interrupts.items():
            if who == cpu and (cpu, target) in out:
                out[cpu, target].calls += count
    return out


