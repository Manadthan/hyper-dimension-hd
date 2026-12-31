"""Réassemble avec asar tout le code désassemblé et le compare, octet par octet, à la ROM.

Un succès prouve que le désassemblage décrit exactement les octets de la ROM (mnémoniques,
modes, tailles, cibles de branchement). Il ne prouve pas que ces octets sont bien du code :
c'est le rôle des contrôles de cohérence du traceur.
"""
from __future__ import annotations

import os
import shutil
import subprocess
import tempfile
from pathlib import Path

from disassembler.listing import instructions, make_labels
from disassembler.opcodes import format_instruction
from disassembler.system import SystemAnalysis

REPO = Path(__file__).resolve().parents[2]


def find_asar() -> str | None:
    local = REPO / ".tools" / "bin" / "asar"
    return os.environ.get("ASAR") or (str(local) if local.exists() else shutil.which("asar"))


def assemble(source: str, size: int) -> bytes:
    """Assemble avec asar dans une image vierge de `size` octets."""
    asar = find_asar()
    if asar is None:
        raise RuntimeError("asar est absent : lancez scripts/bootstrap_tools.sh")
    with tempfile.TemporaryDirectory() as tmp:
        asm, out = Path(tmp, "in.asm"), Path(tmp, "out.bin")
        asm.write_text(source, encoding="utf-8")
        out.write_bytes(bytes(size))
        done = subprocess.run([asar, "--fix-checksum=off", "--no-title-check", str(asm), str(out)], capture_output=True, text=True,
                              errors="replace", timeout=120)
        if done.returncode:
            raise RuntimeError("asar : " + "\n".join((done.stderr or done.stdout).splitlines()[:12]))
        return out.read_bytes()[:size]


def source_for(a: SystemAnalysis, cpu: str, items: list[tuple[int, bytes]]) -> str:
    """Source asar : chaque suite d'instructions à son offset ROM, avec sa vraie adresse de base."""
    names = make_labels(a, cpu)
    placed = {pc for pc, _ in items}
    wanted: set[int] = set()

    def label(target: int) -> str:
        wanted.add(target)
        return names.get(target, f"addr_{target:06X}")

    body, expected = [], None
    for pc, raw in items:
        if pc != expected:
            body.append(f"org ${a.bus.rom_offset(pc):06X}\nbase ${pc:06X}")
        expected = pc + len(raw)
        body.append((pc, f"  {format_instruction(raw, pc, label)}"))
    lines = ["norom", "check bankcross off"]
    lines += [f"{label(t)} = ${t:06X}" for t in sorted(wanted - placed)]
    for item in body:
        if isinstance(item, str):
            lines.append(item)
            continue
        pc, text = item
        if pc in wanted:
            lines.append(f"{label(pc)}:")
        lines.append(text)
    return "\n".join(lines) + "\n"


def roundtrip(a: SystemAnalysis, cpu: str) -> tuple[int, list[int]]:
    """(nombre d'instructions vérifiées, offsets ROM différents)."""
    passes: list[list] = [[], []]  # les instructions chevauchantes sont assemblées séparément
    ends = [-1, -1]
    for pc, raw in instructions(a, cpu):
        slot = 0 if pc >= ends[0] else 1
        passes[slot].append((pc, raw))
        ends[slot] = pc + len(raw)
    bad, checked = [], 0
    for items in filter(None, passes):
        image = assemble(source_for(a, cpu, items), a.rom.size)
        for pc, raw in items:
            off = a.bus.rom_offset(pc)
            checked += 1
            if image[off:off + len(raw)] != raw:
                bad.append(off)
    return checked, bad


def run(a: SystemAnalysis) -> int:
    status = 0
    print()
    for cpu in a.tracers:
        checked, bad = roundtrip(a, cpu)
        print(f"{cpu:<6} {checked} instructions réassemblées, {len(bad)} différence(s)")
        for off in bad[:10]:
            print(f"       différence à l'offset 0x{off:06X}")
        status |= bool(bad)
    return status
