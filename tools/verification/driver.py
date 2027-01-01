"""Contrôle du pilote sonore reconstruit (decomp/audio) contre l'original, par le programme spc_check.

Commandes : check (rapport dans reports/pilote_sonore.md, local), table (met à jour docs/audio.md, sans la ROM)."""
import argparse
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from pathlib import Path

from gamedata import sound
from gamedata.sound import SoundTables
from rom_analyzer.locate import find_rom
from snes.rom import RomError, load_rom
from tracing.__main__ import HD_TRACE
from tracing.traces import Dump

from .decomp import JOBS, REPO, CheckError

REPORT = REPO / "reports" / "pilote_sonore.md"
TABLE = REPO / "docs" / "audio.md"
SONGS = range(1, sound.SONG_COUNT)
EFFECTS = 111
SEEDS = (1, 2)
TURNS = 20_000                                     # environ deux minutes de jeu
IMAGES = (60, 61, 400, 401)                        # images relevées dans Mesen


@dataclass
class Routine:
    name: str
    address: int
    calls: int = 0
    variants: int = 0
    discarded: int = 0
    mismatches: int = 0
    first: str = ""


@dataclass
class Results:
    swaps: dict[tuple[int, int], tuple[int, int, str]] = field(default_factory=dict)
    follows: dict[tuple[int, int], tuple[int, int]] = field(default_factory=dict)
    routines: list[Routine] = field(default_factory=list)
    instructions: set[int] = field(default_factory=set)
    played: set[int] = field(default_factory=set)  # instructions de l'original jouées dans les parties
    compared: set[int] = field(default_factory=set)               # et pendant les comparaisons de routines


def spc_check(*args: object) -> tuple[list[list[str]], set[int]]:
    """Lignes du programme, et adresses des instructions que l'original a exécutées."""
    program = Path(os.environ.get("SPC_CHECK", REPO / "build" / "spc_check"))
    if not program.exists():
        raise CheckError("programme spc_check absent : cmake -S . -B build -G Ninja && cmake --build build")
    done = subprocess.run([program, *map(str, args)], capture_output=True, text=True)
    if done.returncode not in (0, 1):
        raise CheckError(f"spc_check {args[0]} : {done.stderr.strip()}")
    lines = done.stdout.splitlines()
    code = {int(a, 16) for line in lines if line.startswith("code") for a in line.split()[1:]}
    return [line.split("\t") for line in lines if not line.startswith("code")], code


def registry() -> list[Routine]:
    return [Routine(name, int(address, 16)) for address, name in spc_check("list")[0]]


def _follow(tables: SoundTables, song: int, effect: int) -> dict[tuple[int, int], tuple[int, int]]:
    """Mesen et l'interpréteur jouent le même morceau et le même effet, depuis la même mémoire."""
    image = sound.spc_file(tables.memory(song), "controle", effect)
    with tempfile.TemporaryDirectory() as name:
        folder, out = Path(name), {}
        (folder / "morceau.spc").write_bytes(image)
        (folder / "depart.bin").write_bytes(image[0x100:0x10180])
        (folder / "scenario.txt").write_text("\n".join([f"end {IMAGES[-1] + 2}", *(f"dump {n}" for n in IMAGES)]) + "\n")
        done = subprocess.run([HD_TRACE, folder / "morceau.spc", folder / "scenario.txt", folder], capture_output=True, text=True)
        if done.returncode:
            raise CheckError(f"Mesen, morceau {song} : {done.stderr.strip()}")
        for n in IMAGES:
            dump = Dump(folder / f"dump_{n}.bin")
            (folder / "releve.bin").write_bytes(dump.aram + dump.dsp)
            (_, steps, wrong), = spc_check("follow", folder / "depart.bin", folder / "releve.bin", n * 17 + 60)[0]
            out[song, n] = int(steps), int(wrong)
    return out


