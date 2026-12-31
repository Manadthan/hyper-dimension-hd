"""Traces d'exécution : python3 -m tracing [list | run NOMS… | report]"""
from __future__ import annotations

import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from disassembler.annotations import load_annotations
from disassembler.system import analyze
from rom_analyzer.identify import identify
from rom_analyzer.locate import REPO, find_rom
from snes.header import find_header
from snes.rom import RomError, load_rom

from .scenarios import SCENARIOS

HD_TRACE = REPO / ".tools/bin/hd_trace"
TRACES = REPO / "reports/traces"


def play(name: str, rom: Path, shots: int = 0, out: Path = TRACES, make=None) -> tuple[str, int, str]:
    """Joue le scénario `name`, ou celui que construit `make` ; rend (nom, code de sortie, message)."""
    folder = out / name
    folder.mkdir(parents=True, exist_ok=True)
    script = (make or SCENARIOS[name])()
    script.add("snap 0 {} 1".format(script.end))
    script.add("watch 3020 3020")
    if shots:
        script.shots(shots, shots)
    (folder / "scenario.txt").write_text(script.text(), encoding="utf-8")
    done = subprocess.run([HD_TRACE, rom, folder / "scenario.txt", folder], capture_output=True, text=True)
    return name, done.returncode, done.stderr.strip()


def report(rom_path: Path) -> int:
    from .report import write_report    # inutile, et long à charger, pour jouer un scénario
    rom = load_rom(rom_path)
    sha = identify(rom)["hashes"]["sha256"]
    folders = sorted(f for f in TRACES.glob("*") if (f / "exec.bin").exists())
    if not folders:
        print("Erreur : aucune trace (python3 -m tracing run)", file=sys.stderr)
        return 2
    a = analyze(rom, find_header(rom), annotations=load_annotations(sha))
    doc = write_report(a, folders, TRACES.parent)
    failures = sum(n for c in doc["facts"].values() for what, n in c.items() if what.startswith("écart"))
    for cpu, c in doc["cpu"].items():
        problems = len(c["unknown"]) + len(c["width"]) + len(c["outside_rom"]) + len(c["unexpected_jumps"])
        failures += problems
        print(f"{cpu} : {c['executed']} instructions exécutées, {c['confirmed']} confirmées, {problems} désaccord(s)")
    print(f"Rapport : {TRACES.parent / 'execution.md'}")
    return 1 if failures else 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="tracing", description=__doc__)
    parser.add_argument("--rom")
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list", help="scénarios disponibles")
    run = sub.add_parser("run", help="joue des scénarios (tous par défaut)")
    run.add_argument("names", nargs="*")
    run.add_argument("--shots", type=int, default=0, metavar="N", help="capture d'écran toutes les N images")
    run.add_argument("-j", type=int, default=max(1, (os.cpu_count() or 2)))
    sub.add_parser("report", help="compare les traces à l'analyse statique")
    args = parser.parse_args(argv)
    if args.command == "list":
        print("\n".join(SCENARIOS))
        return 0
    try:
        rom = find_rom(args.rom)
    except RomError as err:
        print(f"Erreur : {err}", file=sys.stderr)
        return 2
    if args.command == "report":
        return report(rom)
    if not HD_TRACE.exists():
        print("Erreur : programme de trace absent (scripts/bootstrap_tracer.sh)", file=sys.stderr)
        return 2
    names = args.names or list(SCENARIOS)
    unknown = [n for n in names if n not in SCENARIOS]
    if unknown:
        print(f"Erreur : scénario inconnu : {', '.join(unknown)}", file=sys.stderr)
        return 2
    failures = 0
    with ThreadPoolExecutor(args.j) as pool:
        for name, code, message in pool.map(lambda n: play(n, rom, args.shots), names):
            print(f"{name:<24} {'ok' if code == 0 else 'ÉCHEC ' + message}", flush=True)
            failures += code != 0
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
