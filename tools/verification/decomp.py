"""Compare le code reconstruit à l'original : python3 -m verification.decomp [check | tour | table]

check  joue des combats dans la console minimale (hd_check) et compare, sur la ROM locale :
         - la console elle-même à Mesen, image par image, dans quatre combats ;
         - chaque appel d'une routine à sa version C, sur le même état d'entrée, puis des variantes de ces états ;
         - des combats entiers où le code C remplace l'original.
       Résultats dans reports/decompilation.md. Les combats sont préparés une fois, dans reports/decomp.
tour   joue 175 combats de plus avec les techniques des dix personnages, où le code C remplace l'original, et relève les états
       par lesquels les combattants sont passés, les étapes et les décors. Résultats dans reports/decompilation_tour.md.
table  met à jour docs/decompilation.md, qui n'a besoin que du registre et des commentaires du code C.
"""
from __future__ import annotations

import argparse
import fcntl
import os
import re
import struct
import subprocess
import sys
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

from rom_analyzer.locate import REPO, find_rom
from snes.rom import RomError, load_rom
from tracing.__main__ import HD_TRACE
from tracing.scenarios import SCENARIOS, defeat, ending, epilogue, flight, intro, tournament_computer, versus
from tracing.traces import Snapshot, interruptions, snapshots

FIGHTS = REPO / "reports/decomp"
REPORT = REPO / "reports/decompilation.md"
TOUR_REPORT = REPO / "reports/decompilation_tour.md"
TABLE = REPO / "docs/decompilation.md"
WRAM, IRAM, BWRAM, LOW = 0x20000, 0x800, 0x2000, 0x2000
JOBS = min(4, os.cpu_count() or 1)

# Parties relevées dans Mesen image par image : (scénario, image de départ, dernière image). 0 : depuis la mise sous tension.
TRACED = {
    "mesen_0_3": (versus(0, 3, 0, 4200), 2620, 4200), "mesen_7_8": (versus(7, 8, 1, 4200), 2700, 4200),
    "mesen_vol_0_5": (flight(0, 5, 0, 4200), 2620, 4200), "mesen_vol_4_1": (flight(4, 1, 1, 4200), 2700, 4200),
    "mesen_menus": (SCENARIOS["versus_cpu"], 0, 2400), "mesen_options": (SCENARIOS["options"], 0, 2600),
    "mesen_essai": (SCENARIOS["practice"], 0, 2400), "mesen_intro": (intro, 0, 6700),
    "mesen_tournoi": (tournament_computer, 0, 10200), "mesen_histoire": (SCENARIOS["story"], 0, 5000),
    "mesen_fin": (ending, 1000, 7000), "mesen_dernier": (epilogue, 2120, 5500), "mesen_continuer": (defeat, 1000, 3500),
}
# États de départ relevés dans Mesen, d'où hd_check joue avec des manettes tirées au hasard.
PAIRS = ((0, 1, 0), (2, 3, 1), (4, 5, 2), (6, 7, 0), (8, 9, 1))
STARTS = {f"sol_{a}_{b}": (versus, a, b, s, (2700,)) for a, b, s in PAIRS}
STARTS |= {f"vol_{a}_{b}": (flight, a, b, s, (3300, 3301, 3600, 3601)) for a, b, s in PAIRS}
# Suffixe : (joueurs confiés à l'ordinateur, ki de départ imposé, trames, genre de manettes).
PLAYS = {"techniques": ((), None, 2500, "techniques"), "ordinateur": ((0x3100, 0x3200), None, 2500, "hasard"),
         "ko": ((0x3200,), 25, 900, "hasard")}
# Combats pris dès leur préparation ($0E:8004), sur l'état de sol_0_1 modifié :
# (personnages, suite de décors, type de partie, démonstration, trames, graine).
PREPARED = {f"suite_{circuit}": (pair, circuit, *rest) for pair, circuit, *rest in (
    ((0, 1), 0, 1, 0, 900, 3), ((2, 5), 6, 1, 0, 2000, 2), ((3, 6), 10, 0, 0, 2000, 3), ((8, 8), 16, 0, 0, 1500, 5),
    ((9, 4), 19, 1, 0, 1500, 6), ((7, 3), 22, 2, 0, 1500, 7), ((5, 0), 24, 1, 0, 1500, 8), ((0, 0), 5, 3, 1, 1500, 9))}
