"""Gabarits à donner à qui dessine : l'image d'origine en grand et pâlie, son point d'ancrage, le sol et les rectangles de collision ; un décor, en grand.

Ils contiennent des images du jeu : ils restent sur la machine, sous reports/, que Git ignore.
"""
from __future__ import annotations

import json
from pathlib import Path

from .art import KINDS, STAGE_SCALE_MAX
from .png import Picture, read_png, write_png

MARGIN = 12                                        # autour de l'image, en points d'origine
FORM_MARGIN = 36                                   # les longs cheveux dépassent
FADE = 3                                           # part du fond dans l'image pâlie, sur 5
BACK, GROUND, ANCHOR = (43, 48, 64, 255), (89, 96, 120, 255), (255, 180, 84, 255)
ROLES = {"corps": (90, 169, 255, 255), "attaque": (255, 90, 90, 255), "garde": (255, 216, 77, 255), "touchable": (99, 224, 138, 255)}


def template(image: dict, source: Picture, scale: int, margin: int = MARGIN) -> tuple[Picture, tuple[int, int]]:
    boxes, (ax, ay) = image.get("rectangles", ()), image["ancre"]
    left = min([-ax, *(b[1] for b in boxes)]) - margin
    top = min([-ay, *(b[2] for b in boxes)]) - margin
    right = max([source.width - ax, *(b[3] for b in boxes)]) + margin
    bottom = max([source.height - ay, 0, *(b[4] for b in boxes)]) + margin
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


def _write_notes(out: Path, scale: int, **new: dict) -> None:
    """Complète `out`/dessins.json ; ce qu'il dit déjà est gardé."""
    notes = out / "dessins.json"
    known = json.loads(notes.read_text(encoding="utf-8")) if notes.exists() else {"echelle": scale}
    if known["echelle"] != scale:
        raise ValueError(f"{notes} : déjà à l'échelle {known['echelle']}")
    for name, value in new.items():
        known[name] = dict(sorted((value | known.get(name, {})).items())) if isinstance(value, dict) else known.get(name, value)
    notes.write_text(json.dumps(known, indent=1).replace("[\n   ", "[").replace(",\n   ", ", ").replace("\n  ]", "]"), encoding="utf-8")


def _sprite_guides(images: list[tuple[dict, Path]], out: Path, scale: int, margin: int = MARGIN) -> dict[str, tuple[int, int]]:
    """Écrit les guides ; rend les ancres."""
    guides, anchors = out / "guides", {}
    guides.mkdir(parents=True, exist_ok=True)
    for image, path in images:
        picture, anchors[path.stem] = template(image, read_png(path.read_bytes()), scale, margin)
        (guides / path.name).write_bytes(write_png(picture))
    return anchors


def write_templates(classic: Path, fighter: str, out: Path, scale: int, numbers: list[int] | None = None) -> int:
    """`classic` : assets/classic, écrit par asset_extractor. Les PNG vont dans `out`/guides, dessins.json à côté. Rend le nombre de gabarits."""
    folder = classic / "combattants" / fighter
    images = json.loads((folder / "combattant.json").read_text(encoding="utf-8"))["images"]
    anchors = _sprite_guides([(i, folder / "images" / i["fichier"]) for i in images if "fichier" in i and (not numbers or i["numero"] in numbers)], out, scale)
    _write_notes(out, scale, ancres=anchors)
    return len(anchors)


def _moved(drawing: Picture, anchor: tuple[int, int], width: int, height: int, to: tuple[int, int]) -> Picture:
    """Le dessin dans un cadre vide plus grand, son ancre posée en `to`."""
    left, top = to[0] - anchor[0], to[1] - anchor[1]
    first, last = max(0, -left), min(drawing.width, width - left)
    rows = []
    for y in range(-top, height - top):
        row = drawing.pixels[4 * (y * drawing.width + first):4 * (y * drawing.width + last)] if 0 <= y < drawing.height else b""
        rows.append((bytes(4 * (left + first)) + row).ljust(4 * width, b"\0"))
    return Picture(width, height, b"".join(rows))


