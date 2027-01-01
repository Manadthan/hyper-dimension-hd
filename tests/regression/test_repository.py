"""Garde-fou : aucune ROM ni donnée dérivée dans Git (cahier des charges, règles 11 et 12)."""
import json
import re
import subprocess
from pathlib import Path

import pytest

from snes.rom import ROM_EXTENSIONS
from sprite_converter.png import read_png

REPO = Path(__file__).resolve().parents[2]
MAX_SIZE = 256 * 1024


def git(*args: str) -> str:
    done = subprocess.run(["git", "-C", str(REPO), *args], capture_output=True, text=True, timeout=30)
    if done.returncode:
        pytest.skip("hors d'un dépôt Git")
    return done.stdout


def tracked() -> list[Path]:
    names = git("ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0")
    return [REPO / n for n in names if n and (REPO / n).is_file()]


def test_no_rom_or_large_file():
    for path in tracked():
        drawing = path.parent.parent == REPO / "assets/hd/combattants" and path.suffix == ".png"
        assert drawing or path.suffix.lower() not in ROM_EXTENSIONS + (".spc", ".srm", ".wav", ".png"), path
        assert path.stat().st_size <= MAX_SIZE, path


def test_drawings_are_not_the_game_s_images():
    """Un dessin HD n'est pas l'image d'origine agrandie : presque aucun carré de points n'y est d'une seule couleur du jeu."""
    classic = REPO / "assets/classic/combattants"
    if not classic.is_dir():
        pytest.skip("images d'origine non extraites")
    for path in sorted((REPO / "assets/hd/combattants").glob("*/*.png")):
        notes = json.loads((path.parent / "dessins.json").read_text(encoding="utf-8"))
        image = next(i for i in json.loads((classic / path.parent.name / "combattant.json").read_text(encoding="utf-8"))["images"] if i["numero"] == int(path.stem))
        old, new, scale = read_png((classic / path.parent.name / "images" / image["fichier"]).read_bytes()), read_png(path.read_bytes()), notes["echelle"]
        ax, ay = notes["ancres"][path.stem]
        same = total = 0
        for y in range(old.height):
            for x in range(old.width):
                point = old.pixels[4 * (y * old.width + x):][:4]
                if point[3]:
                    px, py = ax + (x - image["ancre"][0]) * scale + scale // 2, ay + (y - image["ancre"][1]) * scale + scale // 2
                    total += 1
                    same += 0 <= px < new.width and 0 <= py < new.height and new.pixels[4 * (py * new.width + px):][:4] == point
        assert same < total / 10, path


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
