"""Moteur comparé à Mesen : mêmes commandes, images identiques ligne par ligne, même rythme.

    python -m verification.engine            rejoue les parties relevées, puis écrit reports/engine.md
    python -m verification.engine NOM IMAGE  laisse aller le moteur avec les manettes de NOM et écrit l'image en PNG
"""
from __future__ import annotations

import os
import struct
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from itertools import groupby
from pathlib import Path
from typing import Callable, NamedTuple

from tracing.__main__ import HD_TRACE, REPO
from tracing.scenarios import SCENARIOS, Script, defeat, ending, epilogue, flight, intro, stage_viewer, tournament_computer, versus
from tracing.traces import interruptions

FOLDER = REPO / "reports/engine"
REPORT = REPO / "reports/engine.md"
ROM = REPO / "rom/hyper_dimension_jp.sfc"
WIDTH, HEIGHT, PICTURE_CLOCKS = 256, 224, 357366
BUTTONS = {"A": 0x80, "B": 0x8000, "X": 0x40, "Y": 0x4000, "L": 0x20, "R": 0x10, "Select": 0x2000, "Start": 0x1000,
           "Up": 0x800, "Down": 0x400, "Left": 0x200, "Right": 0x100}      # bits de $4218
MODES = {0: "essai", 1: "combat", 4: "titre et menus", 5: "introduction", 6: "sélection", 7: "inscription", 8: "tableau",
         9: "réplique", 10: "histoire", 11: "continuer", 12: "fin", 13: "dernier écran", 14: "générique"}


def knockout() -> Script:
    """Versus où le ki du joueur 2 tombe à 1 (mémoire modifiée) : K.-O., puis réplique du vainqueur."""
    s = versus(6, 9, 4, 5200)()
    s.add("poke 2800 3260 1")
    s.add("poke 2800 3261 0")
    return s


PARTIES = Path(__file__).parent / "parties"
# Les dix personnages ; le dernier combat passe d'un décor en perspective à un décor à plans, une barre de vie toujours affichée.
PAIRS = ((0, 1, 3), (2, 3, 3), (4, 5, 3), (6, 7, 3), (8, 9, 3), (0, 5, 13))
TECHNIQUES = {f"techniques_{a}_{b}": (a, b, seed) for a, b, seed in PAIRS}


def techniques(name: str) -> Callable[[], Script]:
    """Combat où chaque joueur essaie toutes ses techniques. Les appuis ont été relevés une fois pour toutes : voir record."""
    def build() -> Script:
        s = Script(TECHNIQUES_END)
        s.lines += (PARTIES / f"{name}.txt").read_text().splitlines()
        return s
    return build


TECHNIQUES_END = 7000


def record() -> None:
    """Écrit les parties de techniques, jouées par le moteur : la manipulation à faire dépend de la situation."""
    for name, (a, b, seed) in TECHNIQUES.items():
        menus = versus(a, b, 0, 0)()
        menus.lines = [line for line in menus.lines if not line.startswith("end")]
        pads = _pads(menus, TECHNIQUES_END)
        with tempfile.NamedTemporaryFile("w", suffix=".txt") as f:
            f.write("".join(f"m {i} {pads[i][0]} {pads[i][1]}\n" for i in range(1, TECHNIQUES_END) if pads[i] != pads[i - 1]))
            f.flush()
            PARTIES.mkdir(exist_ok=True)
            (PARTIES / f"{name}.txt").write_text(_call("techniques", ROM, f.name, TECHNIQUES_END, seed))


# Partie : (scénario, dernière image). Toutes commencent à la mise sous tension.
GAMES = {
    "sol_0_3": (versus(0, 3, 0, 4200), 4200), "sol_7_8": (versus(7, 8, 1, 4200), 4200), "sol_1_2": (versus(1, 2, 2, 4200), 4200),
    "vol_0_5": (flight(0, 5, 0, 4200), 4200), "vol_4_1": (flight(4, 1, 1, 4200), 4200), "ko_6_9": (knockout, 5200),
    "menus": (SCENARIOS["versus_cpu"], 2400), "options": (SCENARIOS["options"], 2600), "essai": (SCENARIOS["practice"], 2400),
    "intro": (intro, 6700), "tournoi": (tournament_computer, 10200), "histoire": (SCENARIOS["story"], 5000),
    "fin": (ending, 7000), "dernier": (epilogue, 5500), "continuer": (defeat, 3500), "decors": (stage_viewer, 2310),
    **{name: (techniques(name), TECHNIQUES_END) for name in TECHNIQUES},
}


