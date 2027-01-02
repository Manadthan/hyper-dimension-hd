"""Le dossier des dessins, assets/hd : `combattants/<personnage>/NNN.png`, `objets/<personnage ou communs>/SS_II.png`, `decors/NN/<plan>.png`, et un dessins.json
à côté des images.

`echelle` : points HD pour un point d'origine. `couleurs`, {"#rrvvbb": n}, si besoin : la couleur d'origine que suit une couleur du dessin quand le jeu change
de palette ; de 1 à 15 pour un combattant ou un objet, de 32 à 127 pour un décor.

Combattants, NNN étant le numéro d'image du jeu, et objets, SS la suite et II l'image :
`ancres`, {"NNN": [x, y]}, le point d'ancrage dans chaque PNG, en points HD ;
`ombres`, {"NNN": [gauche, haut, droite, bas]}, l'ombre au sol, en points HD depuis l'ancre : un ovale uni, ajouté derrière le dessin ;
`copies`, {"NNN": "MMM"}, les images NNN qui montrent le dessin MMM, chacune avec son ombre, tant qu'elles n'ont pas le leur ;
`dissolutions`, {"NNN": {"dessin": "MMM", "copies": [[dx, dy, largeur, hauteur], …], "points": n}}, les images NNN calculées à partir du dessin MMM (dissolve.py),
chacune avec son ombre, tant qu'elles n'ont pas le leur ;
`objets_inclus`, [SS, …], combattants seulement : ses suites d'objets que ses dessins contiennent déjà ; elles ne se montrent pas sur un dessin ;
`palettes`, {"SS": n}, objets seulement : la palette du jeu qu'emploie chaque suite.

Décors, NN étant le numéro du jeu, et le plan `plan1` (devant), `plan2` (derrière) ou `sol` : un plan est dessiné entier.
`palette` : celle du décor dans le jeu ; `aussi`, [n, …], les décors qui montrent les mêmes plans sous une autre lumière, tant qu'ils n'ont pas les leurs.
"""
from __future__ import annotations

import json
import re
import sys
from collections.abc import Callable
from dataclasses import replace
from pathlib import Path
from typing import NamedTuple

from .dissolve import dissolve, read_dissolution
from .pack import MAX_COLORS, MAX_SCALE, MAX_SIDE, Art, Color, fighter_name, included_name, object_name, stage_name
from .png import Picture, PngError, read_png

FIGHTERS = ("goku", "vegeta", "gohan", "gotenks", "vegetto", "piccolo", "freezer", "cell", "mr_buu", "buu")   # dans l'ordre du jeu
KINDS = (*FIGHTERS, "communs")                      # à qui sont les objets ; « communs » : étincelles, poussière, éclats
STAGES, PLANES = 18, {"plan1": 1, "plan2": 2, "sol": 3}
STAGE_SCALE_MAX = 4                                 # un décor remplit l'image : plus fin, il ne se verrait pas
_FIGHTER_PALETTES = 64                              # seize par personnage ; la première est celle de plein jour

SHADOW = (99, 66, 173, 255)                         # le violet des ombres du jeu


def plane_size(stage: int, plane: str) -> tuple[int, int]:
    """En points d'origine. ValueError si ce décor n'a pas ce plan."""
    if plane not in PLANES or (plane == "sol") != (stage in (6, 7, 8) and plane != "plan1"):
        raise ValueError("ce décor n'a pas ce plan ; attendu : " + ("plan1, sol" if stage in (6, 7, 8) else "plan1, plan2"))
    return 256 if stage in (3, 4, 5) else 512, 512 if plane == "sol" else 256


class Problem(NamedTuple):
    path: Path
    text: str


