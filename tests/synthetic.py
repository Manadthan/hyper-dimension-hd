"""Petites ROM SA-1 fabriquées octet par octet, pour tester sans ROM commerciale."""
from __future__ import annotations

from pathlib import Path

from disassembler.annotations import Annotations
from disassembler.system import SystemAnalysis, analyze
from disassembler.tracer import HYPOTHESIS
from snes.header import find_header
from snes.rom import RomImage, snes_checksum

SIZE = 0x40000


def build(code: dict[int, str], *, size: int = SIZE, map_mode: int = 0x23, chipset: int = 0x34,
          vectors: dict[int, int] | None = None) -> bytearray:
    """`code` : adresse CPU (vue LoROM) -> octets hexadécimaux. RESET vaut $8000 par défaut."""
    data = bytearray(b"\xFF" * size)

    def put(addr: int, raw: bytes) -> None:
        off = (addr >> 16) << 15 | addr & 0x7FFF
        data[off:off + len(raw)] = raw

    put(0xFFB0, b"XXTEST" + bytes(10) + b"SYNTHETIC SA-1 TEST  "
        + bytes([map_mode, chipset, 0x08, 0x03, 0x00, 0x33, 0x00]))
    put(0xFFE0, bytes(0x20))
    for vector, target in ({0xFFFC: 0x8000} | (vectors or {})).items():
        put(vector, target.to_bytes(2, "little"))
    for addr, text in code.items():
        put(addr, bytes.fromhex(text))
    put(0xFFDC, b"\xFF\xFF\x00\x00")
    checksum = snes_checksum(data)
    put(0xFFDC, (checksum ^ 0xFFFF).to_bytes(2, "little") + checksum.to_bytes(2, "little"))
    return data


def image(data: bytes) -> RomImage:
    return RomImage(Path("synthetic.sfc"), b"", bytes(data))


def trace(code: dict[int, str], *, vectors=None, annotations: Annotations | None = None,
          last_level: str = HYPOTHESIS) -> SystemAnalysis:
    rom = image(build(code, vectors=vectors))
    return analyze(rom, find_header(rom), annotations=annotations, last_level=last_level)
