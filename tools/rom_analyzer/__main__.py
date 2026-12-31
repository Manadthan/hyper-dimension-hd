"""ROM Analyzer : python3 -m rom_analyzer [identify|analyze|compare|verify]"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from disassembler.annotations import load_annotations
from disassembler.system import analyze
from snes.header import find_header
from snes.rom import RomError, load_rom

from . import reports
from .identify import compare, identify
from .locate import REPO, find_rom


def _print_identity(info: dict) -> None:
    h, known = info["header"], info["known_dump"]
    print(f"Fichier      {info['file']} ({info['size']} octets, {info['size_mbit']:g} Mbit)")
    for name, value in info["hashes"].items():
        print(f"{name.upper():<12} {value}")
    print(f"En-tête      {h['location']} ; titre « {h['title']} » ; code {h['game_code']} ; {h['region']}")
    print(f"Cartouche    mode ${h['map_mode']:02X} ({h['map_mode_name']}) ; puces ${h['chipset']:02X} ({h['chipset_content']}) ; "
          f"coprocesseur {h['coprocessor']}")
    print(f"Contrôle     {'somme valide' if h['checksum_valid'] else 'SOMME INVALIDE'} (${h['checksum_computed']:04X})")
    print(f"Référence    {known['name'] if known else 'aucune correspondance dans la base No-Intro'}")
    if known and not known["reference"]:
        print("             ATTENTION : ce n'est pas la version japonaise de référence du projet.")
    for w in info["warnings"]:
        print(f"Attention    {w}")


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="rom_analyzer", description=__doc__)
    parser.add_argument("--rom", help="chemin de la ROM (défaut : rom/ ou variable HDHD_ROM)")
    parser.add_argument("--out", type=Path, default=REPO / "reports", help="dossier des rapports")
    sub = parser.add_subparsers(dest="command")
    sub.add_parser("identify", help="empreintes et en-tête seulement")
    sub.add_parser("analyze", help="analyse complète et rapports (par défaut)")
    sub.add_parser("verify", help="réassemble le code suivi avec asar et le compare à la ROM")
    cmp_parser = sub.add_parser("compare", help="différences avec une autre version de la ROM")
    cmp_parser.add_argument("other")
    args = parser.parse_args(argv)
    try:
        rom = load_rom(find_rom(args.rom))
        info = identify(rom)
        _print_identity(info)
        if args.command == "identify":
            reports.write_identity(info, args.out)
            return 0
        if args.command == "compare":
            return _compare(rom, load_rom(Path(args.other)))
        header = find_header(rom)
        if not header.is_sa1:
            raise RomError("Cartouche sans SA-1 : seule l'identification est possible.")
        analysis = analyze(rom, header, annotations=load_annotations(info["hashes"]["sha256"]))
    except (RomError, OSError) as err:
        print(f"Erreur : {err}", file=sys.stderr)
        return 2
    if args.command == "verify":
        from verification.roundtrip import run
        return run(analysis)
    summary = reports.write_all(analysis, info, args.out)
    print()
    for cpu, c in summary["cpus"].items():
        print(f"{cpu:<6} {c['instructions']} instructions, {c['functions']} routines, {c['pointer_tables']} tables de pointeurs, "
              f"{len(c['width_conflicts'])} conflit(s) de largeur")
    print(f"Code   {summary['bytes']['code']} octets ; points non résolus : {summary['unresolved']}")
    print(f"Rapports écrits dans {args.out}")
    return 0


def _compare(a, b) -> int:
    d = compare(a, b)
    print(f"\nComparaison avec {b.path.name} ({b.size} octets) :", "identiques" if d["identical"] else
          f"{d['different_bytes']} octets différents en {len(d['ranges'])} plages")
    for r in d["ranges"][:40]:
        print(f"  0x{r['start']:06X}-0x{r['end']:06X} ({r['end'] - r['start'] + 1} octets)")
    if len(d["ranges"]) > 40:
        print(f"  … et {len(d['ranges']) - 40} autres")
    for k, (x, y) in d["header_differences"].items():
        print(f"  en-tête, {k} : {x} -> {y}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