class EngineError(RuntimeError):
    pass


class Picture(NamedTuple):
    """Une image rejouée. `kind` : t, trame ; r, trame précédente pas finie ; -, chargement."""
    number: int
    kind: str
    mode: int
    step: int
    wrong: int           # lignes différentes
    first: int
    last: int
    unknown: int         # parmi elles, celles qui ne montrent pas non plus l'état d'avant le travail de la trame
    unsupported: int
    clocks: int          # durée estimée du travail


@dataclass
class Result:
    name: str
    pictures: list[Picture]
    lates: tuple[int, int, int]                   # images en retard : dans Mesen, prévues, communes
    loads: list[tuple[int, int, float]]           # (image, durée dans Mesen, durée prévue), en images
    changes: list[tuple[int, int, float]]         # de même, pour les changements de décor en plein combat
    places: list[tuple[int, bool, int]]           # moteur laissé à son rythme : (mode, chargement, images)
    places_expected: list[tuple[int, bool, int]]  # les mêmes dans Mesen


def engine_check() -> Path:
    path = Path(os.environ.get("ENGINE_CHECK", REPO / "build/engine_check"))
    if not path.exists():
        raise EngineError(f"{path} absent : cmake --build build")
    return path


def _call(*args: object, sound: Path | None = None) -> str:
    """`sound` : dossier où écrire le son du moteur."""
    extra = {"ENGINE_SOUND": str(sound)} if sound else {}
    done = subprocess.run([str(engine_check()), *map(str, args)], capture_output=True, text=True, timeout=120, env=os.environ | extra)
    if done.returncode:
        raise EngineError(done.stderr.strip())
    return done.stdout


def _pads(script: Script, end: int) -> list[tuple[int, int]]:
    pads = [[0] * (end + 2), [0] * (end + 2)]
    for words in map(str.split, script.lines):
        if words[0] == "pad":
            mask = sum(BUTTONS[b] for b in words[4].split("+"))
            for i in range(int(words[2]), min(int(words[3]), end) + 1):
                pads[int(words[1]) - 1][i] |= mask
    return list(zip(*pads))


def trace(name: str) -> Path:
    """Joue la partie dans Mesen, sauf si elle l'a déjà été, et écrit ce que le moteur doit rejouer."""
    build, end = GAMES[name]
    folder, script = FOLDER / name, build()
    pads = _pads(script, end)
    script.lines[0] = f"end {end}"
    for line in ("fast", "sound", f"snap {end} {end} 1", f"pictures 1 {end}"):
        script.add(line)
    note, pending = folder / "scenario.txt", folder / "en_cours.txt"
    if not note.exists() or note.read_text() != script.text():
        folder.mkdir(parents=True, exist_ok=True)
        pending.write_text(script.text())
        done = subprocess.run([HD_TRACE, ROM, pending, folder], capture_output=True, text=True)
        if done.returncode:
            raise EngineError(f"{name} : {done.stderr.strip()}")
        pending.replace(note)
    events = []
    for words in map(str.split, script.lines):
        if words[0] == "poke":
            guard = [int(w, 16) for w in words[4:6]] or [0, 0]
            events.append((int(words[1]), 0, f"p {words[1]} {int(words[2], 16)} {int(words[3], 16)} {guard[0]} {guard[1]}"))
    for frame, seed, late in interruptions(folder):
        if frame <= end:
            events.append((frame, 1, f"{'r' if late else 't'} {frame} {seed} {pads[frame][0]} {pads[frame][1]}"))
    (folder / "play.txt").write_text("".join(e[2] + "\n" for e in sorted(events, key=lambda e: e[:2])))
    (folder / "pads.txt").write_text("".join(f"m {i} {pads[i][0]} {pads[i][1]}\n" for i in range(1, end + 1) if pads[i] != pads[i - 1]))
    return folder


def _places(rows: list[tuple[int, bool]]) -> list[tuple[int, bool, int]]:
    return [(*key, len(list(group))) for key, group in groupby(rows)]


