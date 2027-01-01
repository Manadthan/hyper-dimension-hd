"""Pilote sonore reconstruit, confronté à l'original par le programme spc_check (variable SPC_CHECK, fixée par ctest)."""
import os

import pytest
from local_rom import PATH, REASON

from verification import driver

pytestmark = pytest.mark.skipif("SPC_CHECK" not in os.environ, reason="lancer par ctest (programme spc_check requis)")
needs_rom = pytest.mark.skipif(REASON is not None, reason=REASON or "")
UNREACHABLE = {0x0DCE, 0x0DD1}                     # fin de la montée du volume, qui ajoute zéro et n'arrive donc jamais au bout


@pytest.fixture(scope="module")
def results():
    doc = driver.check(PATH)
    driver.write_report(doc)
    return doc


@needs_rom
def test_interpreter_matches_mesen(results):
    if not driver.HD_TRACE.exists():
        pytest.skip("hd_trace absent (scripts/bootstrap_tracer.sh)")
    assert len(results.follows) == len(driver.SONGS) * len(driver.IMAGES)
    assert all(not wrong and steps for steps, wrong in results.follows.values()), results.follows


@needs_rom
def test_songs_are_identical(results):
    assert len(results.swaps) == 40
    assert all(turns == driver.TURNS and not text for turns, _, text in results.swaps.values()), results.swaps


@needs_rom
def test_every_routine_matches(results):
    assert not driver.failures(results)
    assert all(r.calls and r.variants for r in results.routines)


@needs_rom
def test_the_whole_driver_was_executed(results):
    assert len(results.instructions) == 1945
    assert results.instructions - results.played - results.compared == UNREACHABLE


def test_registry_is_documented():
    rows, where = driver.registry(), driver.described()
    assert len({r.address for r in rows}) == len(rows)
    assert not [r.name for r in rows if r.address not in where]


def test_table_is_current():
    assert driver.TABLE.read_text(encoding="utf-8") == driver.table(), "python3 -m verification.driver table"
