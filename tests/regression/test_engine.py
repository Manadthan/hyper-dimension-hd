"""Moteur comparé à Mesen sur des parties entières, depuis la mise sous tension (programme engine_check, fixé par ctest)."""
import os
import subprocess

import pytest
from local_rom import PATH, TRACE_REASON

from verification import engine

pytestmark = [pytest.mark.skipif("ENGINE_CHECK" not in os.environ, reason="lancer par ctest (programme engine_check requis)"),
              pytest.mark.skipif(TRACE_REASON is not None, reason=TRACE_REASON or "")]
# Images où le jeu change l'affichage pendant que l'écran le montre : le moteur, lui, montre l'état à la fin de la trame.
TORN = {"vol_0_5": 6, "vol_4_1": 11, "histoire": 1, "ko_6_9": 1, "dernier": 158, "techniques_0_1": 4, "techniques_0_5": 3}


@pytest.fixture(scope="module")
def results():
    found = engine.play_all()
    engine.REPORT.write_text(engine.report(found))
    return {r.name: r for r in found}


def test_pictures_are_identical(results):
    wrong = {name: n for name, r in results.items() if (n := sum(p.wrong > 0 for p in r.pictures))}
    assert wrong == TORN
    assert sum(len(r.pictures) for r in results.values()) > 115_000


def test_differences_are_only_torn_pictures(results):
    """Chaque ligne différente montre l'affichage d'avant la trame : la console a dessiné le haut de l'image avant le changement.
    Restent la coupure elle-même, trois lignes au plus, et deux changements de mode, où l'écran s'éteint pendant que l'image s'affiche."""
    ending = {("histoire", 3915), ("ko_6_9", 4114)}
    wrong = {(name, p.number): p for name, r in results.items() for p in r.pictures if p.wrong}
    assert ending <= set(wrong)
    assert not [key for key, p in wrong.items() if p.unknown > 3 and key not in ending]
    assert sum(p.unknown for key, p in wrong.items() if key not in ending) <= 25


def test_every_mode_is_seen(results):
    assert {p.mode for r in results.values() for p in r.pictures} == set(engine.MODES)


def test_no_display_feature_is_missing(results):
    assert not [(name, p.number) for name, r in results.items() for p in r.pictures if p.unsupported]


def test_slowdowns_are_predicted(results):
    for kinds, least in ((("sol", "vol"), 0.95), (("techniques",), 0.92)):
        real, guessed, common = (sum(column) for column in zip(*(results[n].lates for n in results if n.startswith(kinds))))
        assert common > 0.9 * real and common > least * guessed, (kinds, real, guessed, common)


def test_waits_for_the_sound_chip_are_predicted(results):
    """Options et tournoi : le jeu y attend la puce sonore à chaque changement de musique ou de voix."""
    for name, least in (("options", 0.95), ("tournoi", 0.95)):
        real, guessed, common = results[name].lates
        assert common >= least * real and common >= 0.95 * guessed, (name, real, guessed, common)


def test_stage_changes_last_as_long(results):
    """Décor suivant décompressé en plein combat : douze à quarante et une images, l'écran allumé."""
    found = [run for r in results.values() for run in r.changes]
    assert len(found) >= 10
    for image, real, guess in found:
        assert abs(guess - real) <= 0.05 * real + 1, (image, real, guess)


def test_loadings_last_as_long(results):
    for name, r in results.items():
        for image, real, guess in r.loads:
            assert abs(guess - real) <= max(4, 0.1 * real), (name, image, real, guess)


@pytest.mark.parametrize("name", ["intro", "fin", "dernier", "sol_0_3", "vol_0_5"])
def test_free_engine_follows_the_same_course(results, name):
    """Laissé à son rythme, avec les seules manettes : mêmes écrans dans le même ordre. Les parties forcées n'y sont pas suivies."""
    places, expected = results[name].places, results[name].places_expected
    if name in ("fin", "dernier"):                 # sans la mémoire modifiée, seulement jusqu'à l'histoire
        places, expected = places[:6], expected[:6]
    assert [p[:2] for p in places] == [p[:2] for p in expected]
    for (mode, loading, mine), (_, _, real) in zip(places[:-1], expected[:-1]):
        assert abs(mine - real) <= max(6, 0.1 * real), (mode, loading, mine, real)


def test_engine_is_deterministic(results):
    pads = engine.FOLDER / "sol_0_3/pads.txt"
    runs = [subprocess.run([engine.engine_check(), "run", PATH, pads, "3200"], capture_output=True, check=True).stdout for _ in range(2)]
    assert runs[0] == runs[1]


def test_another_rom_is_refused(tmp_path):
    other, pads = tmp_path / "autre.sfc", tmp_path / "pads.txt"
    data = bytearray(PATH.read_bytes())
    data[0x1234] ^= 1
    other.write_bytes(data)
    pads.write_text("")
    done = subprocess.run([engine.engine_check(), "run", other, pads, "1"], capture_output=True, text=True)
    assert done.returncode == 2 and "refusée" in done.stderr