def to_art(name: int, picture: Picture, scale: int, anchor: tuple[int, int], follows: dict[tuple[int, int, int], int], palette: int = 0,
           whole: bool = False) -> Art:
    """Réduit l'image à ses points peints, sauf si `whole`. Lève ValueError, avec la raison, si le dessin ne convient pas."""
    points = memoryview(picture.pixels).cast("I").tolist()
    found = {word: word.to_bytes(4, sys.byteorder) for word in set(points)}
    bad = {word for word, p in found.items() if p[3] not in (0, 255)}
    if bad:
        half = next(i for i, word in enumerate(points) if word in bad)
        raise ValueError(f"point à demi transparent en {half % picture.width}, {half // picture.width} : tout point est plein ou vide")
    colors = sorted(p for p in found.values() if p[3])
    if not colors:
        raise ValueError("image vide")
    if whole:
        anchor = (0, 0)
    if len(colors) > MAX_COLORS:
        raise ValueError(f"{len(colors)} couleurs ; {MAX_COLORS} au plus")
    rank = {p: i + 1 for i, p in enumerate(colors)}
    indices = bytes(map({word: rank[p] if p[3] else 0 for word, p in found.items()}.__getitem__, points))
    rows = [indices[y:y + picture.width] for y in range(0, len(indices), picture.width)]
    used = [y for y, row in enumerate(rows) if whole or any(row)]
    left = 0 if whole else min(len(rows[y]) - len(rows[y].lstrip(b"\0")) for y in used)
    right = picture.width if whole else max(len(rows[y].rstrip(b"\0")) for y in used)
    if right - left > MAX_SIDE or used[-1] + 1 - used[0] > MAX_SIDE:
        raise ValueError(f"image de plus de {MAX_SIDE} points de côté")
    table: list[Color] = [(p[0], p[1], p[2], follows.get((p[0], p[1], p[2]), 0)) for p in colors]
    return Art(name, scale, (anchor[0] - left, anchor[1] - used[0]), table, [row[left:right] for row in rows[used[0]:used[-1] + 1]], palette)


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


def _colors(notes: dict, first: int, end: int) -> dict[tuple[int, int, int], int]:
    follows = {}
    for text, index in notes.get("couleurs", {}).items():
        if not re.fullmatch(r"#[0-9a-fA-F]{6}", text) or index not in range(first, end):
            raise ValueError(f"couleur mal notée : {text}")
        follows[tuple(bytes.fromhex(text[1:]))] = index
    return follows


def _read_notes(folder: Path, scale_max: int) -> dict:
    notes = json.loads((folder / "dessins.json").read_text(encoding="utf-8"))
    if notes["echelle"] not in range(1, scale_max + 1):
        raise ValueError(f"échelle de 1 à {scale_max}")
    return notes


