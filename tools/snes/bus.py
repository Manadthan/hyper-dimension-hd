"""Bus mémoire d'une cartouche SA-1, vu par chacun des deux processeurs.

Sources recoupées : ares (sfc/coprocessor/sa1), snes9x (Map_SA1LoROMMap), asar (sa1rom),
wiki.superfamicom.org/sa-1-registers. Voir docs/memory_map.md. La version C équivalente est
decomp/memory/sa1_bus.c ; les tests comparent les deux sur tout l'espace 24 bits.
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import NamedTuple, Optional

MAIN = "S-CPU"
SA1 = "SA-1"
CPUS = (MAIN, SA1)
MMC_RESET = (0x00, 0x01, 0x02, 0x03)  # CXB, DXB, EXB, FXB à la mise sous tension


class Location(NamedTuple):
    kind: str               # rom, wram, iram, bwram, bwram_window, bwram_bitmap, mmio, open
    offset: Optional[int]   # position dans la mémoire visée ; None si elle dépend d'un registre


_OPEN = Location("open", None)
_WINDOW = Location("bwram_window", None)  # bloc choisi par BMAPS ($2224) / BMAP ($2225)


def mirror(address: int, size: int) -> int:
    """Adresse effective dans une puce de `size` octets lorsque `address` dépasse sa taille."""
    if size <= 0:
        raise ValueError("taille nulle")
    base, mask = 0, 1 << 23
    while address >= size:
        while not address & mask:
            mask >>= 1
        address -= mask
        if size > mask:
            size -= mask
            base += mask
        mask >>= 1
    return base + address


@dataclass(frozen=True)
class Sa1Bus:
    rom_size: int
    mmc: tuple[int, int, int, int] = MMC_RESET

    def rom_offset(self, addr: int) -> Optional[int]:
        """Offset ROM d'une adresse 24 bits (identique pour les deux CPU), ou None."""
        bank = addr >> 16
        if addr & 0x408000 == 0x008000:      # $00-3F/$80-BF:8000-FFFF, vue « LoROM »
            linear = (bank & 0x80) << 14 | (bank & 0x3F) << 15 | addr & 0x7FFF
            reg = self.mmc[linear >> 20]
            if reg & 0x80:                   # bit 7 : la fenêtre LoROM suit aussi le registre
                linear = (reg & 7) << 20 | linear & 0xFFFFF
        elif bank >= 0xC0:                   # $C0-FF:0000-FFFF, vue « HiROM »
            linear = (self.mmc[bank >> 4 & 3] & 7) << 20 | addr & 0xFFFFF
        else:
            return None
        return mirror(linear, self.rom_size)

    def resolve(self, cpu: str, addr: int) -> Location:
        off = self.rom_offset(addr)
        if off is not None:
            return Location("rom", off)
        bank, low = addr >> 16, addr & 0xFFFF
        if not bank & 0x40:  # $00-3F, $80-BF, moitié basse
            if 0x2200 <= low < 0x2400:
                return Location("mmio", low)
            if 0x3000 <= low < 0x3800:
                return Location("iram", low & 0x7FF)
            if low >= 0x6000:
                return _WINDOW
            if cpu == SA1:
                return Location("iram", low) if low < 0x800 else _OPEN
            if low < 0x2000:
                return Location("wram", low)
            if 0x2100 <= low < 0x2200 or 0x4000 <= low < 0x4400:
                return Location("mmio", low)
            return _OPEN
        if cpu == MAIN:
            if bank in (0x7E, 0x7F):
                return Location("wram", addr & 0x1FFFF)
            return Location("bwram", addr & 0xFFFFF) if bank < 0x50 else _OPEN
        if bank < 0x60:
            return Location("bwram", addr & 0xFFFFF)
        return Location("bwram_bitmap", addr & 0xFFFFF) if bank < 0x70 else _OPEN

    def canonical(self, offset: int) -> int:
        """Adresse CPU usuelle d'un offset ROM avec le mapping de mise sous tension."""
        return (offset >> 21) << 23 | (offset >> 15 & 0x3F) << 16 | 0x8000 | offset & 0x7FFF
