"""Faits établis sur la ROM japonaise de référence. Ignorés si elle n'est pas présente localement.

Ces tests figent les résultats documentés dans docs/ : toute régression du traceur les fait échouer.
"""
import json

import pytest
from local_rom import INFO, REASON, ROM

from disassembler.annotations import load_annotations
from disassembler.opcodes import OPCODES
from disassembler.system import analyze
from disassembler.tracer import HYPOTHESIS
from gamedata.coverage import known_regions
from rom_analyzer import reports
from rom_analyzer.regions import build_regions
from snes.bus import MAIN, SA1
from snes.header import find_header
from verification.roundtrip import find_asar, roundtrip

pytestmark = pytest.mark.skipif(REASON is not None, reason=REASON or "")


@pytest.fixture(scope="module")
def game():
    return analyze(ROM, find_header(ROM), annotations=load_annotations(INFO["hashes"]["sha256"]))


def test_identity():
    h = INFO["header"]
    assert INFO["size"] == 0x300000 and not INFO["copier_header"]
    assert h["checksum_valid"] and (h["map_mode"], h["chipset"], h["ram_size_declared"]) == (0x23, 0x34, 0x2000)
    assert (h["title"], h["game_code"], h["region"]) == ("DRAGON BALL Z HD", "AZIJ", "Japon")


def test_sa1_startup(game):
    assert {(v.cpu, v.name, v.address) for v in game.dynamic_vectors} == {(SA1, "RESET", 0x8040), (SA1, "IRQ", 0x94D0)}
    assert {r: set(w.values()) for r, w in game.mmc_writes.items()} == {0x2220: {0x80}, 0x2221: {0x81}, 0x2222: {0x82}, 0x2223: {0x83}}


def test_main_tables(game):
    main, sa1 = game.tracers[MAIN].tables, game.tracers[SA1].tables
    sizes = {a: len(main[a]["entries"]) for a in (0x009315, 0x00944E, 0x0F8075, 0x2AAE91, 0x00D2A6)}
    assert sizes == {0x009315: 15, 0x00944E: 15, 0x0F8075: 2560, 0x2AAE91: 512, 0x00D2A6: 112}
    assert len(sa1[0x00809A]["entries"]) == 16
    assert [i for i, e in enumerate(main[0x009315]["entries"]) if e is None] == [2, 3]
    assert all(t["exact"] for t in [*main.values(), *sa1.values()])


def test_coverage_and_consistency(game):
    main, sa1 = game.tracers[MAIN], game.tracers[SA1]
    assert len(main.sizes) >= 52823 and len(sa1.sizes) >= 5100
    assert HYPOTHESIS not in main.confidence.values() and HYPOTHESIS not in sa1.confidence.values()
    assert main.width_conflicts() == [0x02A7C7] and len(main.overlaps()) <= 7
    assert not sa1.width_conflicts() and not sa1.overlaps() and not sa1.unresolved


def test_nmi_annotation_holds(game):
    """Justification de l'annotation 00:FF01 : X = 0 et D constant dans tout le code principal."""
    main = game.tracers[MAIN]
    startup = {0x0091F3, 0x0091F4, 0x0091F5, 0x0091F7, 0x00FF11, 0x00FF12, 0x00FF13}
    handlers = {0x00FF05, 0x0094AD, 0x0094AE, 0x0094B0, 0x0094CF, 0x00FF0D, 0x0091F0, 0x00FFF0, 0x43F810}  # IRQ, BRK, COP
    odd = {pc for _, pc, _, _, x in main.states if x != 0} - startup - handlers
    # Reste le contexte « pile inconnue » des RTL listés dans unresolved.json.
    assert odd <= {pc for pc, _ in main.unresolved}
    direct_page = {pc for pc in main.sizes if OPCODES[ROM.data[game.bus.rom_offset(pc)]].mnemonic in ("tcd", "pld")}
    assert direct_page == {0x0094BC, 0x0094CC}


def test_regions_cover_whole_rom(game):
    known = known_regions(ROM)
    code, data = build_regions(game, known)
    spans = sorted((r["rom_start"], r["rom_end"]) for r in code + data)
    assert spans[0][0] == 0 and spans[-1][1] == ROM.size - 1
    assert all(b[0] == a[1] + 1 for a, b in zip(spans, spans[1:]))
    # Deux analyses indépendantes : le traceur ne suit jamais une donnée, l'extraction ne lit jamais du code.
    covered = bytearray(ROM.size)
    for start, size, _ in known:
        covered[start:start + size] = b"\1" * size
    assert not any(any(covered[r["rom_start"]:r["rom_end"] + 1]) for r in code)
    assert sum(r["size"] for r in data if r["kind"] == "unknown") < 130_000


def test_reports_are_written(game, tmp_path):
    reports.write_all(game, INFO, tmp_path)
    for name in ("rom_info", "memory_map", "code_regions", "data_regions", "interrupt_vectors", "coprocessor",
                 "dispatch_tables", "unresolved"):
        json.loads((tmp_path / f"{name}.json").read_text(encoding="utf-8"))
    for name in ("memory_map.md", "report.md", "symbols.csv", "disasm/main_cpu.asm", "disasm/sa1_cpu.asm"):
        assert (tmp_path / name).stat().st_size > 500


@pytest.mark.skipif(find_asar() is None, reason="asar absent (scripts/bootstrap_tools.sh)")
@pytest.mark.parametrize("cpu", [MAIN, SA1])
def test_binary_match(game, cpu):
    checked, bad = roundtrip(game, cpu)
    assert checked == len(game.tracers[cpu].sizes) and bad == []
