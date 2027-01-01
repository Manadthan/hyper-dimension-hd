"""Garde-fou : aucune ROM ni donnée dérivée dans Git (cahier des charges, règles 11 et 12)."""
import json
import re
import subprocess
from pathlib import Path

import pytest

from snes.rom import ROM_EXTENSIONS
from sprite_converter.art import KINDS
from sprite_converter.png import read_png

REPO = Path(__file__).resolve().parents[2]
MAX_SIZE = 256 * 1024
MAX_STAGE_SIZE = 4 * 1024 * 1024                  # un plan de décor fait jusqu'à 2048 × 2048 points


def git(*args: str) -> str:
    done = subprocess.run(["git", "-C", str(REPO), *args], capture_output=True, text=True, timeout=30)
    if done.returncode:
        pytest.skip("hors d'un dépôt Git")
    return done.stdout


def is_drawing(path: Path) -> bool:
    """Un dessin du mode HD, à l'une des deux places prévues."""
    return path.suffix == ".png" and (path.parents[2] == REPO / "assets/hd" or path.parents[1] == REPO / "mods/characters")


def tracked() -> list[Path]:
    names = git("ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0")
    return [REPO / n for n in names if n and (REPO / n).is_file()]


def test_no_rom_or_large_file():
    for path in tracked():
        drawing = is_drawing(path)
        assert drawing or path.suffix.lower() not in ROM_EXTENSIONS + (".spc", ".srm", ".wav", ".png"), path
        stage = drawing and path.parent.parent.name == "decors"
        assert path.stat().st_size <= (MAX_STAGE_SIZE if stage else MAX_SIZE), path


def same_points(old, new, scale: int, left: int, top: int) -> float:
    """Part des points de l'image d'origine qui gardent leur couleur exacte au milieu du carré qui les remplace. `left`, `top` : place du premier, en points HD."""
    same = total = 0
    for y in range(old.height):
        for x in range(old.width):
            point = old.pixels[4 * (y * old.width + x):][:4]
            if point[3]:
                px, py = left + x * scale + scale // 2, top + y * scale + scale // 2
                total += 1
                same += 0 <= px < new.width and 0 <= py < new.height and new.pixels[4 * (py * new.width + px):][:4] == point
    return same / max(total, 1)


def originals():
    """(dessin, image d'origine, échelle, place de son premier point) pour chaque dessin du dépôt."""
    classic, drawings = REPO / "assets/classic", REPO / "assets/hd"
    for path in sorted([*drawings.glob("*/*/*.png"), *(REPO / "mods/characters").glob("*/*.png")]):
        group, owner = path.parent.parent.name, path.parent.name
        if group == "characters":
            group, owner = "combattants", json.loads((path.parent / "forme.json").read_text(encoding="utf-8"))["personnage"]
        notes = json.loads((path.parent / "dessins.json").read_text(encoding="utf-8"))
        if group == "decors":
            yield path, classic / f"decors/{owner}_{path.name}", notes["echelle"], (0, 0)
            continue
        if group == "combattants":
            images = json.loads((classic / group / owner / "combattant.json").read_text(encoding="utf-8"))["images"]
            image, folder = next(i for i in images if i["numero"] == int(path.stem)), classic / group / owner / "images"
        else:
            sequence, number = map(int, path.stem.split("_"))
            image = json.loads((classic / "objets/objets.json").read_text(encoding="utf-8"))[KINDS.index(owner)]["suites"][sequence]["images"][number]
            folder = classic / f"objets/{KINDS.index(owner):02}"
        yield path, folder / image["fichier"], notes["echelle"], tuple(notes["ancres"][path.stem][i] - image["ancre"][i] * notes["echelle"] for i in range(2))


def test_drawings_are_not_the_game_s_images():
    """Un dessin HD n'est pas l'image d'origine agrandie : presque aucun carré de points n'y est d'une seule couleur du jeu."""
    if not (REPO / "assets/classic/index.json").is_file():
        pytest.skip("images d'origine non extraites")
    for path, source, scale, (left, top) in originals():
        assert same_points(read_png(source.read_bytes()), read_png(path.read_bytes()), scale, left, top) < 0.1, path


def test_local_folders_are_ignored():
    for name in ("rom/jeu.sfc", "rom/jeu.bin", "reports/disasm/main_cpu.asm", "reports/report.md", "assets/classic/x.png"):
        assert git("check-ignore", name).strip() == name


def test_annotations_are_justified_and_contain_no_dump():
    doc = json.loads((REPO / "decomp" / "annotations.json").read_text(encoding="utf-8"))
    assert re.fullmatch(r"[0-9a-f]{64}", doc["rom_sha256"])
    items = [i for s in ("entries", "tables", "switches", "names") for i in doc[s]]
    assert items and all(len(i["why"]) >= 20 for i in items)
    names = [(n["cpu"], n["name"]) for n in doc["names"]]
    assert len(names) == len(set(names))
