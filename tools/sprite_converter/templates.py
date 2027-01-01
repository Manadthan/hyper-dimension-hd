"""Gabarits à donner à qui dessine : l'image d'origine en grand et pâlie, son point d'ancrage, le sol et les rectangles de collision.

Ils contiennent des images du jeu : ils restent sur la machine, sous reports/, que Git ignore.
"""
from __future__ import annotations

import json
from pathlib import Path

from .png import Picture, read_png, write_png

MARGIN = 12                                        # autour de l'image, en points d'origine
FADE = 3                                           # part du fond dans l'image pâlie, sur 5
BACK, GROUND, ANCHOR = (43, 48, 64, 255), (89, 96, 120, 255), (255, 180, 84, 255)
ROLES = {"corps": (90, 169, 255, 255), "attaque": (255, 90, 90, 255), "garde": (255, 216, 77, 255), "touchable": (99, 224, 138, 255)}


def template(image: dict, source: Picture, scale: int) -> tuple[Picture, tuple[int, int]]:
    boxes, (ax, ay) = image["rectangles"], image["ancre"]
    left = min([-ax, *(b[1] for b in boxes)]) - MARGIN
    top = min([-ay, *(b[2] for b in boxes)]) - MARGIN
    right = max([source.width - ax, *(b[3] for b in boxes)]) + MARGIN
    bottom = max([source.height - ay, 0, *(b[4] for b in boxes)]) + MARGIN
    width, height, anchor = (right - left) * scale, (bottom - top) * scale, (-left * scale, -top * scale)
    rows = [bytearray(bytes(BACK) * width) for _ in range(height)]

    def line(x0: int, y0: int, x1: int, y1: int, color: tuple[int, int, int, int]) -> None:
        for y in range(max(0, y0), min(height, y1)):
            a, b = max(0, x0), min(width, x1)
            rows[y][4 * a:4 * b] = bytes(color) * max(0, b - a)

    line(0, anchor[1], width, anchor[1] + 1, GROUND)
    for y in range(source.height):
        row = bytearray()
        for x in range(source.width):
            p = source.pixels[4 * (y * source.width + x):][:4]
            row += bytes(((5 - FADE) * c + FADE * b) // 5 for c, b in zip(p[:3], BACK)) + b"\xff" if p[3] else bytes(4)
        at = anchor[0] - ax * scale
        for x in range(source.width):
            if row[4 * x + 3]:
                for k in range(scale):
                    rows[anchor[1] + (y - ay) * scale + k][4 * (at + x * scale):4 * (at + (x + 1) * scale)] = bytes(row[4 * x:4 * x + 4]) * scale
    for role, *box in boxes:
        x0, y0, x1, y1 = (v * scale + anchor[i % 2] for i, v in enumerate(box))
        for edge in ((x0, y0, x1, y0 + 1), (x0, y1 - 1, x1, y1), (x0, y0, x0 + 1, y1), (x1 - 1, y0, x1, y1)):
            line(*edge, ROLES[role])
    line(anchor[0] - 2 * scale, anchor[1], anchor[0] + 2 * scale, anchor[1] + 1, ANCHOR)
    line(anchor[0], anchor[1] - 2 * scale, anchor[0] + 1, anchor[1] + 2 * scale, ANCHOR)
    return Picture(width, height, b"".join(rows)), anchor


def write_templates(classic: Path, fighter: str, out: Path, scale: int, numbers: list[int] | None = None) -> int:
    """`classic` : assets/classic, écrit par asset_extractor. Les PNG vont dans `out`/guides, dessins.json à côté ; ce qu'il contient déjà est gardé. Rend le nombre de gabarits."""
    folder = classic / "combattants" / fighter
    data = json.loads((folder / "combattant.json").read_text(encoding="utf-8"))
    anchors, guides, count = {}, out / "guides", 0
    guides.mkdir(parents=True, exist_ok=True)
    for image in data["images"]:
        if "fichier" not in image or (numbers and image["numero"] not in numbers):
            continue
        picture, anchor = template(image, read_png((folder / "images" / image["fichier"]).read_bytes()), scale)
        (guides / image["fichier"]).write_bytes(write_png(picture))
        anchors[Path(image["fichier"]).stem] = anchor
        count += 1
    notes = out / "dessins.json"
    known = json.loads(notes.read_text(encoding="utf-8")) if notes.exists() else {"echelle": scale}
    if known["echelle"] != scale:
        raise ValueError(f"{notes} : déjà à l'échelle {known['echelle']}")
    anchors = dict(sorted((anchors | known.get("ancres", {})).items()))
    notes.write_text(json.dumps(known | {"ancres": anchors}, indent=1).replace("[\n   ", "[").replace(",\n   ", ", ").replace("\n  ]", "]"), encoding="utf-8")
    return count
