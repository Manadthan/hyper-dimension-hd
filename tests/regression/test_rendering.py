"""Ressources extraites confrontées à la mémoire et aux images du jeu en marche. Ignoré sans la ROM ou sans hd_trace."""
import math
import subprocess
import wave
from array import array
from collections import Counter
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor

import pytest
from local_rom import PATH, ROM, TRACE_REASON

from gamedata import sound
from gamedata.objects import ObjectTables
from gamedata.screens import LAYERS, ScreenTables
from gamedata.sound import SoundTables
from gamedata.stages import StageTables
from tracing import assets
from tracing.__main__ import HD_TRACE
from tracing.ppu import Renderer, Unsupported, difference
from tracing.scenarios import STAGE_FRAMES, flight, intro, stage_viewer, versus
from tracing.traces import Dump

pytestmark = pytest.mark.skipif(TRACE_REASON is not None, reason=TRACE_REASON or "")
INTRO_SONG, SONG_TIME = 19, 28.743       # secondes entre un son du jeu et le même son du morceau exporté
TITLE, SELECTION = 582, 1358             # trames de « combat » où l'écran-titre et la sélection sont affichés
RUNS = {
    "combat": (versus(0, 3, seed=0, end=3300), [TITLE, SELECTION, *range(2620, 3300, 47)]),
    "vol": (flight(0, 5, seed=0, end=3400), range(2780, 3400, 41)),
    "decors": (stage_viewer, STAGE_FRAMES),
    "intro": (lambda: intro(2800), range(291, 2800, 97)),
}
LAYERS_SEEN = {"titre", "titre_droits", "intro_dragon_1", "intro_dragon_2", "intro_buste", "intro_ciel_1",
               "selection_2", "selection_4"}


def _play(folder, rom, lines) -> None:
    folder.mkdir()
    (folder / "scenario.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    done = subprocess.run([HD_TRACE, rom, folder / "scenario.txt", folder], capture_output=True, text=True)
    assert done.returncode == 0, done.stderr


@pytest.fixture(scope="module")
def out(tmp_path_factory):
    folder = tmp_path_factory.mktemp("rendu")
    song = folder / "morceau.spc"
    song.write_bytes(sound.spc_file(SoundTables(ROM).memory(INTRO_SONG), "test"))
    jobs = [(folder / "son", song, ["end 1200", "audio"])]
    for name, (build, frames) in RUNS.items():
        script = build()
        for frame in frames:
            script.add(f"shot {frame}")
            for before in (0, 1, 2) if name in ("combat", "vol") else (0,):
                script.add(f"dump {frame - before}")
        jobs.append((folder / name, PATH, [*script.text().splitlines(), "audio", "fast"]))
    with ThreadPoolExecutor(4) as pool:
        for job in [pool.submit(_play, *job) for job in jobs]:
            job.result()
    return folder


def _check(job) -> tuple[Counter, set[str]]:
    """Tous les contrôles d'une trame, dans un processus à part ; rend aussi les plans d'écran entièrement justes."""
    folder, frame = job
    dump, total, layers = Dump(folder / f"dump_{frame}.bin"), Counter(), set()
    try:
        wrong = difference(Renderer(dump, ROM).render(), folder / f"shot_{frame}.png")
        total["écran identique" if wrong == 0 else f"écran différent {folder.name} {frame}"] += 1
    except Unsupported as reason:
        total[f"écran non rendu : {reason}"] += 1
    if folder.name == "intro" or frame in (TITLE, SELECTION):
        found = {layer.name: assets.check_layer(dump, ScreenTables(ROM), layer) for layer in LAYERS}
        layers = {name for name, c in found.items() if c["couleurs justes"] and not c["cellule fausse"]}
    elif folder.name == "decors":
        total[f"décor {dump.byte(0x54E)} seul"] += 1
        total += assets.check_stage(dump, StageTables(ROM))
    elif assets.fighting(dump):
        objects, tries = ObjectTables(ROM), []
        for before in (Dump(folder / f"dump_{frame - n}.bin") for n in (1, 2)):
            tries.append(assets.check_fighters(dump, before, objects) + assets.check_objects(dump, before, objects))
        total += min(tries, key=lambda c: sum(n for key, n in c.items() if "différent" in key))
        total += assets.check_stage(dump, StageTables(ROM)) + assets.check_sound(dump, SoundTables(ROM))
        total[f"décor {dump.byte(0x54E)}"] += 1
    return total, layers


@pytest.fixture(scope="module")
def checked(out):
    jobs = [(out / name, frame) for name, (_, frames) in RUNS.items() for frame in frames]
    total, layers = Counter(), set()
    with ProcessPoolExecutor() as pool:
        for counts, seen in pool.map(_check, jobs, chunksize=2):
            total += counts
            layers |= seen
    return total, layers


def test_screens_are_reproduced_pixel_for_pixel(checked):
    total, _ = checked
    assert not [key for key in total if key.startswith("écran différent")]
    assert total["écran identique"] >= 40, total


def test_fighters_objects_and_stages_match_the_video_memory(checked):
    total, _ = checked
    assert not [key for key in total if "différent" in key or "fausse" in key]
    assert total["combattant, tuiles justes"] >= 40 and total["combattant, sprites justes"] >= 40
    assert total["objet, dessin juste"] >= 10 and total["objet, palette animée"] == 0
    assert total["décor 0"] and total["décor 6"]                 # un décor ordinaire, un décor en mode 7


def test_every_stage_matches_the_video_memory(checked):
    """« couleur différente » et « cellule fausse » sont déjà exclus par le test précédent, sur les mêmes totaux."""
    assert all(checked[0][f"décor {n} seul"] == 1 for n in range(18))


def test_screen_layers_match_the_video_memory(checked):
    """Une carte reste en mémoire quand ses tuiles sont remplacées : il faut au moins une trame où tout est juste."""
    assert checked[1] >= LAYERS_SEEN


def test_sound_memory_is_predicted(checked):
    total, _ = checked
    assert total["pilote, identique"] >= 20
    assert total["tables du combattant, identique"] and total["échantillons du combattant, identique"]


def _left(path) -> tuple[array, int]:
    with wave.open(str(path)) as file:
        samples = array("h", file.readframes(file.getnframes()))
        return samples[::file.getnchannels()], file.getframerate()


def test_exported_music_sounds_like_the_game(out):
    """Corrélation d'un extrait du morceau exporté avec le son de l'introduction, au même décalage pour tous."""
    (game, rate), (song, _) = _left(out / "intro/audio.wav"), _left(out / "son/audio.wav")
    size, best = rate // 4, []
    first = next(i for i, value in enumerate(song) if abs(value) > 200)
    for start in range(first, first + 16 * rate, 2 * rate):
        a = song[start:start + size]
        energy = math.sumprod(a, a)
        scores = []
        for shift in range(-64, 65):
            b = game[start - first + round(SONG_TIME * rate) + shift:][:size]
            scores.append(math.sumprod(a, b) / math.sqrt(energy * math.sumprod(b, b)))
        best.append(max(scores))
    assert max(best) > 0.99 and sum(score > 0.85 for score in best) >= 4, best
