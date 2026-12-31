"""Extrait les ressources du jeu : python3 -m asset_extractor [--rom FICHIER] [--out DOSSIER]"""
from __future__ import annotations

import argparse
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

from animation_editor import write_viewer
from disassembler.annotations import load_annotations
from gamedata.tables import CHARACTERS
from rom_analyzer.locate import REPO, find_rom
from snes.rom import RomError, digests, load_rom

from . import export

OUT = REPO / "assets/classic"
_GROUPS = (export.objects, export.stages, export.screens, export.texts, export.sounds)


def _run(job: tuple) -> dict:
    function, rom, out, *arguments = job
    return function(rom, out, *arguments)


def main() -> int:
    parser = argparse.ArgumentParser(prog="asset_extractor", description="Extraction des ressources, sur votre machine uniquement.")
    parser.add_argument("--rom", help="chemin de la ROM (défaut : rom/ ou variable HDHD_ROM)")
    parser.add_argument("--out", type=Path, default=OUT, help="dossier de sortie (par défaut assets/classic, ignoré par Git)")
    args = parser.parse_args()
    try:
        rom = load_rom(find_rom(args.rom))
    except (RomError, OSError) as error:
        print(f"Erreur : {error}", file=sys.stderr)
        return 2
    sha256 = digests(rom.data)["sha256"]
    if not load_annotations(sha256).names:                       # les annotations nomment la version analysée
        print("Erreur : ce n'est pas la ROM japonaise analysée, ses adresses seraient fausses.", file=sys.stderr)
        return 2
    jobs = [(export.fighter, rom, args.out, c) for c in range(len(CHARACTERS))] + [(g, rom, args.out) for g in _GROUPS]
    totals: Counter = Counter()
    with ProcessPoolExecutor() as pool:
        for result in pool.map(_run, jobs):
            totals.update(result)
    export.write_json(args.out / "index.json", {"rom_sha256": sha256, "totaux": totals})
    print(", ".join(f"{count} {name.replace('_', ' ')}" for name, count in totals.items()))
    print(f"Visionneuse : {write_viewer(args.out)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
