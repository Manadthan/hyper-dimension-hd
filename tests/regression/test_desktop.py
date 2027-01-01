"""Programme de bureau entier, avec la ROM, sans écran ni carte son : le son est écrit dans un fichier. Une quinzaine de secondes, en temps réel."""
import array
import math
import os
import re
import subprocess

import pytest
from local_rom import PATH, REASON

from verification.sound import RATE

GAME = os.environ.get("HYPER_DIMENSION", "")
pytestmark = [pytest.mark.skipif(not os.path.exists(GAME), reason="version de bureau absente (SDL 3.4) ou tests lancés sans ctest"),
              pytest.mark.skipif(REASON is not None, reason=REASON or "")]


def play(folder, *arguments, **variables):
    environment = os.environ | {"SDL_VIDEO_DRIVER": "offscreen", "SDL_RENDER_DRIVER": "software", "SDL_AUDIO_DRIVER": "disk",
                                "SDL_AUDIO_DISK_OUTPUT_FILE": str(folder / "sortie.raw"), "HDHD_ROM": ""} | variables
    return subprocess.run([GAME, "--reglages", folder / "reglages.txt", *arguments], env=environment, capture_output=True, text=True, timeout=60)


def loudness(data, start, rate, count):
    """Niveau, tous les centièmes de seconde, du canal gauche."""
    step = rate // 100
    return [math.sqrt(sum(v * v for v in data[2 * (start + k * step):2 * (start + (k + 1) * step):2]) / step) for k in range(count)]


def likeness(a, b):
    mean_a, mean_b = sum(a) / len(a), sum(b) / len(b)
    both = sum((x - mean_a) * (y - mean_b) for x, y in zip(a, b))
    return both / math.sqrt(sum((x - mean_a) ** 2 for x in a) * sum((y - mean_b) ** 2 for y in b))


def test_game_runs_at_its_speed_with_its_sound(tmp_path):
    done = play(tmp_path, PATH, "--images", "750", "--mesures")
    assert done.returncode == 0, done.stderr
    rate, gaps = re.search(r"par seconde ([\d.]+).*coupures du son (\d+)", done.stderr).groups()
    assert 59.5 < float(rate) < 60.6 and int(gaps) <= 1
    (tmp_path / "pads.txt").write_text("")
    subprocess.run([os.environ["ENGINE_CHECK"], "run", PATH, tmp_path / "pads.txt", "750"], check=True, stdout=subprocess.DEVNULL,
                   env=os.environ | {"ENGINE_SOUND": str(tmp_path)})
    out, mine = array.array("h"), array.array("h")
    out.frombytes((tmp_path / "sortie.raw").read_bytes())
    mine.frombytes((tmp_path / "moteur_son.bin").read_bytes())
    out_rate = int(re.search(r"freq=(\d+)", done.stderr).group(1))
    expected = loudness(mine, 9 * RATE, RATE, 200)
    assert max(expected) > 500
    found = max(likeness(expected, loudness(out, (9 * 100 + late) * out_rate // 100, out_rate, 200)) for late in range(-10, 60))
    assert found > 0.95


def test_game_runs_without_a_sound_card(tmp_path):
    done = play(tmp_path, PATH, "--images", "30", SDL_AUDIO_DRIVER="absent")
    assert done.returncode == 0 and "Pas de son" in done.stderr


def test_rom_is_remembered_and_others_refused(tmp_path):
    assert play(tmp_path, PATH, "--images", "1").returncode == 0
    assert play(tmp_path, "--images", "1").returncode == 0               # chemin repris des réglages
    headed = tmp_path / "entete.sfc"
    headed.write_bytes(bytes(512) + PATH.read_bytes())
    assert play(tmp_path, headed, "--images", "1").returncode == 0
    for name, data in (("vide.sfc", b""), ("autre.sfc", bytes(0x300000))):
        (tmp_path / name).write_bytes(data)
        done = play(tmp_path, tmp_path / name, "--images", "1")
        assert done.returncode == 1 and "version japonaise" in done.stderr
    assert play(tmp_path, tmp_path / "absente.sfc").returncode == 1


def test_hd_mode_keeps_the_pace(tmp_path):
    """Image HD dessinée et envoyée à chaque fois ; un paquet illisible est signalé, et le jeu marche sans lui."""
    (tmp_path / "abime.hdpack").write_bytes(b"rien")
    done = play(tmp_path, PATH, "--images", "300", "--mesures", "--graphismes", "hd", "--paquet", tmp_path / "abime.hdpack")
    assert done.returncode == 0 and "Images HD refusées" in done.stderr
    assert 59 < float(re.search(r"par seconde ([\d.]+)", done.stderr).group(1)) < 61


def test_bad_arguments(tmp_path):
    assert play(tmp_path, "--inconnu").returncode == 2
