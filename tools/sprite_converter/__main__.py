"""Dessins du mode HD : python3 -m sprite_converter gabarits | controler | construire | apercu (docs/hd_mode.md)."""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from animation_editor import write_viewer
from rom_analyzer.locate import REPO

from .art import FIGHTERS, KINDS, PLANES, STAGES, load_drawings
from .forms import load_forms, read_form
from .pack import build
from .templates import write_form_templates, write_object_templates, write_stage_templates, write_templates

CLASSIC, DRAWINGS = REPO / "assets/classic", REPO / "assets/hd"
MODS = REPO / "mods"


def _load(folder: Path, mods: Path) -> tuple[list, list, bool]:
    images, problems = load_drawings(folder) if folder.is_dir() else ([], [])
    forms, formed, bad = load_forms(mods / "characters", folder)
    images, problems = images + formed, problems + bad
    for path, text in problems:
        print(f"{path} : {text}", file=sys.stderr)
    for mod in forms:
        print(f"{mod.folder.name} : transformation de {FIGHTERS[mod.form.character]}, {sum(a.name >> 16 == 0x1100 | mod.form.character for a in formed)} image(s)")
    return images, [mod.form for mod in forms], not problems


def _coverage(images: list) -> None:
    def count(family: int, number: int) -> int:
        return sum(a.name >> 28 == family and a.name >> 16 & 0xFFF == number for a in images)
    for number, fighter in enumerate(FIGHTERS):
        drawn = count(1, number)
        source = CLASSIC / "combattants" / fighter / "combattant.json"
        total = sum("fichier" in i for i in json.loads(source.read_text(encoding="utf-8"))["images"]) if source.exists() else None
        if drawn or total:
            print(f"{fighter} : {drawn} image(s) dessinée(s)" + (f" sur {total}" if total else ""))
    for number, owner in enumerate(KINDS):
        if drawn := count(2, number):
            print(f"objets, {owner} : {drawn} image(s) dessinée(s)")
    for number in range(STAGES):
        if planes := [plane for plane, n in PLANES.items() if any(a.name == 3 << 28 | number << 16 | n for a in images)]:
            print(f"décor {number} : {', '.join(planes)}")


def _templates(what: str, numbers: list[int], out: Path, scale: int) -> int:
    group, _, name = what.rpartition("/")
    if group in ("", "combattants") and name in FIGHTERS:
        return write_templates(CLASSIC, name, out, scale, numbers)
    if (group == "characters" or not group) and (MODS / "characters" / name / "forme.json").exists():
        return write_form_templates(CLASSIC, DRAWINGS, FIGHTERS[read_form(MODS / "characters" / name).form.character], out, numbers)
    if group == "objets" and name in KINDS:
        return write_object_templates(CLASSIC, name, out, scale, numbers)
    if group == "decors" and name.isdecimal():
        return write_stage_templates(CLASSIC, int(name), out, scale)
    raise ValueError(f"attendu : un personnage ({', '.join(FIGHTERS)}), objets/PERSONNAGE, objets/communs, decors/NN ou une transformation de mods/characters")


def main() -> int:
    parser = argparse.ArgumentParser(prog="sprite_converter", description="Dessins du mode HD.")
    jobs = parser.add_subparsers(dest="job", required=True)
    job = jobs.add_parser("gabarits", help="écrit les images d'origine à redessiner, avec leurs repères")
    job.add_argument("quoi", help="PERSONNAGE, objets/PERSONNAGE, objets/communs, decors/NN, ou un dossier de mods/characters")
    job.add_argument("images", nargs="*", type=int, help="numéros d'images, ou de suites pour les objets ; toutes sans cela")
    job.add_argument("--echelle", type=int, default=4, choices=range(1, 17), metavar="N", help="points HD pour un point d'origine (4)")
    job.add_argument("--out", type=Path, help="dossier (reports/gabarits/QUOI)")
    for name, text in (("controler", "vérifie les dessins"), ("construire", "vérifie, puis écrit le paquet que lit le jeu"),
                       ("apercu", "montre les dessins dans la visionneuse, animés, à côté de l'original")):
        job = jobs.add_parser(name, help=text)
        job.add_argument("dossier", nargs="?", type=Path, default=DRAWINGS, help="assets/hd par défaut")
        job.add_argument("--mods", type=Path, default=MODS, help="mods par défaut")
        if name == "construire":
            job.add_argument("sortie", nargs="?", type=Path, default=REPO / "build/hd.hdpack")
    args = parser.parse_args()
    if args.job in ("gabarits", "apercu") and not (CLASSIC / "index.json").exists():
        print("Il faut d'abord extraire les images de votre ROM : python3 -m asset_extractor", file=sys.stderr)
        return 2
    if args.job == "gabarits":
        out = args.out or REPO / "reports/gabarits" / args.quoi
        try:
            count = _templates(args.quoi, args.images, out, args.echelle)
        except ValueError as error:
            print(error, file=sys.stderr)
            return 1
        print(f"{count} gabarit(s) : {out / 'guides'}")
        return 0
    images, forms, good = _load(args.dossier, args.mods)
    _coverage(images)
    if args.job == "apercu":
        print(write_viewer(CLASSIC, args.dossier / "combattants"))
    elif args.job == "construire" and good:
        args.sortie.parent.mkdir(parents=True, exist_ok=True)
        args.sortie.write_bytes(build(images, forms))
        print(f"{args.sortie} : {sum(a.name >> 28 != 4 for a in images)} image(s), {args.sortie.stat().st_size} octets")
    return 0 if good else 1


if __name__ == "__main__":
    sys.exit(main())
