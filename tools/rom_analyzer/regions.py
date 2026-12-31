"""Cartographie de la ROM à partir de l'analyse : code, tables, remplissage, zones inconnues."""
from __future__ import annotations

import math
from collections import Counter
from collections.abc import Iterable

from disassembler.system import SystemAnalysis, byte_writes
from disassembler.tracer import LEVELS
from snes.bus import MAIN, SA1

FILL_MIN = 256
ENTROPY_BLOCK = 0x1000


def entropy(data: bytes) -> float:
    if not data:
        return 0.0
    n = len(data)
    return -sum(c / n * math.log2(c / n) for c in Counter(data).values())


def _runs(owner: list):
    start = 0
    for i in range(1, len(owner) + 1):
        if i == len(owner) or owner[i] != owner[start]:
            yield start, i, owner[start]
            start = i


def build_regions(a: SystemAnalysis, known: Iterable[tuple[int, int, str]] = ()) -> tuple[list[dict], list[dict]]:
    """Renvoie (régions de code, régions de données) ; ensemble, elles couvrent toute la ROM.

    `known` : (offset, taille, contenu) des données déjà identifiées (gamedata.coverage).
    """
    size, bus = a.rom.size, a.bus
    owner: list = [None] * size           # étiquette par octet
    first_pc: dict[int, int] = {}
    for cpu, t in a.tracers.items():
        for pc, sizes in t.sizes.items():
            off, level = bus.rom_offset(pc), t.confidence[pc]
            first_pc.setdefault(off, pc)
            for i in range(off, off + max(sizes)):
                old = owner[i]
                if old is None:
                    owner[i] = ("code", cpu, level)
                else:
                    who = old[1] if old[1] == cpu else "partagé"
                    owner[i] = ("code", who, max(old[2], level, key=LEVELS.index))
    base = a.header.offset
    for i in range(base, base + 0x50):
        if owner[i] is None:
            owner[i] = ("header", "En-tête interne et vecteurs", None)
    for cpu, t in a.tracers.items():
        for addr, table in t.tables.items():
            off = bus.rom_offset(addr)
            for i in range(off, off + len(table["entries"]) * table["width"]):
                if owner[i] is None:
                    owner[i] = ("pointer_table", f"${addr:06X}", table["confidence"])
    for start, length, kind in known:
        for i in range(start, start + length):
            if owner[i] is None:
                owner[i] = ("data", kind, None)
    data = a.rom.data
    pos = 0
    while pos < size:                     # longues suites d'un même octet
        end = pos + 1
        while end < size and data[end] == data[pos]:
            end += 1
        if end - pos >= FILL_MIN:
            for i in range(pos, end):
                if owner[i] is None:
                    owner[i] = ("fill", f"${data[pos]:02X}", None)
        pos = end

    code, other = [], []
    for start, end, tag in _runs(owner):
        region = {"rom_start": start, "rom_end": end - 1, "size": end - start}
        if tag and tag[0] == "code":
            code.append(region | {"address": first_pc.get(start, bus.canonical(start)), "cpu": tag[1],
                                  "confidence": tag[2]})
            continue
        region["address"] = bus.canonical(start)
        if tag is None:
            region |= {"kind": "unknown", "entropy": round(entropy(data[start:end]), 2)}
        else:
            region |= {"kind": tag[0], "detail": tag[1], "confidence": tag[2]}
            if tag[0] == "data":
                region |= {"kind": tag[1], "detail": None}
        other.append(region)
    return code, other


def data_references(a: SystemAnalysis) -> list[dict]:
    """Adresses de ROM lues directement par le code tracé : autant de débuts de données avérés."""
    refs: dict[int, dict] = {}
    for cpu, accesses in a.accesses.items():
        for acc in accesses:
            if acc.addr is None or not acc.read:
                continue
            off = a.bus.rom_offset(acc.addr)
            if off is None:
                continue
            r = refs.setdefault(off, {"address": acc.addr, "rom_offset": off, "cpus": set(), "readers": 0, "indexed": False})
            r["cpus"].add(cpu)
            r["readers"] += 1
            r["indexed"] |= acc.indexed
    return [r | {"cpus": sorted(r["cpus"])} for _, r in sorted(refs.items())]


def dma_transfers(a: SystemAnalysis) -> list[dict]:
    """Transferts DMA/HDMA du S-CPU dont source et destination sont écrites avec des constantes."""
    writes = byte_writes(a.bus, MAIN, a.accesses[MAIN], ("mmio",))
    out = []

    def near(reg: int, pc: int, reach: int = 48):
        c = [(abs(p - pc), v) for p, v in writes.get(("mmio", reg), []) if p >> 16 == pc >> 16 and abs(p - pc) <= reach]
        v = min(c, key=lambda t: t[0])[1] if c else None
        return v if isinstance(v, int) else None

    for ch in range(8):
        r = 0x4300 + ch * 16
        for pc, _ in writes.get(("mmio", r + 2), []):
            parts = [near(r + i, pc) for i in range(7)]
            if None in (parts[1], parts[2], parts[3], parts[4]):
                continue
            size = None if None in parts[5:7] else parts[5] | parts[6] << 8
            out.append({"pc": pc, "channel": ch, "source": parts[4] << 16 | parts[3] << 8 | parts[2],
                        "destination": 0x2100 | parts[1], "size": size})
    return sorted(out, key=lambda t: t["pc"])


def shared_iram(a: SystemAnalysis) -> list[dict]:
    """Cases d'I-RAM accédées directement par les deux processeurs (canal de communication)."""
    cells: dict[int, dict[str, set]] = {}
    for cpu, accesses in a.accesses.items():
        for acc in accesses:
            if acc.addr is None:
                continue
            loc = a.bus.resolve(cpu, acc.addr)
            if loc.kind == "iram":
                c = cells.setdefault(loc.offset, {})
                for flag, name in ((acc.read, "read"), (acc.write, "write")):
                    if flag:
                        c.setdefault(f"{cpu} {name}", set()).add(acc.pc)
    return [{"address": 0x3000 + off, **{k: len(v) for k, v in sorted(c.items())}} for off, c in sorted(cells.items())
            if any(k.startswith(MAIN) for k in c) and any(k.startswith(SA1) for k in c)]