def _sprites(folder: Path, shape: str, expected: str, place: Callable[[str, dict], tuple[int, int]],
             change: Callable[[Picture], Picture] = lambda p: p, more: dict[tuple[int, int, int], int] = {}) -> tuple[list[Art], list[Problem]]:
    """Images posées sur une ancre. `place` donne, pour un nom de fichier, le nom de l'image dans le paquet et sa palette ; `change` retouche le dessin, et `more` donne
    les couleurs d'origine que suivent ses nouvelles couleurs."""
    images, problems = [], []
    try:
        notes = _read_notes(folder, MAX_SCALE)
        scale, anchors, follows = notes["echelle"], notes["ancres"], _colors(notes, 1, 16) | more
        shadows, copies = dict(notes.get("ombres", {})), dict(notes.get("copies", {}))
        effects = {name: read_dissolution(entry) for name, entry in notes.get("dissolutions", {}).items()}
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        return [], [Problem(folder / "dessins.json", f"illisible : {error}")]
    for path in sorted(folder.glob("*.png")):
        try:
            if not re.fullmatch(shape, path.stem):
                raise ValueError(f"nom attendu : {expected}")
            x, y = anchors[path.stem]
            drawing = change(read_png(path.read_bytes()))
            twins = [n for n, source in copies.items() if source == path.stem]
            computed = [n for n, effect in effects.items() if effect.source == path.stem]
            for name in (path.stem, *(n for n in twins + computed if not (folder / f"{n}.png").exists())):
                if not re.fullmatch(shape, name):
                    raise ValueError(f"copie ou dissolution mal nommée : {name}")
                shown, anchor = drawing, (int(x), int(y))
                if name in computed and name != path.stem:
                    shown, anchor = dissolve(drawing, anchor, effects[name], max(1, scale // 2), shadows.get(name))
                if name in shadows:
                    shown = with_shadow(shown, anchor, shadows[name])
                number, palette = place(name, notes)
                images.append(to_art(number, shown, scale, anchor, follows, palette))
        except KeyError:
            problems.append(Problem(path, "point d'ancrage absent de dessins.json"))
        except (PngError, ValueError, TypeError) as error:
            problems.append(Problem(path, str(error)))
    return images, problems


def _folders(root: Path, names: tuple[str, ...], what: str) -> tuple[list[Path], list[Problem]]:
    folders = sorted(p for p in root.iterdir() if p.is_dir())
    return ([p for p in folders if p.name in names], [Problem(p, f"{what} inconnu ; attendu : {', '.join(names)}") for p in folders if p.name not in names])


def load_fighter(folder: Path, number: int, change: Callable[[Picture], Picture] = lambda p: p,
                 more: dict[tuple[int, int, int], int] = {}) -> tuple[list[Art], list[Problem]]:
    return _sprites(folder, r"\d{3}", "trois chiffres, le numéro de l'image", lambda name, _: (fighter_name(number, int(name)), _FIGHTER_PALETTES + 16 * number),
                    change, more)


def _included(folder: Path, number: int) -> list[Art]:
    sequences = _read_notes(folder, MAX_SCALE).get("objets_inclus", [])
    if not isinstance(sequences, list) or any(type(s) is not int or not 0 <= s <= 255 for s in sequences):
        raise ValueError("objets_inclus : une liste de numéros de suites")
    return [Art(included_name(number, s), 1, (0, 0), [], [b"\0"]) for s in sorted(set(sequences))]


def load_fighters(root: Path) -> tuple[list[Art], list[Problem]]:
    folders, problems = _folders(root, FIGHTERS, "personnage")
    images = []
    for folder in folders:
        number = FIGHTERS.index(folder.name)
        found, bad = load_fighter(folder, number)
        images += found
        problems += bad
        if found:
            try:
                images += _included(folder, number)
            except ValueError as error:
                problems.append(Problem(folder / "dessins.json", str(error)))
    return images, problems


def load_objects(root: Path) -> tuple[list[Art], list[Problem]]:
    folders, problems = _folders(root, KINDS, "propriétaire")
    images = []
    for folder in folders:
        def place(name: str, notes: dict, kind: int = KINDS.index(folder.name)) -> tuple[int, int]:
            sequence, image = map(int, name.split("_"))
            palette = notes.get("palettes", {}).get(name[:2])
            if not isinstance(palette, int):
                raise ValueError(f"palette de la suite {name[:2]} absente de dessins.json")
            return object_name(kind, sequence, image), palette
        found, bad = _sprites(folder, r"\d\d_\d\d", "SS_II, la suite et l'image", place)
        images += found
        problems += bad
    return images, problems


def load_stages(root: Path) -> tuple[list[Art], list[Problem]]:
    folders, problems = _folders(root, tuple(f"{n:02}" for n in range(STAGES)), "décor")
    images = []
    for folder in folders:
        number = int(folder.name)
        try:
            notes = _read_notes(folder, STAGE_SCALE_MAX)
            scale, palette, also, follows = notes["echelle"], int(notes["palette"]), list(notes.get("aussi", [])), _colors(notes, 32, 128)
            if any(n not in range(STAGES) for n in also):
                raise ValueError("« aussi » : numéros de décors, de 0 à 17")
        except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
            problems.append(Problem(folder / "dessins.json", f"illisible : {error}"))
            continue
        for path in sorted(folder.glob("*.png")):
            try:
                width, height = plane_size(number, path.stem)
                picture = read_png(path.read_bytes())
                if (picture.width, picture.height) != (width * scale, height * scale):
                    raise ValueError(f"{picture.width} × {picture.height} points ; attendu : {width * scale} × {height * scale}")
                art = to_art(stage_name(number, PLANES[path.stem]), picture, scale, (0, 0), follows, palette, whole=True)
                images += [art, *(replace(art, name=stage_name(n, PLANES[path.stem])) for n in also if not (root / f"{n:02}" / path.name).exists())]
            except (PngError, ValueError) as error:
                problems.append(Problem(path, str(error)))
    return images, problems


_LOADERS = {"combattants": load_fighters, "objets": load_objects, "decors": load_stages}


def load_drawings(root: Path) -> tuple[list[Art], list[Problem]]:
    """Tous les dessins de `root`, et tout ce qui ne va pas."""
    folders, problems = _folders(root, tuple(_LOADERS), "dossier")
    images = []
    for folder in folders:
        found, bad = _LOADERS[folder.name](folder)
        images += found
        problems += bad
    return images, problems