# Autres modes pris dès leur préparation, sur le même état : (mode, type de partie, ki des joueurs, octets modifiés, trames, graine).
STORY = lambda fight, left=3: {0x1B28: fight, 0x1B29: 0, 0x1AFD: left, 0x1AFE: 0, 0x1AF9: int(fight > 0), 0x1AFA: 0}
MODES = {
    **{f"tournoi_{seed}": (7, 2, 400, {0x1AC9: 60, 0x1ACA: 0, 0x1ACF: 60, 0x1AD0: 0}, 5000, seed) for seed in (1, 2, 3)},
    **{f"replique_{seed}": (9, 1, ki, {0x1A95: seed & 1, 0x1A97: 0}, 1500, seed) for seed, ki in ((1, (400, 0)), (2, (0, 400)), (3, (0, 0)))},
    **{f"histoire_{fight}_{'gagne' if ki else 'perdu'}": (10, 0, ki, STORY(fight), 1800, 2 * fight + 1)
       for fight, ki in ((0, 400), (1, 0), (1, 400), (3, 400), (4, 0), (4, 400), (5, 400), (6, 0), (6, 400), (7, 400), (8, 400), (9, 400),
                         (10, 0), (11, 400), (12, 400), (13, 400), (14, 400))},
    "histoire_essais_1": (10, 0, 400, STORY(13, 1), 1200, 1), "histoire_essais_2": (10, 0, 400, STORY(14, 2), 1200, 1),
    "continuer_3": (11, 0, 0, STORY(3), 1500, 1), "continuer_1": (11, 0, 0, STORY(5, 1), 1500, 2), "continuer_0": (11, 0, 0, STORY(8, 0), 1800, 3),
    "fin": (12, 0, 400, {0x1B24: 0, 0x1B25: 0}, 6000, 1), "generique": (14, 0, 400, {0x1B24: 3, 0x1B25: 0}, 20500, 1),
    "generique_court": (14, 0, 400, {0x1B24: 0, 0x1B25: 0}, 19800, 1),
}
# Combats presque finis (25 de ki), puis ce qui les suit : (type de partie, démonstration, octets modifiés, trames, graine).
BRACKET = {0x1AB7 + n: n for n in range(8)} | {0x1AA5 + n: (n // 2) * (1 - n % 2) for n in range(16)}
ENDED = {
    "suivi_histoire_1": (0, 0, STORY(1), 2600, 1), "suivi_histoire_3": (0, 0, STORY(3), 2600, 2), "suivi_histoire_15": (0, 0, STORY(15), 2600, 3),
    "suivi_tournoi_1": (2, 0, BRACKET | {0x1AB5: 1, 0x1AF7: 0}, 3000, 1), "suivi_tournoi_7": (2, 0, BRACKET | {0x1ABF + n: w for n, w in enumerate((1, 3, 5, 7, 3, 7, 0))} | {0x1AB5: 7, 0x1AF7: 0}, 3000, 2),
    "suivi_versus": (1, 0, {}, 3000, 3), "suivi_demo": (1, 1, {}, 1500, 4),
}
# Sessions jouées au hasard dans les menus depuis la mise sous tension : autant de graines, et la durée au plus.
MENUS = {f"menus_{seed}": (6000, seed) for seed in (1, 2, 3, 5, 7, 9, 11, 13, 15, 17, 19, 21)}
# Sessions du menu d'essai, où rien ne mène dans une partie normale.
TESTS = {f"essai_{seed}": (4000, seed) for seed in (1, 2, 3, 4)}
# Routines qui tiennent dans une table de cas : assez de variantes pour les voir tous.
DEEP = {"stage_next": 8000}


# Sauts vers les modes et vers les commandes du SA-1 : chaque destination est une routine à part, reconstruite ou non.
SEPARATE = {("S-CPU", 0x009312), ("S-CPU", 0x00944B), ("SA-1", 0x008097)}


class CheckError(Exception):
    pass


def hd_check() -> Path:
    path = Path(os.environ.get("HD_CHECK", REPO / "build/hd_check"))
    if not path.exists():
        raise CheckError("hd_check absent (cmake -S . -B build -G Ninja && cmake --build build)")
    return path


def run(*args: object) -> str:
    done = subprocess.run([str(hd_check()), *map(str, args)], capture_output=True, text=True, timeout=120)
    if done.returncode not in (0, 1):
        raise CheckError(f"hd_check {args[0]} {args[2] if len(args) > 2 else ''} : {done.stderr.strip()}")
    return done.stdout


# --- Combats

def _trace(rom: Path, folder: Path, build, end: int, *lines: str) -> bool:
    """Joue un scénario dans Mesen, sauf s'il l'a déjà été ; rend vrai s'il vient de l'être."""
    script = build()
    script.lines[0] = f"end {end}"
    for line in ("fast", *lines):
        script.add(line)
    note = folder / "scenario.txt"
    if note.exists() and note.read_text() == script.text():
        return False
    folder.mkdir(parents=True, exist_ok=True)
    pending = folder / "en_cours.txt"
    pending.write_text(script.text())
    done = subprocess.run([HD_TRACE, rom, pending, folder], capture_output=True, text=True)
    if done.returncode:
        raise CheckError(f"{folder.name} : {done.stderr.strip()}")
    pending.replace(note)
    return True


def _state(path: Path) -> bytearray:
    return bytearray(path.read_bytes()[:WRAM + IRAM + BWRAM])


def _settled(s: Snapshot) -> bool:
    """Hors d'une trame en cours ($3E) et d'un changement de mode ($32 est le mode demandé, $36 celui des interruptions)."""
    return not s.byte(0x3E) and s.byte(0x32) == s.byte(0x36)


def _aligned(folder: Path) -> list[tuple[int, Snapshot, Snapshot | None]]:
    """Trames complètes d'un relevé de Mesen : (graine à l'entrée, image qui suit l'interruption, première image où tout est posé).
    Celle-ci manque quand une préparation finit entre le relevé d'une image et l'interruption suivante : la trame est jouée, pas
    comparée."""
    shots = {s.frame: s for s in snapshots(folder)}
    starts = [(frame, seed) for frame, seed, busy in interruptions(folder) if not busy and frame in shots and frame - 1 in shots]
    out = []
    for (frame, seed), (following, _) in zip(starts, [*starts[1:], (max(shots) + 1, 0)]):
        ends = [shots[f] for f in range(frame, following) if f in shots and _settled(shots[f])][:1]
        out.append((seed, shots[frame], ends[0] if ends else None))
    return out


def _traced(rom: Path, name: str) -> str:
    folder = FIGHTS / name
    build, start, end = TRACED[name]
    lines = (f"dump {start}", f"snap {start} {end} 1") if start else (f"snap 1 {end} 1",)
    if not (folder / "interruptions.bin").exists():
        (folder / "scenario.txt").unlink(missing_ok=True)
    if _trace(rom, folder, build, end, *lines) or not (folder / "frames.bin").exists():
        (folder / "state.bin").write_bytes(_state(folder / f"dump_{start}.bin") if start else b"")
        (folder / "frames.bin").write_bytes(b"".join(
            struct.pack("<HHH", seed, after.word(0x6C), after.word(0x6E)) for seed, after, _ in _aligned(folder)))
    return name


def _start(rom: Path, name: str) -> str:
    scenario, a, b, seed, dumps = STARTS[name]
    _trace(rom, FIGHTS / f"depart_{name}", scenario(a, b, seed, dumps[-1] + 800), dumps[-1] + 5, *(f"dump {d}" for d in dumps))
    return name


def _begin(start: str, computer: tuple[int, ...], ki: dict[int, int]) -> bytearray:
    """État de départ d'un combat : le premier relevé pris en plein combat (étape 4), dans le bon genre de décor, et hors d'une image
    de retard ($3E), car la console attendrait sans fin la suite d'une trame qu'elle n'a pas commencée."""
    iram = lambda s, a: s[WRAM + a - 0x3000] | s[WRAM + a - 0x2FFF] << 8
    for path in sorted((FIGHTS / f"depart_{start}").glob("dump_*.bin")):
        s = _state(path)
        if (s[0x32] == 1 and s[0x37] & 0x3F == 4 and not s[0x3E] and iram(s, 0x3160) and iram(s, 0x3260)
                and bool(s[0x552]) == start.startswith("vol")):
            break
    else:
        raise CheckError(f"{start} : aucun relevé pendant un combat")
    for fighter in computer:
        s[WRAM + fighter - 0x3000 + 0x26] |= 0x10
    for fighter, value in ki.items():
        s[WRAM + fighter - 0x3000 + 0x60:WRAM + fighter - 0x3000 + 0x62] = struct.pack("<H", value)
    return s


def _play(rom: Path, name: str, state: bytes, count: int, seed: int, pads: str) -> str:
    folder = FIGHTS / name
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "state.bin").write_bytes(state)
    run("play", rom, folder / "state.bin", count, seed, folder / "frames.bin", pads)
    return name


def _played(rom: Path, start: str, suffix: str, seed: int) -> str:
    computer, ki, count, pads = PLAYS[suffix]
    return _play(rom, f"{start}_{suffix}", _begin(start, computer, dict.fromkeys((0x3100, 0x3200) if ki else (), ki)), count, seed, pads)


def _prepared(rom: Path, name: str, pair: tuple[int, int], circuit: int, kind: int, demo: int, count: int, seed: int) -> str:
    s = _before(1)
    s[0xDD], s[0x1A02], s[0x1B15], s[0x1B88] = circuit, kind, demo, 0
    s[WRAM + 0x100], s[WRAM + 0x200] = pair
    return _play(rom, name, s, count, seed, "techniques")


def _before(mode: int, ki: tuple[int, int] | None = None) -> bytearray:
    """Le bit 7 de $32 dit à hd_check de commencer par la préparation du mode."""
    s = _begin("sol_0_1", (), dict(zip((0x3100, 0x3200), ki)) if ki else {})
    s[0x32], s[0x37] = mode | 0x80, 0
    return s


def _mode_played(rom: Path, name: str, mode: int, kind: int, ki: int | tuple[int, int], changed: dict[int, int], count: int, seed: int) -> str:
    s = _before(mode, ki if isinstance(ki, tuple) else (ki, 400))
    s[0x1A02], s[0x1B15] = kind, 0
    for address, value in changed.items():
        s[address] = value
    return _play(rom, name, s, count, seed, "techniques")


def _ended(rom: Path, name: str, kind: int, demo: int, changed: dict[int, int], count: int, seed: int) -> str:
    s = _begin("sol_0_1", (0x3200,), {0x3100: 25, 0x3200: 25})
    for address, value in ({0x1A02: kind, 0x1B15: demo} | changed).items():
        s[address] = value
    return _play(rom, name, s, count, seed, "techniques")


def prepare_starts(rom: Path) -> None:
    if not HD_TRACE.exists():
        raise CheckError("hd_trace absent (scripts/bootstrap_tracer.sh)")
    FIGHTS.mkdir(parents=True, exist_ok=True)
    with open(FIGHTS / "verrou", "w") as lock, ThreadPoolExecutor(JOBS) as pool:
        fcntl.flock(lock, fcntl.LOCK_EX)           # check et tour peuvent être lancés ensemble
        list(pool.map(lambda n: _start(rom, n), STARTS))


def prepare(rom: Path) -> list[str]:
    prepare_starts(rom)
    with ThreadPoolExecutor(JOBS) as pool:
        traced = [pool.submit(_traced, rom, n) for n in TRACED]
        names = [f.result() for f in traced]
        jobs = [(s, p) for s in STARTS for p in PLAYS]
        made = [pool.submit(_played, rom, s, p, 7 * i + 1) for i, (s, p) in enumerate(jobs)]
        made += [pool.submit(_prepared, rom, n, *fight) for n, fight in PREPARED.items()]
        made += [pool.submit(_mode_played, rom, n, *session) for n, session in MODES.items()]
        made += [pool.submit(_ended, rom, n, *session) for n, session in ENDED.items()]
        made += [pool.submit(_play, rom, n, b"", count, seed, "menus") for n, (count, seed) in MENUS.items()]
        made += [pool.submit(_play, rom, n, _before(0), count, seed, "menus") for n, (count, seed) in TESTS.items()]
        return names + [f.result() for f in made]


# --- Comparaisons

def replay(rom: Path, name: str) -> tuple[int, str]:
    """Rejoue l'original dans la console et le compare à Mesen ; rend (trames, premier écart)."""
    folder = FIGHTS / name
    out = folder / "replay.bin"
    run("replay", rom, folder / "state.bin", folder / "frames.bin", out)
    ours, size, count = memoryview(out.read_bytes()), LOW + IRAM + BWRAM, 0
    # Non comparés : la graine $62, imposée ; $0525-$0527, versions des puces et numéro de trame lus à la mise sous tension ; la pile ; les dernières pages d'I-RAM, pile du SA-1.
    parts = ((0, 0x62), (0x64, 0x525), (0x528, 0x1F00), (LOW, LOW + 0x7C0), (LOW + IRAM, size))
    for i, (_, _, s) in enumerate(_aligned(folder)):
        mine = ours[i * size:(i + 1) * size]
        if len(mine) < size:
            return count, f"trame {i}, hors de la console"
        if not s:
            continue
        theirs = bytes(s.wram[:LOW]) + bytes(s.iram[:IRAM]) + bytes(s.bwram[:BWRAM])
        for a, b in parts:
            if mine[a:b] != theirs[a:b]:
                at = next(k for k in range(a, b) if mine[k] != theirs[k])
                return count, f"image {s.frame}, octet {at:04X}"
        count += 1
    out.unlink()
    return count, ""


@dataclass
class Result:
    cpu: str
    address: int
    name: str
    calls: int = 0
    variants: int = 0
    mismatches: int = 0
    first: str = ""
    code: set[int] = field(default_factory=set)
    covered: int = 0

    @property
    def proven(self) -> bool:
        return not self.mismatches and self.calls + self.variants > 0


def registry() -> list[Result]:
    rows = [line.split("\t") for line in run("list").splitlines()]
    return [Result("SA-1" if r[0] == "1" else "S-CPU", int(r[1], 16), r[2]) for r in rows]


def calls(rom: Path, name: str, variants: int, only: str = "") -> tuple[list[list[str]], bytes]:
    folder = FIGHTS / name
    out = folder / f"executed{only and '_' + only}.bin"
    text = run("calls", rom, folder / "state.bin", folder / "frames.bin", out, variants, *([only] if only else []))
    return [line.split("\t") for line in text.splitlines()], out.read_bytes()


def swap(rom: Path, name: str, only: str | None = None) -> tuple[int, str, int, int]:
    """Combat joué deux fois, sans puis avec le code C ; rend (trames identiques, premier écart, instructions d'origine
    interprétées dans chaque cas)."""
    folder = FIGHTS / name
    text = run("swap", rom, folder / "state.bin", folder / "frames.bin", *([only] if only else []))
    if found := re.search(r"^trames (\d+) (\d+) (\d+)$", text, re.M):
        return int(found[1]), "", int(found[2]), int(found[3])
    return 0, re.search(r"^trame .*", text, re.M)[0], 0, 0


def check(rom_path: Path, variants: int) -> dict:
    names = prepare(rom_path)
    results = {(r.cpu, r.address): r for r in registry()}
    with ThreadPoolExecutor(JOBS) as pool:
        replays = {n: pool.submit(replay, rom_path, n) for n in TRACED}
        compared = [pool.submit(calls, rom_path, n, variants) for n in names]
        compared += [pool.submit(calls, rom_path, names[-1], n, only) for only, n in DEEP.items()]
        swaps = {n: pool.submit(swap, rom_path, n) for n in names}
        executed = None
        for name, job in zip([*names, *DEEP], compared):
            rows, bits = job.result()
            executed = int.from_bytes(bits, "little") | (executed or 0)
            size = len(bits) // 2
            for cpu, address, _, n, v, _, bad, first in rows:
                r = results["SA-1" if cpu == "1" else "S-CPU", int(address, 16)]
                r.calls, r.variants, r.mismatches = r.calls + int(n), r.variants + int(v), r.mismatches + int(bad)
                r.first = r.first or (first and f"{name} : {first}")
        doc = {"replay": {n: j.result() for n, j in replays.items()}, "swap": {n: j.result() for n, j in swaps.items()}}
    _coverage(rom_path, results, executed.to_bytes(2 * size, "little"), size)
    doc["routines"] = list(results.values())
    return doc


# --- Tour des techniques

OBJECT_TABLES = ((0xB79F, 10), (0xB97E, 16), (0xBEEE, 7), (0xC03E, 15), (0xC4D4, 6), (0xC9F3, 13), (0xCFDA, 22), (0xC5E1, 11),
                 (0xD52A, 24), (0xDA10, 27), (0xE0ED, 39))      # par famille : table des routines, nombre de numéros
FIGHT_STEPS, STAGES = 37, 18
TOUR_CIRCUITS = 25          # un combat par suite de décors, dès sa préparation
TOUR_SEEDS = range(15)     # voir play dans hd_check.c : cinq graines par façon de jouer
LOW_KI = 80                # certaines techniques exigent moins de 81 de ki ($0D:F652)


def _toured(rom: Path, start: str, seed: int) -> tuple[str, int, str, Counter]:
    """Joue un combat puis le compare ; rend (nom, trames, premier écart, trames passées par (personnage, état) et par
    ("objet", personnage, famille, numéro))."""
    alone = {1: 0x3100, 2: 0x3200}.get(seed // 5)
    return _compare(rom, _play(rom, f"tour/{start}_{seed}", _begin(start, (), {alone: LOW_KI} if alone else {}), 2500, seed, "techniques"))


def _toured_circuit(rom: Path, circuit: int) -> tuple[str, int, str, Counter]:
    pair = (circuit % 10, (circuit + 1 + circuit // 10) % 10)
    return _compare(rom, _prepared(rom, f"tour/suite_{circuit}", pair, circuit, 1, 0, 2500, circuit % 5))


def _compare(rom: Path, name: str) -> tuple[str, int, str, Counter]:
    folder = FIGHTS / name
    text = run("swap", rom, folder / "state.bin", folder / "frames.bin")
    seen = Counter({(int(c), int(s, 16)): int(n) for c, s, n in re.findall(r"^état\t(\d+)\t(\w+)\t(\d+)$", text, re.M)})
    for c, family, number, n in re.findall(r"^objet\t(\d+)\t(\w)\t(\w+)\t(\d+)$", text, re.M):
        seen["objet", int(c), int(family, 16), int(number, 16)] = int(n)
    for what, number, n in re.findall(r"^(étape|décor)\t(\d+)\t(\d+)$", text, re.M):
        seen[what, int(number)] = int(n)
    if found := re.search(r"^trames (\d+) ", text, re.M):
        for path in folder.iterdir():              # un combat identique se rejoue en une seconde : rien à garder
            path.unlink()
        folder.rmdir()
        return name, int(found[1]), "", seen
    return name, 0, re.search(r"^trame .*", text, re.M)[0], seen


def state_routines(rom: bytes) -> dict[int, set[tuple[int, int]]]:
    """Routine d'état -> couples (personnage, état) qui y mènent, d'après les tables de $0F:8061."""
    at = lambda a: (a >> 16 & 0x7F) * 0x8000 + (a & 0x7FFF)
    word = lambda a: rom[at(a)] | rom[at(a) + 1] << 8
    out: dict[int, set[tuple[int, int]]] = {}
    for character in range(10):
        table = 0x0F0000 | word(0x0F8061 + 2 * character)
        for state in range(256):
            entry = table + 3 * state
            out.setdefault(word(entry) | rom[at(entry + 2)] << 16, set()).add((character, state))
    return out


def object_routines(rom: bytes) -> dict[int, set[tuple[int, int]]]:
    """Routine d'objet -> couples (famille, numéro) qui y mènent, d'après les onze tables de $0F."""
    word = lambda a: rom[0x78000 + (a & 0x7FFF)] | rom[0x78000 + (a & 0x7FFF) + 1] << 8
    out: dict[int, set[tuple[int, int]]] = {}
    for family, (table, count) in enumerate(OBJECT_TABLES):
        for number in range(count):
            out.setdefault(0x0F0000 | word(table + 2 * number), set()).add((family, number))
    return out


def tour(rom_path: Path) -> dict:
    prepare_starts(rom_path)
    seen: Counter = Counter()
    with ThreadPoolExecutor(JOBS) as pool:
        jobs = [pool.submit(_toured, rom_path, s, n) for n in TOUR_SEEDS for s in STARTS]
        jobs += [pool.submit(_toured_circuit, rom_path, n) for n in range(TOUR_CIRCUITS)]
        fights = [f.result() for f in jobs]
    for *_, states in fights:
        seen += states
    names = {r.address: r.name for r in registry() if r.cpu == "S-CPU"}
    rom = load_rom(rom_path).data
    name = lambda a: f"{names[a]} {_address(a)}"
    states = {name(a): sum(seen[u] for u in users) for a, users in state_routines(rom).items() if a in names}
    objects = {name(a): sum(n for k, n in seen.items() if k[0] == "objet" and k[2:] in users)
               for a, users in object_routines(rom).items() if a in names}
    owners: dict[int, set[int]] = {}
    for k in seen:
        if k[0] == "objet":
            owners.setdefault(k[2], set()).add(k[1])
    return {"fights": [f[:3] for f in fights], "states": states, "objects": objects, "owners": owners,
            "steps": [seen["étape", n] for n in range(FIGHT_STEPS)], "stages": [seen["décor", n] for n in range(STAGES)]}


def write_tour(doc: dict) -> None:
    missing = {k: sorted(n for n, frames in doc[k].items() if not frames) for k in ("states", "objects")}
    lines = ["# Tour des techniques", "", "Généré par `python3 -m verification.decomp tour`.", "",
             f"{len(doc['fights'])} combats, {sum(f[1] for f in doc['fights'])} trames identiques avec le code C.",
             f"{len(doc['states']) - len(missing['states'])} routines d'état jouées sur {len(doc['states'])}.",
             f"{len(doc['objects']) - len(missing['objects'])} routines d'objet jouées sur {len(doc['objects'])}.",
             "", "## Écarts", ""]
    lines += [f"- {n} : {bad}" for n, _, bad in doc["fights"] if bad] or ["Aucun."]
    lines += ["", "## Routines d'état jamais jouées ici", "", *(f"- `{n}`" for n in missing["states"])]
    lines += ["", "## Routines d'objet jamais jouées ici", "", *(f"- `{n}`" for n in missing["objects"])]
    lines += ["", "## Personnages dont les objets sont de chaque famille", ""]
    lines += [f"- famille {family:X} : {', '.join(map(str, sorted(who)))}" for family, who in sorted(doc["owners"].items())]
    for what, frames in (("étape du combat", doc["steps"]), ("décor", doc["stages"])):
        lines += ["", f"## Trames par {what}", "", ", ".join(f"{n} : {count}" for n, count in enumerate(frames))]
    TOUR_REPORT.write_text("\n".join(lines) + "\n", encoding="utf-8")



def _jump_target(rom: bytes, offset: int, pc: int) -> int | None:
    """Destination d'un branchement ou d'un saut direct ; None pour toute autre instruction."""
    op, low = rom[offset], rom[offset + 1] | rom[offset + 2] << 8
    if op in (0x10, 0x30, 0x50, 0x70, 0x80, 0x90, 0xB0, 0xD0, 0xF0):
        return pc & 0xFF0000 | (pc + 2 + (low & 0xFF ^ 0x80) - 0x80) & 0xFFFF
    if op == 0x82:
        return pc & 0xFF0000 | (pc + 3 + low) & 0xFFFF
    if op == 0x4C:
        return pc & 0xFF0000 | low
    return low | rom[offset + 3] << 16 if op == 0x5C else None


def homes(rom: bytes, a, cpu: str, owner: dict[int, int], starts: set[int]) -> tuple[dict[int, int], dict[int, int]]:
    """Rend (routine d'origine -> routine du registre où elle est contrôlée, instruction -> routine d'origine). Une routine est contrôlée
    par elle-même, ou par celle qui l'atteint par un appel, un saut ou une table : l'original l'exécute alors pendant la comparaison."""
    tracer, owner = a.tracers[cpu], dict(owner)
    for start in starts:                           # point de départ choisi au milieu d'une routine : les vecteurs mènent plus loin d'un saut
        if (old := owner.get(start, start)) != start:
            end = min((f for f in set(owner.values()) | starts if f > start), default=1 << 24)
            owner |= {pc: start for pc, o in owner.items() if o == old and start <= pc < end}
    links = defaultdict(set)
    for (pc, *_), switch in tracer.dispatches.items():
        if (cpu, pc) not in SEPARATE:
            links[owner.get(pc)] |= {owner.get(t, t) for t in switch.targets}
    for target, function in tracer.functions.items():
        for caller in function.callers:
            links[owner.get(caller)].add(owner.get(target, target))
    for pc, func in owner.items():
        offset = a.bus.rom_offset(pc)              # hors de la ROM : $43:F810, où mène le vecteur COP
        if offset is not None and (target := _jump_target(rom, offset, pc)) in owner:
            links[func].add(owner[target])
    found, waiting = {s: s for s in starts}, sorted(starts)
    while waiting:
        at = waiting.pop(0)
        for target in sorted(links[at] - found.keys()):
            found[target] = found[at]
            waiting.append(target)
    return found, owner


def _coverage(rom_path: Path, results: dict, bits: bytes, size: int) -> None:
    """Part des instructions de chaque routine exécutées pendant ces comparaisons."""
    from disassembler.annotations import load_annotations
    from disassembler.system import analyze
    from rom_analyzer.identify import identify
    from snes.header import find_header
    from tracing.routines import owners
    rom = load_rom(rom_path)
    a = analyze(rom, find_header(rom), annotations=load_annotations(identify(rom)["hashes"]["sha256"]))
    for cpu, first in (("S-CPU", 0), ("SA-1", size)):
        starts = {address for who, address in results if who == cpu}
        inside, owner = homes(rom.data, a, cpu, owners(a, cpu), starts)
        for pc, func in owner.items():
            if func in inside:
                results[cpu, inside[func]].code.add(pc)
        for (who, _), r in results.items():
            if who == cpu:
                r.covered = sum(bits[first + o // 8] >> (o % 8) & 1 for o in map(a.bus.rom_offset, r.code) if o is not None)


def failures(doc: dict) -> list[str]:
    out = [f"console, {n} : {bad}" for n, (_, bad) in doc["replay"].items() if bad]
    out += [f"{r.name} : {r.mismatches} écart(s), {r.first}" for r in doc["routines"] if r.mismatches]
    out += [f"{r.name} : jamais comparée" for r in doc["routines"] if not r.calls + r.variants]
    return out + [f"remplacement, {n} : {bad}" for n, (_, bad, *_) in doc["swap"].items() if bad]


def write_report(doc: dict) -> None:
    rows = doc["routines"]
    before, after = (sum(s[i] for s in doc["swap"].values()) for i in (2, 3))
    lines = ["# Contrôle du code reconstruit", "", "Fichier local, écrit par `python3 -m verification.decomp check`.", "",
             f"- Console et Mesen : {sum(n for n, _ in doc['replay'].values())} trames identiques.",
             f"- Appels comparés : {sum(r.calls for r in rows)} ; variantes : {sum(r.variants for r in rows)} ; "
             f"écarts : {sum(r.mismatches for r in rows)}.",
             f"- Combats joués avec le code C : {sum(s[0] for s in doc['swap'].values())} trames identiques.",
             f"- Instructions d'origine exécutées dans ces combats : {before} ; encore interprétées avec le code C : {after} "
             f"({100 * after / max(before, 1):.1f} %).", "",
             "« Instructions » : exécutées pendant ces comparaisons, sur le total de la routine d'origine.", "",
             "| Routine | Processeur | Adresse | Appels | Variantes | Écarts | Instructions |", "|---|---|---|---:|---:|---:|---:|"]
    for r in sorted(rows, key=lambda r: (r.cpu, r.address)):
        lines.append(f"| `{r.name}` | {r.cpu} | `{_address(r.address)}` | {r.calls} | {r.variants} | {r.mismatches} | {r.covered}/{len(r.code)} |")
    problems = failures(doc)
    lines += ["", "## Écarts", ""] + ([f"- {p}" for p in problems] or ["Aucun."])
    REPORT.parent.mkdir(exist_ok=True)
    REPORT.write_text("\n".join(lines) + "\n", encoding="utf-8")


# --- État des fonctions, sans la ROM

def _address(a: int) -> str:
    return f"${a >> 16:02X}:{a & 0xFFFF:04X}"


def sources() -> dict[str, str]:
    return {str(p.relative_to(REPO)): p.read_text(encoding="utf-8") for p in sorted((REPO / "decomp").rglob("*.c"))}


def described(files: dict[str, str]) -> dict[str, str]:
    """Adresse -> fichier dont un commentaire la documente en tête de fonction ou de groupe. « $A à $B » documente l'intervalle."""
    out: dict[str, str] = {}
    known = [_address(r.address) for r in registry()]
    for path, text in files.items():
        for comment in re.findall(r"/\*.*?\*/", text, re.S):
            if re.search(r"S-CPU|SA-1", comment):
                for address in re.findall(r"\$[0-9A-F]{2}:[0-9A-F]{4}", comment):
                    out.setdefault(address, path)
                for first, last in re.findall(r"(\$[0-9A-F]{2}:[0-9A-F]{4}) à (\$[0-9A-F]{2}:[0-9A-F]{4})", comment):
                    for address in known:
                        if first <= address <= last:
                            out.setdefault(address, path)
    return out


def table() -> str:
    text = TABLE.read_text(encoding="utf-8")
    files = sources()
    where = described(files)
    rows = ["| Adresse | Processeur | Fonction | Fichier |", "|---|---|---|---|"]
    for r in sorted(registry(), key=lambda r: (where.get(_address(r.address), ""), r.address, r.cpu)):
        rows.append(f"| `{_address(r.address)}` | {r.cpu} | `{r.name}` | `{where.get(_address(r.address), '?')}` |")
    return re.sub(r"(<!-- registre -->\n).*?(<!-- fin -->)", lambda m: m[1] + "\n".join(rows) + "\n" + m[2], text, flags=re.S)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="verification.decomp", description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--rom")
    parser.add_argument("command", nargs="?", default="check", choices=("check", "tour", "table"))
    parser.add_argument("--variants", type=int, default=30, help="variantes par état d'entrée retenu")
    args = parser.parse_args(argv)
    try:
        if args.command == "table":
            TABLE.write_text(table(), encoding="utf-8")
            return 0
        if args.command == "tour":
            doc = tour(find_rom(args.rom))
            write_tour(doc)
            bad = [f"{n} : {text}" for n, _, text in doc["fights"] if text]
            print("\n".join(bad[:20]) or "Aucun écart.")
            for kind, what in (("states", "d'état"), ("objects", "d'objet")):
                print(f"{sum(n > 0 for n in doc[kind].values())} routines {what} jouées sur {len(doc[kind])}.")
            print(f"Rapport : {TOUR_REPORT}")
            return 1 if bad else 0
        doc = check(find_rom(args.rom), args.variants)
    except (RomError, CheckError) as err:
        print(f"Erreur : {err}", file=sys.stderr)
        return 2
    write_report(doc)
    problems = failures(doc)
    print("\n".join(problems[:20]) or "Aucun écart.")
    print(f"Rapport : {REPORT}")
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
