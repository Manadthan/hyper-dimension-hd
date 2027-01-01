"""Transformations dans un vrai combat : Goku contre Gohan (programme engine_check, fixé par ctest)."""
import os
from concurrent.futures import ThreadPoolExecutor

import pytest
from local_rom import PATH, TRACE_REASON

from sprite_converter.__main__ import DRAWINGS, MODS
from sprite_converter.forms import load_forms
from sprite_converter.pack import build
from verification import engine

pytestmark = [pytest.mark.skipif("ENGINE_CHECK" not in os.environ, reason="lancer par ctest (programme engine_check requis)"),
              pytest.mark.skipif(TRACE_REASON is not None, reason=TRACE_REASON or "")]

BOTH, RIGHT, PUNCH = 0x30, 0x100, 0x4000


@pytest.fixture(scope="module")
def pack(tmp_path_factory):
    mods, _, problems = load_forms(MODS / "characters", DRAWINGS)
    assert not problems
    path = tmp_path_factory.mktemp("formes") / "formes.hdpack"
    path.write_bytes(build([], [m.form for m in mods]))
    return path


def play(pads, last, pack):
    """Par image : numéro, événement, mode, étape, empreinte, fonctions absentes, puis (transformé, ki, attaque, défense) pour chaque joueur."""
    return [line.split() for line in engine._call("formes", PATH, pads, last, pack).splitlines()]


def start_of_fight(rows):
    return next(int(r[0]) for r in rows if r[2] == "1" and r[3] == "4") + 200


def test_a_pack_with_forms_changes_nothing_until_they_are_used(pack):
    """Personne n'y tient L et R assez longtemps : chaque image est celle du mode Classic."""
    def compare(name):
        folder = engine.trace(name)
        with_forms, plain = play(folder / "pads.txt", 6000, pack), engine._call("run", PATH, folder / "pads.txt", 6000).splitlines()
        return len(with_forms) == 6000 and [r[:6] for r in with_forms] == [line.split() for line in plain] and not any(int(r[6]) | int(r[10]) for r in with_forms)
    with ThreadPoolExecutor(3) as pool:
        assert all(pool.map(compare, ("sol_0_3", "techniques_0_1", "vol_0_5")))


def test_blows_are_stronger_and_ki_goes_down(pack, tmp_path):
    source = (engine.trace("sol_0_3") / "pads.txt").read_text().splitlines()
    begin = start_of_fight(play(engine.trace("sol_0_3") / "pads.txt", 3500, pack))
    head = [line for line in source if int(line.split()[1]) < begin]

    def fight(both):
        """Attend, ou se transforme, puis avance et frappe deux fois. Un appui d'une seule image peut tomber sur une image en retard, où le jeu ne lit rien."""
        pads = tmp_path / f"{both}.txt"
        steps = ((0, 0), (10, both), (60, 0), (120, RIGHT), (260, 0), (270, PUNCH), (275, 0), (310, RIGHT), (370, 0), (380, PUNCH), (385, 0))
        pads.write_text("\n".join(head + [f"m {begin + at} {held} 0" for at, held in steps]) + "\n")
        return play(pads, begin + 480, pack)[begin:]

    with ThreadPoolExecutor(2) as pool:
        plain, formed = pool.map(fight, (0, BOTH))
    assert not any(int(r[6]) for r in plain) and formed[-1][6] == "1"
    assert {(r[8], r[9], r[12], r[13]) for r in plain} == {(r[8], r[9], r[12], r[13]) for r in formed}       # bonus du jeu intacts entre deux trames
    lost = [[int(a[11]) - int(b[11]) for a, b in zip(rows, rows[1:]) if a[11] != b[11]] for rows in (plain, formed)]
    assert len(lost[0]) == 2 and lost[1] == [v + 10 for v in lost[0]]
    assert plain[-1][7] == plain[0][7]
    active = [r for r in formed if r[6] == "1"]
    assert int(active[0][7]) - int(active[-1][7]) == pytest.approx(sum(r[1] == "t" for r in active) / 12, abs=1)
