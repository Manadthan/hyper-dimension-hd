"""Scénarios, lecture des traces et comparaison avec l'analyse statique, sans ROM commerciale."""
import struct

import pytest

from snes.bus import MAIN, SA1
from synthetic import trace as analyze_code
from tracing.compare import blocks, compare
from tracing.routines import routines
from tracing.scenarios import SCENARIOS, Script, menu
from tracing.traces import SNAP_BWRAM, SNAP_IRAM, SNAP_WRAM, Executed, Trace, read_watch, snapshots

# RESET : CLC, XCE, SEI, JSR $8010, JMP ($8020) ; $8010 : LDA #$01, RTS ; $8030 : BRA $8030
ROM = {0x8000: "18 FB 78 20 10 80 6C 20 80", 0x8010: "A9 01 60", 0x8020: "30 80", 0x8030: "80 FE"}
PATH = (0x8000, 0x8001, 0x8002, 0x8003, 0x8010, 0x8012, 0x8006, 0x8030)


def write_trace(folder, code, edges=()):
    folder.mkdir()
    (folder / "exec.bin").write_bytes(b"".join(
        struct.pack("<BBHIIIQ", 0, modes, 0, pc, count, 0, cycles) for pc, modes, count, cycles in code))
    (folder / "edges.bin").write_bytes(b"".join(struct.pack("<QI", 1 << 60 | a << 24 | b, n) for a, b, n in edges))
    (folder / "access.bin").write_bytes(struct.pack("<QI", 2 << 60 | 1 << 56 | 0x8BE00 << 24 | 0x3020, 7))
    (folder / "rom_reads.bin").write_bytes(struct.pack("<II", 0, 1 << 24 | 0x8000))
    (folder / "dma.bin").write_bytes(struct.pack("<IIIIHBBBBxx", 5, 0x8000, 0x7E8000, 0x2118, 64, 7, 1, 0x18, 0))
    return folder


@pytest.fixture
def analysis():
    return analyze_code(ROM)


def test_every_scenario_builds_and_stays_in_bounds():
    for name, make in SCENARIOS.items():
        lines = [line.split() for line in make().text().splitlines()]
        ends = [int(v[1]) for v in lines if v[0] == "end"]
        assert len(ends) == 1, name
        for v in lines:
            if v[0] == "pad":
                assert v[1] in "12" and 0 < int(v[2]) <= int(v[3]), (name, v)


def test_menu_moves_down_once_per_entry():
    s = Script(1000)
    menu(s, "tournament")
    assert sum("Down" in line for line in s.text().splitlines()) == 2


def test_reads_binary_files(tmp_path):
    folder = write_trace(tmp_path / "a", [(0x8000, 0b1000_0000, 3, 24)], [(0x8003, 0x8010, 3)])
    t = Trace().add(folder).add(folder)
    assert t.code[MAIN, 0x8000] == Executed(6, 0b1000_0000, 48)
    assert t.edges[MAIN, 0x8003, 0x8010] == 6
    assert t.access[SA1, True, 0x8BE00, 0x3020] == 14
    assert t.rom_readers == {1: (MAIN, 0x8000)}
    assert t.dma[0].size == 64 and t.dma[0].target == 0x18


def test_reads_watch_and_snapshots(tmp_path):
    (tmp_path / "watch.bin").write_bytes(struct.pack("<QIIIBBH", 99, 4, 0x8014, 0x3020, 1, 13, 225))
    assert read_watch(tmp_path)[0][:6] == (99, 4, 0x8014, 0x3020, SA1, 13)
    iram = bytearray(SNAP_IRAM)
    iram[0x160:0x162] = b"\x90\x01"
    (tmp_path / "snap.bin").write_bytes(struct.pack("<I", 7) + bytes(SNAP_WRAM) + iram + bytes(SNAP_BWRAM))
    image, = snapshots(tmp_path)
    assert image.frame == 7 and image.word(0x3160) == 400


def test_execution_that_matches(analysis, tmp_path):
    code = [(pc, 1 << 7 if pc <= 0x8001 else 1 << 3, 1, 8) for pc in PATH]
    c = compare(analysis, Trace().add(write_trace(tmp_path / "a", code, [(0x8006, 0x8030, 1)])))[MAIN]
    assert (c.executed, c.confirmed, c.jumps) == (8, 8, 1)
    assert not (c.unknown or c.width or c.outside_rom or c.bad_jumps)


def test_disagreements_are_reported(analysis, tmp_path):
    """La comparaison doit pouvoir échouer : code inconnu, largeur différente, saut imprévu, code hors ROM."""
    code = [(0x8000, 1 << 7, 1, 8), (0x8010, 1 << 0, 1, 8), (0x8100, 1 << 3, 1, 8), (0x7E2000, 1 << 3, 1, 8)]
    c = compare(analysis, Trace().add(write_trace(tmp_path / "a", code, [(0x8006, 0x8040, 1)])))[MAIN]
    assert list(c.unknown) == [0x8100] and blocks(analysis, c.unknown)[0][0] == 0x8100
    assert list(c.width) == [0x8010]
    assert c.outside_rom == [0x7E2000]
    assert c.bad_jumps == [(0x8006, 0x8040)]


def test_cycles_go_to_the_right_routine(analysis, tmp_path):
    code = [(pc, 1 << 3, 2, 10) for pc in PATH]
    rows = routines(analysis, Trace().add(write_trace(tmp_path / "a", code, [(0x8003, 0x8010, 2)])))
    callee = rows[MAIN, 0x8010]
    assert (callee.calls, callee.cycles, callee.instructions) == (2, 20, 2)
    assert callee.callers == {0x8000}
