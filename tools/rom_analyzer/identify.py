"""Identification : empreintes, en-tête, comparaison aux dumps répertoriés, différences entre versions."""
from __future__ import annotations

import json
from pathlib import Path

from snes.header import CartHeader, find_header
from snes.rom import RomImage, digests

_KNOWN = json.loads((Path(__file__).parent / "known_dumps.json").read_text(encoding="utf-8"))


def match_known(rom: RomImage, hashes: dict[str, str]) -> dict | None:
    for dump in _KNOWN["dumps"]:
        if dump["size"] == rom.size and all(dump[k].lower() == hashes[k].lower() for k in ("crc32", "md5", "sha1")):
            return dump
    return None


def identify(rom: RomImage) -> dict:
    header = find_header(rom)
    hashes = digests(rom.data)
    known = match_known(rom, hashes)
    return {
        "file": rom.path.name,
        "size": rom.size,
        "size_mbit": rom.size / 0x20000,
        "copier_header": bool(rom.copier_header),
        "hashes": hashes,
        "known_dump": known and {"name": known["name"], "reference": known["reference"], "source": _KNOWN["source"]},
        "warnings": list(rom.warnings),
        "header": {"location": header.location, "offset": header.offset, **header.fields},
        "header_candidates": [{"location": c.location, "offset": c.offset, "score": c.score, "evidence": c.evidence}
                              for c in header.candidates],
        "is_sa1": header.is_sa1,
    }


def compare(a: RomImage, b: RomImage, gap: int = 16) -> dict:
    """Plages d'octets différents ; deux plages séparées de moins de `gap` octets sont fusionnées."""
    size = min(a.size, b.size)
    ranges: list[list[int]] = []
    block = 0x1000
    for start in range(0, size, block):
        x, y = a.data[start:start + block], b.data[start:start + block]
        if x == y:
            continue
        for i, (p, q) in enumerate(zip(x, y), start):
            if p != q:
                if ranges and i - ranges[-1][1] <= gap:
                    ranges[-1][1] = i
                else:
                    ranges.append([i, i])
    ha, hb = find_header(a).fields, find_header(b).fields
    return {
        "sizes": [a.size, b.size],
        "identical": not ranges and a.size == b.size,
        "different_bytes": sum(p != q for p, q in zip(a.data, b.data)),
        "ranges": [{"start": s, "end": e} for s, e in ranges],
        "header_differences": {k: [ha[k], hb[k]] for k in ha if ha[k] != hb[k]},
    }