def play(name: str) -> Result:
    folder, end = trace(name), GAMES[name][1]
    pictures = []
    for words in map(str.split, _call("replay", ROM, folder / "play.txt", folder / "pictures.bin").splitlines()):
        pictures.append(Picture(int(words[0]), words[1], *map(int, words[2:])))
    if [p.number for p in pictures] != list(range(1, end + 1)):
        raise EngineError(f"{name} : {len(pictures)} images au lieu de {end}")
    expected, predicted, common, loads, changes = 0, 0, 0, [], []
    i = 0
    while i < end:
        start, clocks, lates, guessed, waiting = i, pictures[i].clocks, 0, 0, 0
        i += 1
        if pictures[start].kind != "t":
            continue
        while i < end and pictures[i].kind != "t":
            left = clocks - (i - start) * PICTURE_CLOCKS > 0
            clocks += pictures[i].clocks
            lates, guessed = lates + (pictures[i].kind == "r"), guessed + (left and pictures[i].kind == "r")
            waiting, i = waiting + (pictures[i].kind == "-"), i + 1
        if i == end:                                # la partie s'arrête avant la fin de ce travail
            break
        if waiting > 2:
            loads.append((pictures[start].number, i - start, clocks / PICTURE_CLOCKS))
        else:
            if pictures[start].mode == 1 and pictures[start].step & 0x3F in (7, 14) and lates > 3:
                changes.append((pictures[start].number, i - start, clocks / PICTURE_CLOCKS))
            expected, common = expected + lates, common + guessed
            predicted += guessed if lates else clocks > PICTURE_CLOCKS
    free = [(int(w[2]), w[1] == "-") for w in map(str.split, _call("run", ROM, folder / "pads.txt", end).splitlines())]
    return Result(name, pictures, (expected, predicted, common), loads, changes, _places(free), _places([(p.mode, p.kind == "-") for p in pictures]))


def play_all(names=tuple(GAMES), work: Callable = play) -> list:
    """Mesen d'abord, une partie par cœur ; chaque partie n'y est jouée qu'une fois."""
    with ThreadPoolExecutor(min(4, os.cpu_count() or 1)) as pool:
        return list(pool.map(work, names))


def write_png(path: Path, picture: bytes) -> None:
    """`picture` : mots BGR555."""
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    words = struct.unpack(f"<{WIDTH * HEIGHT}H", picture)
    color = lambda w: bytes((c << 3 | c >> 2) for c in (w & 31, w >> 5 & 31, w >> 10 & 31))
    lines = b"".join(b"\0" + b"".join(map(color, words[y:y + WIDTH])) for y in range(0, WIDTH * HEIGHT, WIDTH))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", WIDTH, HEIGHT, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(lines)) + chunk(b"IEND", b""))


def picture(name: str, number: int) -> Path:
    folder = trace(name)
    _call("run", ROM, folder / "pads.txt", number, number, folder)
    raw, out = folder / f"image_{number}.bin", folder / f"image_{number}.png"
    write_png(out, raw.read_bytes())
    return out


def report(results: list[Result]) -> str:
    lines = ["# Moteur comparé à Mesen", "", "Fichier produit par `python -m verification.engine`.", "",
             "| Partie | Images | Différentes | En retard : Mesen | prévues | communes |", "|---|---:|---:|---:|---:|---:|"]
    for r in results:
        lines.append(f"| {r.name} | {len(r.pictures)} | {sum(p.wrong > 0 for p in r.pictures)} | {r.lates[0]} | {r.lates[1]} | {r.lates[2]} |")
    everything = [p for r in results for p in r.pictures]
    lines += ["", f"Total : {len(everything)} images, {sum(p.wrong > 0 for p in everything)} différentes.", "",
              "| Mode | Images | Différentes |", "|---|---:|---:|"]
    for mode in sorted({p.mode for p in everything}):
        mine = [p for p in everything if p.mode == mode]
        lines.append(f"| {MODES[mode]} | {len(mine)} | {sum(p.wrong > 0 for p in mine)} |")
    lines += ["", "## Chargements, en images", "", "| Partie | Image | Mesen | Prévu |", "|---|---:|---:|---:|"]
    lines += [f"| {r.name} | {at} | {real} | {guess:.0f} |" for r in results for at, real, guess in r.loads]
    lines += ["", "## Changements de décor en plein combat, en images", "", "| Partie | Image | Mesen | Prévu |", "|---|---:|---:|---:|"]
    lines += [f"| {r.name} | {at} | {real} | {guess:.0f} |" for r in results for at, real, guess in r.changes]
    lines += ["", "## Images différentes", ""]
    lines += [f"- {r.name} {p.number}, {MODES[p.mode]} : {p.wrong} lignes, de {p.first} à {p.last}" for r in results for p in r.pictures if p.wrong]
    return "\n".join(lines) + "\n"


def main() -> None:
    if len(sys.argv) == 3:
        print(picture(sys.argv[1], int(sys.argv[2])))
        return
    text = report(play_all())
    REPORT.write_text(text)
    print("\n".join(text.splitlines()[4:42]))


if __name__ == "__main__":
    main()
