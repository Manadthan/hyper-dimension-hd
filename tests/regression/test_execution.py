"""Exécution réelle de la ROM locale confrontée à l'analyse. Ignoré sans la ROM ou sans hd_trace."""
from concurrent.futures import ThreadPoolExecutor

import pytest

from disassembler.annotations import Annotations, load_annotations
from disassembler.system import analyze
from gamedata.tables import GameTables
from rom_analyzer.identify import identify
from rom_analyzer.locate import find_rom
from snes.bus import MAIN, SA1
from snes.header import find_header
from snes.rom import RomError, load_rom
from tracing import facts
from tracing.__main__ import HD_TRACE, play
from tracing.compare import compare
from tracing.scenarios import CONTROLLED, CONTROLLED_START, controlled, flight, versus
from tracing.report import sa1_commands
from tracing.traces import Trace, snapshots

try:
    PATH = find_rom()
    ROM = load_rom(PATH)
    INFO = identify(ROM)
    REASON = None if (INFO["known_dump"] or {}).get("reference") else "la ROM locale n'est pas la version de référence"
except RomError:
    REASON = "ROM locale absente"
if REASON is None and not HD_TRACE.exists():
    REASON = "hd_trace absent (scripts/bootstrap_tracer.sh)"
pytestmark = pytest.mark.skipif(REASON is not None, reason=REASON or "")
HUD_TILES = 0x00A441


def _controlled():
    s = controlled()
    s.add(f"dump {CONTROLLED_START}")
    return s


@pytest.fixture(scope="module")
def folders(tmp_path_factory):
    out = tmp_path_factory.mktemp("traces")
    jobs = {"controlled": _controlled, "versus": versus(0, 3, seed=0, end=3600), "again": versus(0, 3, seed=0, end=700)}
    jobs["first"], jobs["flight"] = jobs["again"], flight(0, 5, seed=0, end=3500)
    with ThreadPoolExecutor(4) as pool:
        for name, code, message in pool.map(lambda job: play(job[0], PATH, out=out, make=job[1]), jobs.items()):
            assert code == 0, f"{name} : {message}"
    return {name: out / name for name in jobs}


@pytest.fixture(scope="module")
def trace(folders):
    return Trace().add(folders["controlled"]).add(folders["versus"]).add(folders["flight"])


@pytest.fixture(scope="module")
def images(folders):
    return {name: list(snapshots(folders[name])) for name in ("controlled", "versus", "flight")}


def test_static_analysis_predicts_execution(trace):
    a = analyze(ROM, find_header(ROM), annotations=load_annotations(INFO["hashes"]["sha256"]))
    result = compare(a, trace)
    for cpu, least in ((MAIN, 9000), (SA1, 1200)):
        c = result[cpu]
        assert c.executed == c.confirmed >= least
        assert not (c.unknown or c.width or c.outside_rom or c.bad_jumps)


def test_comparison_sees_missing_annotations(trace):
    """Sans les annotations, le même contrôle doit échouer : il mesure bien quelque chose."""
    assert len(compare(analyze(ROM, find_header(ROM), annotations=Annotations()), trace)[MAIN].unknown) > 1000


def test_only_nmi_interrupts(trace):
    assert {key[:2] for key in trace.interrupts} == {(MAIN, "NMI")}


def test_runs_are_deterministic(folders):
    for name in ("exec.bin", "edges.bin", "access.bin", "watch.bin", "dma.bin", "snap.bin"):
        assert (folders["first"] / name).read_bytes() == (folders["again"] / name).read_bytes(), name


def test_sa1_commands(folders):
    used = sa1_commands([folders["controlled"], folders["versus"]])
    assert set(used) == {2, 3, 5, 10, 13, 14}
    assert all(c["max_us"] < 16_639 for c in used.values())


def test_states_follow_the_buttons(images):
    """État (+$40) observé pour chaque action de l'essai contrôlé."""
    by_frame = {s.frame: s for s in images["controlled"]}
    expected = {"marche avant": (1, 0x01), "marche arrière": (1, 0x02), "saut": (1, 0x05), "accroupi": (1, 0x03),
                "bouton A": (1, 0x9B), "bouton X": (1, 0x9A), "bouton Y": (1, 0x92),
                "coup A gardé": (2, 0x0D)}
    for at, _, hold, _, action in CONTROLLED:
        if action in expected:
            player, state = expected[action]
            frames = range(CONTROLLED_START + at, CONTROLLED_START + at + hold + 50)
            assert state in {by_frame[f].byte(0x3040 + 0x100 * player) for f in frames}, action


def test_fighters_follow_the_documented_rules(images):
    tables, total = GameTables(ROM), {}
    for played in images.values():
        for c in (facts.check_movement(played), facts.check_damage(played, tables), facts.check_images(played, tables)):
            for key, count in c.items():
                total[key] = total.get(key, 0) + count
    assert not [key for key in total if key.startswith("écart")]
    assert total["coup"] >= 2 and total["projectile"] >= 3
    assert total["image"] >= 50 and total["y += vitesse, vitesse += gravité"] >= 200
    assert total.get("x écran inexpliqué", 0) <= total["x écran"] / 1000


def test_launched_fighters_change_stage(images):
    """Bas, bas-avant, avant + X : l'adversaire monte du décor 0 au décor 6, où il n'y a plus de gravité."""
    played = [s for s in images["flight"] if s.byte(0x32) == 1]
    assert 0x9F in {s.byte(0x3140) for s in played if s.byte(0x54E) == 0}
    flying = [s for s in played if s.byte(0x54E) == 6]
    assert flying and all(s.byte(0x552) for s in flying)
    assert 0x60 in {s.byte(0x3140) for s in flying} and 0x60 in {s.byte(0x3240) for s in flying}
    for a, b in zip(flying, flying[1:]):
        if a.byte(0x3140) == b.byte(0x3140) == 0x60:
            assert a.word(0x317E) == b.word(0x317E)


def test_lzss_matches_memory(folders):
    data = GameTables(ROM).lzss(HUD_TILES)
    dump = (folders["controlled"] / f"dump_{CONTROLLED_START}.bin").read_bytes()
    assert len(data) == 2048 and dump[0x8000:0x8000 + len(data)] == data
