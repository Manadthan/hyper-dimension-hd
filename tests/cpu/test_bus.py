"""Bus mémoire : cas connus, comparaison Python / C, et comparaison avec le mapping d'asar."""
import os
import subprocess

import pytest

from snes.bus import MAIN, MMC_RESET, SA1, Location, Sa1Bus, mirror
from verification.roundtrip import assemble, find_asar

ROM_24M = 0x300000


@pytest.mark.parametrize("cpu, address, expected", [
    (MAIN, 0x008000, Location("rom", 0x000000)), (SA1, 0x008000, Location("rom", 0x000000)),
    (MAIN, 0x2A8E4B, Location("rom", 0x150E4B)), (MAIN, 0x808000, Location("rom", 0x200000)),
    (MAIN, 0xC01234, Location("rom", 0x001234)), (MAIN, 0xE00000, Location("rom", 0x200000)),
    (MAIN, 0xF00000, Location("rom", 0x200000)),  # au-delà de 24 Mbit : miroir des 8 derniers
    (MAIN, 0x000064, Location("wram", 0x64)), (SA1, 0x000064, Location("iram", 0x64)),
    (MAIN, 0x003020, Location("iram", 0x20)), (SA1, 0x003020, Location("iram", 0x20)),
    (MAIN, 0x7F0001, Location("wram", 0x10001)), (SA1, 0x7F0001, Location("open", None)),
    (MAIN, 0x002203, Location("mmio", 0x2203)), (MAIN, 0x00420B, Location("mmio", 0x420B)),
    (SA1, 0x00420B, Location("open", None)), (MAIN, 0x406000, Location("bwram", 0x6000)),
    (MAIN, 0x006000, Location("bwram_window", None)), (SA1, 0x601234, Location("bwram_bitmap", 0x1234)),
])
def test_known_locations(cpu, address, expected):
    assert Sa1Bus(ROM_24M).resolve(cpu, address) == expected


def test_mmc_bit7_moves_lorom_window():
    bus = Sa1Bus(0x400000, (0x02, 0x81, 0x02, 0x03))
    assert bus.rom_offset(0x008000) == 0x000000   # bit 7 à 0 : la fenêtre LoROM ne bouge pas
    assert bus.rom_offset(0xC00000) == 0x200000   # la vue linéaire suit toujours le registre
    assert bus.rom_offset(0x208000) == 0x100000


def test_mmc_values_used_by_the_game_equal_reset_mapping():
    game, reset = Sa1Bus(ROM_24M, (0x80, 0x81, 0x82, 0x83)), Sa1Bus(ROM_24M)
    assert all(game.rom_offset(a) == reset.rom_offset(a) for a in range(0, 0x1000000, 0x101))


def test_canonical_is_inverse():
    bus = Sa1Bus(ROM_24M)
    assert all(bus.rom_offset(bus.canonical(o)) == o for o in range(0, ROM_24M, 0x3F1))


def test_mirror():
    assert [mirror(a, 0x300000) for a in (0x2FFFFF, 0x300000, 0x3FFFFF)] == [0x2FFFFF, 0x200000, 0x2FFFFF]
    assert mirror(0x12345, 0x8000) == 0x2345


@pytest.mark.skipif("HD_BUS_DUMP" not in os.environ, reason="lancer par ctest (programme bus_dump requis)")
@pytest.mark.parametrize("size, mmc", [(ROM_24M, MMC_RESET), (0x400000, (0x83, 0x02, 0x81, 0x00)), (0x40000, MMC_RESET)])
def test_c_matches_python(size, mmc):
    out = subprocess.run([os.environ["HD_BUS_DUMP"], f"{size:X}", *(f"{r:X}" for r in mmc)],
                         capture_output=True, text=True, check=True, timeout=60).stdout
    bus, count = Sa1Bus(size, mmc), 0
    for line in out.splitlines():
        cpu, address, kind, offset = line.split()
        expected = bus.resolve((MAIN, SA1)[int(cpu)], int(address, 16))
        assert (kind, int(offset)) == (expected.kind, -1 if expected.offset is None else expected.offset), line
        count += 1
    assert count == 2 * 0x10000


@pytest.mark.skipif(find_asar() is None, reason="asar absent (scripts/bootstrap_tools.sh)")
def test_mapping_matches_asar():
    """asar place chaque marqueur selon sa propre idée du mapping SA-1 (sans les miroirs)."""
    bus = Sa1Bus(0x400000)
    addresses = [b << 16 | 0x8000 | (b * 73 & 0x7F0) for b in [*range(0x00, 0x40), *range(0x80, 0xC0)]]
    addresses += [b << 16 | (b * 731 & 0x7FF0) + 8 for b in range(0xC0, 0x100)]
    source = ["sa1rom 0,1,2,3"] + [f"org ${a:06X}\ndw ${i + 1:04X}" for i, a in enumerate(addresses)]
    image = assemble("\n".join(source) + "\n", 0x400000)
    for i, a in enumerate(addresses):
        off = bus.rom_offset(a)
        assert int.from_bytes(image[off:off + 2], "little") == i + 1, f"${a:06X}"
