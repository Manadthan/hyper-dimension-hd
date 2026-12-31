"""Désassemblage annoté. Le résultat dérive de la ROM : usage local uniquement, jamais dans Git."""
from __future__ import annotations

from snes import registers

from .opcodes import format_instruction
from .system import SystemAnalysis


def hex24(addr: int) -> str:
    return f"${addr >> 16:02X}:{addr & 0xFFFF:04X}"


def make_labels(a: SystemAnalysis, cpu: str) -> dict[int, str]:
    t = a.tracers[cpu]
    prefix = "" if cpu == "S-CPU" else "sa1_"
    labels = {target: f"{prefix}loc_{target:06X}" for targets in t.jumps.values() for target in targets}
    labels |= {addr: f"{prefix}sub_{addr:06X}" for addr in t.functions}
    labels |= {n["address"]: n["name"] for n in a.annotations.names if n["cpu"] == cpu}
    return {addr: name for addr, name in labels.items() if addr in t.sizes}


def instructions(a: SystemAnalysis, cpu: str):
    """(pc, octets) par adresse croissante ; la plus longue lecture si M/X diffère selon l'appelant."""
    t = a.tracers[cpu]
    for pc in sorted(t.sizes):
        off = a.bus.rom_offset(pc)
        yield pc, a.rom.data[off:off + max(t.sizes[pc])]


def write_listing(a: SystemAnalysis, cpu: str, path) -> None:
    t, labels = a.tracers[cpu], make_labels(a, cpu)
    notes: dict[int, list[str]] = {}
    for acc in a.accesses[cpu]:
        if acc.addr is not None:
            loc = a.bus.resolve(cpu, acc.addr)
            if loc.kind == "mmio":
                notes.setdefault(acc.pc, []).append(registers.name(loc.offset))
    for (pc, reason), level in t.unresolved.items():
        notes.setdefault(pc, []).append(f"NON RÉSOLU : {reason}")
    contexts: dict[int, set] = {}
    for _, pc, _, m, x in t.states:
        contexts.setdefault(pc, set()).add(f"{'?' if m is None else m}{'?' if x is None else x}")

    def name(target: int) -> str:
        return labels.get(target, f"${target:06X}")

    with open(path, "w", encoding="utf-8") as out:
        out.write(f"; Désassemblage {cpu} généré par tools/disassembler. Données dérivées de la ROM : ne pas diffuser.\n")
        out.write("; Colonnes : adresse, octets, drapeaux MX possibles, instruction ; registres et remarques\n")
        expected = None
        for pc, raw in instructions(a, cpu):
            if pc != expected:
                out.write("\n")
            expected = pc + len(raw)
            if pc in labels:
                fn = t.functions.get(pc)
                info = f"  ; {', '.join(sorted(fn.kinds))}, {len(fn.callers)} appel(s), {fn.confidence}" if fn else ""
                out.write(f"{labels[pc]}:{info}\n")
            note = f" ; {' | '.join(dict.fromkeys(notes[pc]))}" if pc in notes else ""
            out.write(f"  {hex24(pc)}  {raw.hex(' '):<11}  {'/'.join(sorted(contexts[pc])):<5}  "
                      f"{format_instruction(raw, pc, name)}{note}\n")