def write_form_templates(classic: Path, drawings: Path, fighter: str, out: Path, numbers: list[int] | None = None) -> int:
    """Pour dessiner `fighter` transformé : ses dessins HD, tels quels, dans `out`/bases, avec de la place pour les cheveux, et les guides de la même taille."""
    folder, own = classic / "combattants" / fighter, drawings / "combattants" / fighter
    notes = json.loads((own / "dessins.json").read_text(encoding="utf-8"))
    images = [i for i in json.loads((folder / "combattant.json").read_text(encoding="utf-8"))["images"]
              if "fichier" in i and (own / i["fichier"]).exists() and (not numbers or i["numero"] in numbers)]
    scale, bases = notes["echelle"], out / "bases"
    anchors = _sprite_guides([(i, folder / "images" / i["fichier"]) for i in images], out, scale, FORM_MARGIN)
    bases.mkdir(parents=True, exist_ok=True)
    for name, anchor in anchors.items():
        guide = read_png((out / "guides" / f"{name}.png").read_bytes())
        base = _moved(read_png((own / f"{name}.png").read_bytes()), tuple(notes["ancres"][name]), guide.width, guide.height, anchor)
        (bases / f"{name}.png").write_bytes(write_png(base))
    same = {k: {n: v for n, v in notes.get(k, {}).items() if n in anchors or k == "couleurs" or (k == "copies" and v in anchors)} for k in ("couleurs", "ombres", "copies")}
    same["ombres"] |= {n: notes["ombres"][n] for n in same["copies"] if n in notes.get("ombres", {})}
    same["dissolutions"] = {n: v for n, v in notes.get("dissolutions", {}).items() if v["dessin"] in anchors}
    same["ombres"] |= {n: notes["ombres"][n] for n in same["dissolutions"] if n in notes.get("ombres", {})}
    _write_notes(out, scale, ancres=anchors, **same)
    return len(anchors)


def write_object_templates(classic: Path, owner: str, out: Path, scale: int, sequences: list[int] | None = None) -> int:
    """Objets, projectiles et effets de `owner`, ou seulement ces suites d'images."""
    kind = KINDS.index(owner)
    data = json.loads((classic / "objets/objets.json").read_text(encoding="utf-8"))[kind]["suites"]
    images, palettes = [], {}
    for number, sequence in enumerate(data):
        found = [(i, classic / f"objets/{kind:02}" / i["fichier"]) for i in sequence["images"] if i]
        if found and (not sequences or number in sequences):
            images += found
            palettes[f"{number:02}"] = 64 + 16 * kind if sequence["palette"] == "combattant" else sequence["palette"]
    anchors = _sprite_guides(images, out, scale)
    _write_notes(out, scale, ancres=anchors, palettes=palettes)
    return len(anchors)


def _color_list(png: bytes, turning: list[int]) -> str:
    """Les couleurs du décor et leurs numéros, pour lier celles d'un dessin à celles que le jeu anime."""
    at = png.index(b"PLTE") + 4
    lines = [f"{i} #{png[at + 3 * i:at + 3 * i + 3].hex()}{' animée' if i in turning else ''}" for i in range(32, 128) if i % 16]
    return "\n".join(lines) + "\n"


def write_stage_templates(classic: Path, stage: int, out: Path, scale: int) -> int:
    """Les plans d'un décor, entiers, en grand et sans être pâlis : le vide est transparent."""
    if scale > STAGE_SCALE_MAX:
        raise ValueError(f"un décor se dessine à l'échelle {STAGE_SCALE_MAX} au plus")
    stages = json.loads((classic / "decors/decors.json").read_text(encoding="utf-8"))
    if stage not in range(len(stages)):
        raise ValueError(f"décor de 0 à {len(stages) - 1}")
    data, guides = stages[stage], out / "guides"
    guides.mkdir(parents=True, exist_ok=True)
    for plane, name in data["plans"].items():
        png = (classic / "decors" / name).read_bytes()
        source, rows = read_png(png), []
        for y in range(source.height):
            row = source.pixels[4 * y * source.width:4 * (y + 1) * source.width]
            rows += [b"".join(row[x:x + 4] * scale for x in range(0, len(row), 4))] * scale
        (guides / f"{plane}.png").write_bytes(write_png(Picture(source.width * scale, source.height * scale, b"".join(rows))))
        (guides / "couleurs.txt").write_text(_color_list(png, data["animees"]), encoding="utf-8")
    _write_notes(out, scale, palette=data["palette"], aussi=[s["numero"] for s in stages if s["ressource"] == data["ressource"] and s["numero"] != stage])
    return len(data["plans"])
