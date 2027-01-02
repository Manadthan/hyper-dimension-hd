"""Transformations : mods/characters/<nom>/forme.json, et les dessins du personnage transformé à côté, comme dans assets/hd/combattants.

`personnage` : qui se transforme ; une transformation au plus par personnage. `attaque`, `defense` : ajoutés aux bonus du jeu. `trames_a_tenir` : L et R, immobile.
`ki_par_seconde` : ce qu'elle coûte, 0 à 60. `ki_minimum` : elle cesse à ce ki.

Tant qu'un dessin manque, d'autres cheveux sur ceux qui existent :
`dessins`, {"#ancienne": ["#nouvelle", n]} : sur les dessins HD du personnage, dans la chevelure seulement ; n est la couleur d'origine, de 1 à 15, qu'elle suit ;
`aura`, facultatif, même forme : d'autres couleurs à changer sur les dessins où une aura entoure le personnage ; la première n'est qu'à l'aura ;
`originaux` : sur les images du jeu, `cheveux` et `peau`, une couleur que seuls les cheveux ont, une que seule la peau a, et `teintes`, {"n": "#nouvelle"}, cinq au plus ;
`sommet`, facultatif, [première image, dernière, hauteur] : dans ces images, toute couleur à teindre plus haut que cela au-dessus de l'ancre est aux cheveux.
"""
from __future__ import annotations

import json
import re
from dataclasses import dataclass
from pathlib import Path

from .art import FIGHTERS, Problem, load_fighter
from .pack import Art, Form, formed_name
from .png import Picture

Rgb = tuple[int, int, int]

TINTS = 5                                          # FORM_TINTS, dans forms.h
HEAD, LOCK, NEXT = 96, 300, 8                      # en points HD, à l'échelle 4 : hauteur d'une tête coiffée ; taille d'une mèche ; distance d'une pointe à sa mèche
FRAMES = 60                                        # trames par seconde, pour convertir un coût


@dataclass
class Mod:
    folder: Path
    form: Form
    hair: dict[Rgb, tuple[Rgb, int]]               # `dessins`
    aura: dict[Rgb, tuple[Rgb, int]]               # `aura` ; la première couleur dit qu'un dessin en a une


def _whole(notes: dict, name: str, low: int, high: int) -> int:
    value = notes[name]
    if type(value) is not int or not low <= value <= high:
        raise ValueError(f"{name} : un nombre entier de {low} à {high}")
    return value


