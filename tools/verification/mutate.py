"""Glisse des fautes au hasard dans le C reconstruit et compte celles que le contrôle signale.

    python3 -m verification.mutate 36 5                       36 fautes, graine 5, dans tout decomp/
    python3 -m verification.mutate 36 5 decomp/main_cpu/damage.c

À lancer après `python3 -m verification.decomp check`, qui prépare les combats. Rien n'est modifié dans le dépôt : chaque faute est
faite dans une copie temporaire. Seules les routines que la faute concerne sont comparées, avec autant de variantes que le contrôle
complet en essaie sur tous ses combats.
"""
from __future__ import annotations

import random
import re
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from .decomp import FIGHTS, JOBS, REPO, hd_check

# Parties essayées, d'après le fichier : la première ligne qui convient.
COMBATS = ("sol_0_1_techniques", "suite_6", "vol_8_9_techniques", "sol_4_5_ko", "vol_2_3_ko")
SESSIONS = tuple((re.compile(files), sessions) for files, sessions in (
    (r"test_menu\.c", ("essai_1", "essai_2", "essai_3", "menus_1")),
    (r"zoom\.c", ("essai_1", COMBATS[0])),
    (r"tournament\.c", ("tournoi_1", "tournoi_3", "mesen_tournoi", "suivi_tournoi_7")),
    (r"(story|dialogue|quote)\.c", ("histoire_1_gagne", "histoire_6_perdu", "histoire_13_gagne", "histoire_0_gagne", "histoire_9_gagne",
                                   "histoire_14_gagne", "replique_1", "replique_2", "fin")),
    (r"continue\.c", ("continuer_3", "continuer_1", "continuer_0")),
    (r"ending\.c", ("fin", "mesen_dernier", "generique", "generique_court")),
    (r"/menus/|palettes\.c|text_map\.c|modes\.c|frame\.c|startup\.c|display\.c",
     ("menus_1", "menus_5", "mesen_options", "menus_11", "mesen_intro", COMBATS[0])),
    ("", COMBATS)))
DRIVER = ("channels.c", "driver.c", "tracks.c")    # pilote sonore : un autre programme de contrôle
SONGS = (1, 7, 14, 19)
SPOT = re.compile(r"\b(0x[0-9A-F]+|\d+)\b|>=|<(?![=<])|==")
FUNCTION = re.compile(r"^(?:static )?[a-z_0-9]+ \**([a-z_0-9]+)\([^;{]*\)\n\{\n.*?^\}", re.M | re.S)


def spots(files: list[Path]) -> list[tuple[Path, int, int, int]]:
    """Constantes et comparaisons du code : (fichier, ligne, début, fin)."""
    out = []
    for file in files:
        for i, line in enumerate(file.read_text(encoding="utf-8").split("\n")):
            if not line.startswith(("/*", " *", "#")):
                out += [(file, i, *m.span()) for m in SPOT.finditer(line.split("/*")[0])]
    return out


def change(old: str, up: bool) -> str:
    """Une faute de frappe plausible : valeur voisine, ou limite déplacée d'un cran."""
    if swapped := {">=": ">", "<": "<=", "==": "!="}.get(old):
        return swapped
    value = int(old, 0)
    return ("0x%X" if old.startswith("0x") else "%d") % (value + 1 if up or not value else value - 1)


class Code:
    """Qui appelle qui, d'après le texte : assez pour savoir quelles routines du registre une ligne concerne."""

    def __init__(self) -> None:
        self.functions = {}
        for file in (REPO / "decomp").rglob("*.c"):
            text = file.read_text(encoding="utf-8")
            for m in FUNCTION.finditer(text):
                self.functions[m[1]] = (file, text[:m.start()].count("\n"), text[:m.end()].count("\n"), m[0])
        listed = subprocess.run([hd_check(), "list"], capture_output=True, text=True, check=True).stdout
        self.registered = {line.split("\t")[2] for line in listed.splitlines()}

    def concerned(self, file: Path, line: int) -> set[str]:
        found = {n for n, (f, first, last, _) in self.functions.items() if f == file and first <= line <= last}
        if not found:                           # une table du fichier : les fonctions qui la lisent
            above = "\n".join(file.read_text(encoding="utf-8").split("\n")[:line + 1])
            if tables := re.findall(r"^static const [^;=]*?(\w+)\[[^=]*= *\{", above, re.M):
                found = {n for n, (f, *_, body) in self.functions.items() if f == file and re.search(rf"\b{tables[-1]}\b", body)}
        for _ in range(3):
            if found & self.registered:
                break
            found |= {n for n, (*_, body) in self.functions.items() if set(re.findall(r"\w+", body)) & found}
        return found & self.registered


