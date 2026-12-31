"""Tour des techniques : combats entiers où le code C remplace l'original (programme hd_check, fixé par ctest)."""
import os

import pytest
from local_rom import PATH, TRACE_REASON

from verification import decomp

pytestmark = [pytest.mark.skipif("HD_CHECK" not in os.environ, reason="lancer par ctest (programme hd_check requis)"),
              pytest.mark.skipif(TRACE_REASON is not None, reason=TRACE_REASON or "")]


@pytest.fixture(scope="module")
def results():
    doc = decomp.tour(PATH)
    decomp.write_tour(doc)
    return doc


def test_fights_are_identical(results):
    assert not [(name, bad) for name, _, bad in results["fights"] if bad]
    assert sum(frames for _, frames, _ in results["fights"]) > 300_000


def test_states_are_really_played(results):
    """Une manette mal imitée laisserait les techniques de côté sans produire d'écart."""
    played = sum(frames > 0 for frames in results["states"].values())
    assert played >= 360, f"{played} routines d'état sur {len(results['states'])}"


def test_objects_are_really_played(results):
    played = sum(frames > 0 for frames in results["objects"].values())
    assert played >= 105, f"{played} routines d'objet sur {len(results['objects'])}"


def test_every_stage_and_most_steps_are_played(results):
    assert all(results["stages"]), results["stages"]
    assert not [n for n in range(1, 24) if not results["steps"][n]]