def _color(text: object) -> bytes:
    if not isinstance(text, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", text):
        raise ValueError(f"couleur mal notée : {text}")
    return bytes.fromhex(text[1:])


def _originals(notes: dict) -> tuple[int, int, tuple[tuple[int, bytes], ...], tuple[int, int, int]]:
    if set(notes) - {"sommet"} != {"cheveux", "peau", "teintes"} or not 0 < len(notes["teintes"]) <= TINTS:
        raise ValueError(f"originaux : cheveux, peau, et une à {TINTS} teintes")
    tints = tuple((int(index), _color(color)) for index, color in notes["teintes"].items())
    if any(index not in range(1, 16) for index, _ in tints):
        raise ValueError("teintes : couleurs du jeu de 1 à 15")
    crown = tuple(notes.get("sommet", (0, 0, 0)))
    if len(crown) != 3 or any(type(v) is not int or v not in range(256) for v in crown):
        raise ValueError("sommet : trois nombres de 0 à 255")
    return _whole(notes, "cheveux", 1, 15), _whole(notes, "peau", 1, 15), tints, crown


def _hair(notes: dict) -> dict[Rgb, tuple[Rgb, int]]:
    hair = {}
    for old, (new, index) in notes.items():
        if index not in range(1, 16):
            raise ValueError("dessins : couleur suivie de 1 à 15")
        hair[tuple(_color(old))] = tuple(_color(new)), index
    return hair


def read_form(folder: Path) -> Mod:
    """ValueError ou KeyError si la fiche ne convient pas."""
    notes = json.loads((folder / "forme.json").read_text(encoding="utf-8"))
    known = {"nom", "personnage", "attaque", "defense", "trames_a_tenir", "ki_par_seconde", "ki_minimum", "originaux", "dessins", "aura"}
    if extra := set(notes) - known:
        raise ValueError(f"inconnu : {', '.join(sorted(extra))}")
    if notes["personnage"] not in FIGHTERS:
        raise ValueError(f"personnage inconnu ; attendu : {', '.join(FIGHTERS)}")
    cost = _whole(notes, "ki_par_seconde", 0, FRAMES)
    form = Form(FIGHTERS.index(notes["personnage"]), _whole(notes, "attaque", 0, 100), _whole(notes, "defense", 0, 100), _whole(notes, "trames_a_tenir", 1, 600),
                round(FRAMES / cost) if cost else 0, _whole(notes, "ki_minimum", 1, 999),
                *(_originals(notes["originaux"]) if "originaux" in notes else ()))
    return Mod(folder, form, _hair(notes.get("dessins", {})), _hair(notes.get("aura", {})))


def recolor(picture: Picture, hair: dict[Rgb, tuple[Rgb, int]], aura: dict[Rgb, tuple[Rgb, int]] = {}) -> Picture:
    """Change les couleurs de la chevelure. Les points de ces couleurs qui se touchent forment des ensembles : en sont le plus grand, ce qu'il entoure à hauteur de
    tête (yeux, mèches fines), les autres de plus de LOCK points (longs cheveux coupés par un bras), et ceux qui sont juste à côté de ces derniers.
    Si le dessin a plus de LOCK points de la première couleur d'`aura`, celles-ci comptent aussi ; un petit ensemble qui n'a que les suivantes est un reflet de la peau."""
    wide, pixels = picture.width, bytearray(picture.pixels)
    glow = bytes((*next(iter(aura)), 255)) if aura else b""
    lit = bool(aura) and sum(picture.pixels[i:i + 4] == glow for i in range(0, len(pixels), 4)) > LOCK
    shared = {bytes((*old, 255)) for old in aura} - {glow} if lit else set()
    if lit:
        hair = hair | aura
    new = {bytes((*old, 255)): bytes((*color, 255)) for old, (color, _) in hair.items()}
    left = {i for i in range(wide * picture.height) if picture.pixels[4 * i:4 * i + 4] in new}
    groups: list[tuple[list[int], tuple[int, int, int, int]]] = []
    while left:
        group = [left.pop()]
        for at in group:
            for next_ in [at + dy * wide + dx for dy in (-1, 0, 1) for dx in (-1, 0, 1) if 0 <= at % wide + dx < wide]:
                if next_ in left:
                    left.remove(next_)
                    group.append(next_)
        columns, rows = [i % wide for i in group], [i // wide for i in group]
        groups.append((group, (min(columns), min(rows), max(columns), max(rows))))
    groups.sort(key=lambda g: len(g[0]), reverse=True)

    def near(a: tuple[int, int, int, int], b: tuple[int, int, int, int], gap: int) -> bool:
        return a[0] - gap <= b[2] and b[0] - gap <= a[2] and a[1] - gap <= b[3] and b[1] - gap <= a[3]

    if groups:
        x0, y0, x1, y1 = groups[0][1]
        head = x0, y0, x1, min(y1, y0 + HEAD * (2 if lit else 1))                 # une aura commence bien plus haut que les cheveux
        locks = [box for group, box in groups[1:] if len(group) >= LOCK]
        for group, box in groups:
            if shared and len(group) < LOCK and all(picture.pixels[4 * i:4 * i + 4] in shared for i in group):
                continue
            if len(group) >= LOCK or group is groups[0][0] or any(near(box, lock, NEXT) for lock in locks):
                chosen = group
            else:
                chosen = [i for i in group if head[0] <= i % wide <= head[2] and head[1] <= i // wide <= head[3]]
            for i in chosen:
                pixels[4 * i:4 * i + 4] = new[bytes(pixels[4 * i:4 * i + 4])]
    return Picture(wide, picture.height, bytes(pixels))


def load_forms(root: Path, drawings: Path) -> tuple[list[Mod], list[Art], list[Problem]]:
    """Les transformations de `root`, leurs images, et tout ce qui ne va pas. `drawings` : assets/hd, pour recolorer les dessins qu'elles n'ont pas."""
    mods, images, problems = [], [], []
    for folder in sorted(p for p in root.iterdir() if p.is_dir()) if root.is_dir() else ():
        try:
            mod = read_form(folder)
            if any(m.form.character == mod.form.character for m in mods):
                raise ValueError(f"{FIGHTERS[mod.form.character]} a déjà une transformation")
        except KeyError as error:
            problems.append(Problem(folder / "forme.json", f"absent : {error.args[0]}"))
            continue
        except (OSError, ValueError, TypeError, AttributeError) as error:
            problems.append(Problem(folder / "forme.json", f"illisible : {error}"))
            continue
        mods.append(mod)
        found, bad = load_fighter(folder, mod.form.character) if any(folder.glob("*.png")) else ([], [])
        problems += bad
        own = drawings / "combattants" / FIGHTERS[mod.form.character]
        if mod.hair and own.is_dir():
            drawn = {a.name for a in found}
            follows = {color: index for color, index in (*mod.hair.values(), *mod.aura.values())}
            found += [a for a in load_fighter(own, mod.form.character, lambda p, mod=mod: recolor(p, mod.hair, mod.aura), follows)[0] if a.name not in drawn]
        for art in found:
            art.name = formed_name(art.name)
        images += found
    return mods, images, problems