def _driver_attempt(program: Path, rom: Path) -> str:
    """Comme verification.driver, sur moins de morceaux. Un pilote faussé peut tourner sans fin : c'est une faute vue."""
    for song in SONGS:
        for how in (("swap", rom, song, 1, 20000), ("calls", rom, song, 3, 10000, 2000)):
            try:
                run = subprocess.run([program, *map(str, how)], capture_output=True, text=True, timeout=60)
            except subprocess.TimeoutExpired:
                return "vue"
            rows = [line.split("\t") for line in run.stdout.splitlines()]
            if run.returncode or any(len(row) > 5 and row[5] != "0" for row in rows):
                return "vue"
    return "PAS VUE"


def attempt(rom: Path, code: Code, spot: tuple[Path, int, int, int], up: bool) -> tuple[str, str]:
    file, line, start, end = spot
    with tempfile.TemporaryDirectory() as folder:
        copy = Path(folder)
        for part in ("decomp", "tools/verification"):
            shutil.copytree(REPO / part, copy / part, ignore=shutil.ignore_patterns("__pycache__"))
        target = copy / file.relative_to(REPO)
        text = target.read_text(encoding="utf-8").split("\n")
        text[line] = text[line][:start] + change(text[line][start:end], up) + text[line][end:]
        target.write_text("\n".join(text), encoding="utf-8")
        where = f"{file.relative_to(REPO)}:{line + 1}: {text[line].strip()}"
        driver = file.name in DRIVER and file.parent.name == "audio"
        folders = {p.parent for p in copy.rglob("*.h")}
        sources = [p for p in copy.rglob("*.c") if p.name != "bus_dump.c" and (p.name in (*DRIVER, "spc_check.c", "spc700.c")) == driver]
        if subprocess.run(["gcc", "-std=gnu11", "-O1", "-w", "-D_POSIX_C_SOURCE=200809L", *(f"-I{p}" for p in folders), *sources,
                           "-o", copy / "hd_check"], capture_output=True).returncode:
            return "ne compile pas", where
        if driver:
            return _driver_attempt(copy / "hd_check", rom), where
        names = code.concerned(file, line)
        for combat in next(sessions for files, sessions in SESSIONS if files.search(str(file))):
            state, frames = FIGHTS / combat / "state.bin", FIGHTS / combat / "frames.bin"
            run = subprocess.run([copy / "hd_check", "calls", rom, state, frames, copy / "executed",
                                  *([str(max(150, min(1500, 60000 // len(names)))), ",".join(names)] if names else ["30"])], capture_output=True, text=True)
            if run.returncode not in (0, 1) or any(r.split("\t")[6] != "0" for r in run.stdout.splitlines() if r.count("\t") >= 6):
                return "vue", where
        return "PAS VUE", where


def main(argv: list[str]) -> int:
    count, seed = int(argv[0]), int(argv[1])
    files = [REPO / a for a in argv[2:]] or sorted((REPO / "decomp").rglob("*.c"))
    rom, code, chance = REPO / "rom" / "hyper_dimension_jp.sfc", Code(), random.Random(seed)
    chosen = [(spot, chance.random() < 0.5) for spot in chance.sample(spots(files), count)]
    with ThreadPoolExecutor(JOBS) as pool:
        done = list(pool.map(lambda c: attempt(rom, code, *c), chosen))
    print(", ".join(f"{name} : {n}" for name, n in Counter(r for r, _ in done).items()))
    for result, where in done:
        if result != "vue":
            print(f"  {result} — {where}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
