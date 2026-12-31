"""Validation sur des programmes SA-1 libres dont les symboles d'assemblage sont connus.

ROM d'Absindx (licence Boost), construites par scripts/bootstrap_tools.sh.
"""
from pathlib import Path

import pytest

from disassembler.system import analyze
from disassembler.tracer import DEDUCED, HYPOTHESIS
from snes.bus import MAIN, SA1
from snes.header import find_header
from snes.rom import load_rom
from verification.roundtrip import roundtrip

ROMS = Path(__file__).resolve().parents[2] / ".tools" / "testroms"
pytestmark = pytest.mark.skipif(not (ROMS / "SA1RebootTest.sfc").exists(),
                                reason="ROM de test absentes (scripts/bootstrap_tools.sh)")


def symbols(name: str) -> dict[int, set[str]]:
    """Section [labels] du fichier WLA : « banque:adresse nom »."""
    out, section = {}, None
    for line in (ROMS / f"{name}.sym").read_text().splitlines():
        if line.startswith("["):
            section = line
        elif section == "[labels]" and " " in line:
            where, label = line.split(maxsplit=1)
            out.setdefault(int(where.split(":")[1], 16), set()).add(label)
    return out


@pytest.mark.parametrize("name", ["SA1OpenbusUtility", "SA1ReadRegisterDumpUtility", "SA1RebootTest", "SA1RamProtectionTest"])
def test_proven_code_matches_source_symbols(name):
    rom = load_rom(ROMS / f"{name}.sfc")
    a = analyze(rom, find_header(rom), last_level=DEDUCED)
    labels = symbols(name)
    assert {v.name for v in a.dynamic_vectors if v.cpu == SA1} >= {"RESET", "NMI", "IRQ"}
    for cpu in (MAIN, SA1):
        t = a.tracers[cpu]
        assert len(t.sizes) > 90
        assert not t.overlaps() and not t.width_conflicts()
        unknown = [f"${f:06X}" for f in t.functions if f & 0xFFFF not in labels]
        assert not unknown, "routines absentes des symboles du source"


@pytest.mark.parametrize("name", ["SA1OpenbusUtility", "SA1ReadRegisterDumpUtility", "SA1RebootTest"])
def test_full_trace_reassembles(name):
    rom = load_rom(ROMS / f"{name}.sfc")
    a = analyze(rom, find_header(rom))
    for cpu in (MAIN, SA1):
        checked, bad = roundtrip(a, cpu)
        assert checked == len(a.tracers[cpu].sizes) and bad == []


def test_unprovable_table_is_flagged():
    """La table de 444 entrées de ce programme n'a pas de fin démontrable : elle doit rester une hypothèse."""
    rom = load_rom(ROMS / "SA1RamProtectionTest.sfc")
    t = analyze(rom, find_header(rom)).tracers[MAIN]
    (address,) = (a for a, names in symbols("SA1RamProtectionTest").items() if "TestHandlerTable" in names)
    table = t.tables[address]
    assert (len(table["entries"]), table["exact"], table["confidence"]) == (444, False, HYPOTHESIS)


def test_inconsistent_header_is_refused():
    rom = load_rom(ROMS / "SA1BackupUtility.sfc")  # mapping $20 mais puce SA-1
    assert not find_header(rom).is_sa1
