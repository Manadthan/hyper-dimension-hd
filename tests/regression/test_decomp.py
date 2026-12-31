"""Code reconstruit confronté à l'original, par le programme hd_check (variable HD_CHECK, fixée par ctest)."""
import os
import re

import pytest
from local_rom import PATH, TRACE_REASON

from verification import decomp

pytestmark = pytest.mark.skipif("HD_CHECK" not in os.environ, reason="lancer par ctest (programme hd_check requis)")
needs_rom = pytest.mark.skipif(TRACE_REASON is not None, reason=TRACE_REASON or "")


@pytest.fixture(scope="module")
def results():
    doc = decomp.check(PATH, variants=30)
    decomp.write_report(doc)
    return doc


@needs_rom
def test_console_matches_mesen(results):
    assert all(not bad and frames > 1200 for frames, bad in results["replay"].values()), results["replay"]


@needs_rom
def test_every_routine_matches(results):
    bad = [(r.name, r.calls, r.variants, r.first) for r in results["routines"] if not r.proven]
    assert not bad


@needs_rom
def test_fights_are_identical_with_reconstructed_code(results):
    assert all(not bad for _, bad, *_ in results["swap"].values()), results["swap"]
    assert sum(frames for frames, *_ in results["swap"].values()) > 50_000


@needs_rom
def test_knockouts_are_covered(results):
    assert next(r.calls for r in results["routines"] if r.name == "fighter_knocked_out") > 0


@needs_rom
def test_every_state_and_object_is_reconstructed():
    """Le C ne rappelle plus l'original pour un état ou un objet : toutes les adresses des tables du jeu doivent être inscrites."""
    known = {r.address for r in decomp.registry() if r.cpu == "S-CPU"}
    rom = PATH.read_bytes()
    assert not set(decomp.state_routines(rom)) - known
    assert not set(decomp.object_routines(rom)) - known - {0x0FB47D}      # fin commune : l'objet ne fait rien


def test_registry_is_documented():
    """Chaque adresse n'est inscrite qu'une fois, et un commentaire du code C la donne. Un nom répété est une copie dans l'original."""
    rows = decomp.registry()
    assert len({(r.cpu, r.address) for r in rows}) == len(rows)
    where = decomp.described(decomp.sources())
    assert not [r.name for r in rows if decomp._address(r.address) not in where]


def test_table_is_current():
    text = decomp.TABLE.read_text(encoding="utf-8")
    assert text == decomp.table(), "python3 -m verification.decomp table"
    for address, _ in decomp.missing_originals(decomp.sources()):
        assert address in text


def test_reconstructed_code_depends_on_nothing_else():
    """decomp/ n'inclut ni les outils, ni le moteur, ni la couche Android."""
    own = {p.name for p in (decomp.REPO / "decomp").rglob("*.h")}
    for path, text in decomp.sources().items():
        assert set(re.findall(r'#include "([^"]+)"', text)) <= own, path