def check(rom_path: Path, variants: int = 2000) -> Results:
    tables, out = SoundTables(load_rom(rom_path)), Results(routines=registry())
    out.instructions = set(sound.driver_code(tables.memory(1)))
    by_name = {r.name: r for r in out.routines}
    with ThreadPoolExecutor(JOBS) as pool:
        swaps = {(s, seed): pool.submit(spc_check, "swap", rom_path, s, seed, TURNS) for s in SONGS for seed in SEEDS}
        calls = [pool.submit(spc_check, "calls", rom_path, s, 3, TURNS // 2, variants) for s in SONGS]
        follows = [pool.submit(_follow, tables, s, 7 * s % EFFECTS + 1) for s in SONGS] if HD_TRACE.exists() else []
        for key, job in swaps.items():
            (line, *_), code = job.result()
            out.swaps[key] = (int(line[1]), int(line[2]), "") if line[0] == "tours" else (0, 0, " ".join(line))
            out.played |= code
        for job in calls:
            lines, code = job.result()
            out.compared |= code
            for _, name, done, varied, discarded, bad, first in lines:
                r = by_name[name]
                r.calls += int(done)
                r.variants += int(varied)
                r.discarded += int(discarded)
                r.mismatches += int(bad)
                r.first = r.first or first
        for job in follows:
            out.follows |= job.result()
    return out


def failures(doc: Results) -> list[str]:
    out = [f"parties, morceau {s} graine {seed} : {text}" for (s, seed), (_, _, text) in doc.swaps.items() if text]
    out += [f"Mesen, morceau {s} image {n} : {wrong} octets différents" for (s, n), (_, wrong) in doc.follows.items() if wrong]
    out += [f"{r.name} : {r.mismatches} écart(s), {r.first}" for r in doc.routines if r.mismatches]
    return out + [f"{r.name} : jamais comparée" for r in doc.routines if not r.calls]


def write_report(doc: Results) -> None:
    missing = sorted(doc.instructions - doc.played - doc.compared)
    lines = ["# Contrôle du pilote sonore reconstruit", "", "Fichier local, écrit par `python3 -m verification.driver check`.", "",
             f"- Relevés de Mesen retrouvés par l'interpréteur : {sum(not w for _, w in doc.follows.values())}/{len(doc.follows)}, "
             f"jusqu'à {max((n for n, _ in doc.follows.values()), default=0)} instructions après le départ.",
             f"- Parties : {len(doc.swaps)}, {sum(n for n, *_ in doc.swaps.values())} tours identiques, "
             f"{sum(n for _, n, _ in doc.swaps.values())} instructions d'origine.",
             f"- Appels comparés : {sum(r.calls for r in doc.routines)} ; variantes : {sum(r.variants for r in doc.routines)} ; "
             f"écarts : {sum(r.mismatches for r in doc.routines)}.",
             f"- Instructions du pilote : {len(doc.instructions)}, dont {len(doc.instructions & doc.played)} jouées dans les parties et "
             f"{len(doc.instructions) - len(missing)} avec les variantes.",
             f"- Jamais exécutées : {', '.join(f'`${a:04X}`' for a in missing) or 'aucune'}.", "",
             "| Routine | Adresse | Appels | Variantes | Variantes écartées | Écarts |", "|---|---|---:|---:|---:|---:|"]
    lines += [f"| `{r.name}` | `${r.address:04X}` | {r.calls} | {r.variants} | {r.discarded} | {r.mismatches} |" for r in doc.routines]
    lines += ["", "## Écarts", ""] + ([f"- {p}" for p in failures(doc)] or ["Aucun."])
    REPORT.parent.mkdir(exist_ok=True)
    REPORT.write_text("\n".join(lines) + "\n", encoding="utf-8")


def described() -> dict[int, str]:
    """Adresse -> fichier dont un commentaire la documente."""
    out: dict[int, str] = {}
    for path in sorted((REPO / "decomp" / "audio").glob("*.[ch]")):
        for comment in re.findall(r"/\*.*?\*/", path.read_text(encoding="utf-8"), re.S):
            if "— SPC700" in comment:
                for address in re.findall(r"\$([0-9A-F]{4})\b", comment.split("— SPC700")[0]):
                    out.setdefault(int(address, 16), str(path.relative_to(REPO)))
    return out


def table() -> str:
    where = described()
    rows = ["| Adresse | Fonction | Fichier |", "|---|---|---|"]
    rows += [f"| `${r.address:04X}` | `{r.name}` | `{where.get(r.address, '?')}` |" for r in registry()]
    return re.sub(r"(<!-- registre -->\n).*?(<!-- fin -->)", lambda m: m[1] + "\n".join(rows) + "\n" + m[2],
                  TABLE.read_text(encoding="utf-8"), flags=re.S)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="verification.driver", description=__doc__, formatter_class=argparse.RawTextHelpFormatter)
    parser.add_argument("--rom")
    parser.add_argument("command", nargs="?", default="check", choices=("check", "table"))
    parser.add_argument("--variants", type=int, default=2000, help="variantes par routine et par morceau")
    args = parser.parse_args(argv)
    try:
        if args.command == "table":
            TABLE.write_text(table(), encoding="utf-8")
            return 0
        doc = check(find_rom(args.rom), args.variants)
    except (RomError, CheckError) as err:
        print(f"Erreur : {err}", file=sys.stderr)
        return 2
    write_report(doc)
    print("\n".join(failures(doc)[:20]) or "Aucun écart.")
    print(f"Rapport : {REPORT}")
    return 1 if failures(doc) else 0


if __name__ == "__main__":
    sys.exit(main())
