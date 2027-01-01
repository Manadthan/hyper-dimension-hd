"""Son du moteur comparé à Mesen. Les parties sont celles de test_engine ; elles ne sont jouées dans Mesen qu'une fois."""
import pytest

from tracing.__main__ import HD_TRACE
from verification.engine import GAMES, ROM
from verification.sound import RATE, compare_all, engine_sound

pytestmark = pytest.mark.skipif(not ROM.exists() or not HD_TRACE.exists(), reason="ROM ou hd_trace absent")
# Dans le tournoi, la musique traverse les chargements et y perd chaque fois un peu de temps : au bout de deux minutes, 0,15 s d'écart.
LEAST = {"tournoi": 0.85}


@pytest.fixture(scope="module")
def results():
    return {r.name: r for r in compare_all()}


def test_generator_gives_the_same_samples(results):
    assert set(results) == set(GAMES)
    assert [(r.name, r.wrong) for r in results.values() if r.wrong] == []
    assert sum(r.samples for r in results.values()) > 39_000_000


def test_same_notes(results):
    for r in results.values():
        assert r.common >= LEAST.get(r.name, 0.985) * r.notes, (r.name, r.notes, r.common)
        assert abs(r.played - r.notes) <= 0.01 * r.notes, (r.name, r.notes, r.played)
    assert sum(r.exact for r in results.values()) > 0.94 * sum(r.notes for r in results.values())


def test_options_music_is_exact(results):
    """Écran où l'on écoute les musiques : chaque note, avec sa hauteur et ses volumes."""
    r = results["options"]
    assert r.notes == r.played == r.common == r.exact


def test_free_engine_never_loses_samples():
    """Le moteur à son rythme : une image donne un soixantième de seconde de son, chargements compris, et le son n'est pas muet."""
    folder = engine_sound("vol_4_1", "run")
    data = (folder / "moteur_son.bin").read_bytes()
    seconds = GAMES["vol_4_1"][1] * 357366 / 21477270
    assert abs(len(data) / 4 - seconds * RATE) < 2
    second = RATE * 4
    silent = [i for i in range(10, int(seconds) - 1) if not any(data[i * second:(i + 1) * second])]
    assert len(silent) <= 4, silent
