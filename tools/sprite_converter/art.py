"""Un dossier de dessins : `<personnage>/NNN.png`, NNN étant le numéro d'image du jeu, et `<personnage>/dessins.json`.

dessins.json : `echelle`, points HD pour un point d'origine ; `ancres`, {"NNN": [x, y]}, le point d'ancrage dans chaque PNG, en points HD ; et si besoin
`couleurs`, {"#rrvvbb": n}, la couleur d'origine, de 1 à 15, que suit une couleur du dessin quand le jeu change de palette ;
`ombres`, {"NNN": [gauche, haut, droite, bas]}, l'ombre au sol, en points HD depuis l'ancre : un ovale uni, ajouté derrière le dessin ;
`copies`, {"NNN": "MMM"}, les images NNN qui montrent le dessin MMM, chacune avec son ombre, tant qu'elles n'ont pas le leur.
"""
from __future__ import annotations

import json
import re
from pathlib import Path
from typing import NamedTuple

from .pack import MAX_COLORS, MAX_SCALE, MAX_SIDE, Art, Color, fighter_name
from .png import Picture, PngError, read_png

FIGHTERS = ("goku", "vegeta", "gohan", "gotenks", "vegetto", "piccolo", "freezer", "cell", "mr_buu", "buu")   # dans l'ordre du jeu

SHADOW = (99, 66, 173, 255)                         # le violet des ombres du jeu


class Problem(NamedTuple):
    path: Path
    text: str


def to_art(name: int, picture: Picture, scale: int, anchor: tuple[int, int], follows: dict[tuple[int, int, int], int]) -> Art:
    """Réduit l'image à ses points peints. Lève ValueError, avec la raison, si le dessin ne convient pas."""
    points = [picture.pixels[i:i + 4] for i in range(0, len(picture.pixels), 4)]
    half = next((i for i, p in enumerate(points) if p[3] not in (0, 255)), None)
    if half is not None:
        raise ValueError(f"point à demi transparent en {half % picture.width}, {half // picture.width} : tout point est plein ou vide")
    colors = sorted({p for p in points if p[3]})
    if not colors:
        raise ValueError("image vide")
    if len(colors) > MAX_COLORS:
        raise ValueError(f"{len(colors)} couleurs ; {MAX_COLORS} au plus")
    rank = {p: i + 1 for i, p in enumerate(colors)}
    indices = bytes(rank[p] if p[3] else 0 for p in points)
    rows = [indices[y:y + picture.width] for y in range(0, len(indices), picture.width)]
    used = [y for y, row in enumerate(rows) if any(row)]
    left = min(len(rows[y]) - len(rows[y].lstrip(b"\0")) for y in used)
    right = max(len(rows[y].rstrip(b"\0")) for y in used)
    if right - left > MAX_SIDE or used[-1] + 1 - used[0] > MAX_SIDE:
        raise ValueError(f"image de plus de {MAX_SIDE} points de côté")
    table: list[Color] = [(p[0], p[1], p[2], follows.get((p[0], p[1], p[2]), 0)) for p in colors]
    return Art(name, scale, (anchor[0] - left, anchor[1] - used[0]), table, [row[left:right] for row in rows[used[0]:used[-1] + 1]])


def with_shadow(picture: Picture, anchor: tuple[int, int], box: list[int]) -> Picture:
    left, top, right, bottom = (v + anchor[i % 2] for i, v in enumerate(box))
    if not (0 <= left < right <= picture.width and 0 <= top < bottom <= picture.height):
        raise ValueError("ombre hors du dessin")
    pixels, wide, high = bytearray(picture.pixels), right - left, bottom - top
    for y in range(top, bottom):
        for x in range(left, right):
            at = 4 * (y * picture.width + x)
            if not pixels[at + 3] and ((2 * (x - left) + 1 - wide) * high) ** 2 + ((2 * (y - top) + 1 - high) * wide) ** 2 <= (wide * high) ** 2:
                pixels[at:at + 4] = bytes(SHADOW)
    return Picture(picture.width, picture.height, bytes(pixels))


def _notes(folder: Path) -> tuple[int, dict, dict, dict, dict]:
    notes = json.loads((folder / "dessins.json").read_text(encoding="utf-8"))
    scale, anchors, follows = notes["echelle"], notes["ancres"], {}
    for text, index in notes.get("couleurs", {}).items():
        if not re.fullmatch(r"#[0-9a-fA-F]{6}", text) or index not in range(1, 16):
            raise ValueError(f"couleur mal notée : {text}")
        follows[tuple(bytes.fromhex(text[1:]))] = index
    if scale not in range(1, MAX_SCALE + 1):
        raise ValueError(f"échelle de 1 à {MAX_SCALE}")
    return scale, anchors, follows, dict(notes.get("ombres", {})), dict(notes.get("copies", {}))


def load_folder(root: Path) -> tuple[list[Art], list[Problem]]:
    """Tous les dessins de `root`, et tout ce qui ne va pas."""
    images, problems = [], []
    for folder in sorted(p for p in root.iterdir() if p.is_dir()):
        if folder.name not in FIGHTERS:
            problems.append(Problem(folder, f"personnage inconnu ; attendu : {', '.join(FIGHTERS)}"))
            continue
        try:
            scale, anchors, follows, shadows, copies = _notes(folder)
        except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
            problems.append(Problem(folder / "dessins.json", f"illisible : {error}"))
            continue
        for path in sorted(folder.glob("*.png")):
            try:
                if not re.fullmatch(r"\d{3}", path.stem):
                    raise ValueError("nom attendu : trois chiffres, le numéro de l'image")
                x, y = anchors[path.stem]
                drawing = read_png(path.read_bytes())
                for name in (path.stem, *(n for n, source in copies.items() if source == path.stem and not (folder / f"{n}.png").exists())):
                    shown = with_shadow(drawing, (int(x), int(y)), shadows[name]) if name in shadows else drawing
                    images.append(to_art(fighter_name(FIGHTERS.index(folder.name), int(name)), shown, scale, (int(x), int(y)), follows))
            except KeyError:
                problems.append(Problem(path, "point d'ancrage absent de dessins.json"))
            except (PngError, ValueError, TypeError) as error:
                problems.append(Problem(path, str(error)))
    return images, problems
