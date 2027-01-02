"""Images où un combattant disparaît, apparaît ou file trop vite : le jeu entrelace en damier deux copies de la même pose, décalées ou étirées, ou retire des points.
Elles se calculent donc à partir d'un dessin. Les mesures faites sur les images d'origine sont dans docs/hd_mode.md."""
from __future__ import annotations

from typing import NamedTuple

from .png import Picture

_ORDER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)   # trame ordonnée 4 × 4 : moins de 8 est un damier


class Dissolution(NamedTuple):
    source: str                                      # le dessin de départ
    copies: list[tuple[int, int, int, int]]          # une ou deux : décalage en points HD, puis largeur et hauteur en centièmes, depuis l'ancre
    filled: int                                      # points gardés, en centièmes


def read_dissolution(entry: dict) -> Dissolution:
    """ValueError si elle est mal notée."""
    unknown = set(entry) - {"dessin", "copies", "points"}
    source, copies, filled = entry.get("dessin"), entry.get("copies"), entry.get("points", 100)
    if unknown or not isinstance(source, str) or type(filled) is not int or not 1 <= filled <= 100 or not isinstance(copies, list) or len(copies) not in (1, 2):
        raise ValueError("dissolution mal notée : attendu « dessin », une ou deux « copies », et « points » de 1 à 100")
    for copy in copies:
        if not isinstance(copy, list) or len(copy) != 4 or any(type(v) is not int for v in copy) or not all(50 <= v <= 200 for v in copy[2:]) or max(map(abs, copy[:2])) > 200:
            raise ValueError("dissolution mal notée : une copie est [décalage x, décalage y, largeur, hauteur], ces deux dernières de 50 à 200")
    return Dissolution(source, [tuple(copy) for copy in copies], filled)


def dissolve(picture: Picture, anchor: tuple[int, int], effect: Dissolution, grain: int, room: list[int] | None = None) -> tuple[Picture, tuple[int, int]]:
    """`grain` : côté d'un point du damier, en points HD. `room` : place à garder autour de l'ancre, pour l'ombre. Rend l'image et son ancre."""
    sides = [room or [0, 0, 0, 0]]
    for dx, dy, wide, high in effect.copies:
        sides.append([dx - anchor[0] * wide // 100 - 1, dy - anchor[1] * high // 100 - 1,
                      dx + (picture.width - anchor[0]) * wide // 100 + 1, dy + (picture.height - anchor[1]) * high // 100 + 1])
    left, top, right, bottom = min(s[0] for s in sides), min(s[1] for s in sides), max(s[2] for s in sides), max(s[3] for s in sides)
    source = memoryview(picture.pixels).cast("I")
    layers = []
    for dx, dy, wide, high in effect.copies:
        columns = [(x - dx) * 100 // wide + anchor[0] for x in range(left, right)]
        layers.append(([c if 0 <= c < picture.width else -1 for c in columns], [(y - dy) * 100 // high + anchor[1] for y in range(top, bottom)]))
    out = memoryview(bytearray(4 * (right - left) * (bottom - top))).cast("I")
    at = 0
    for y in range(bottom - top):
        gy = (y + top) // grain
        for x in range(right - left):
            gx = (x + left) // grain
            if effect.filled == 100 or _ORDER[(gy & 3) * 4 + (gx & 3)] * 100 < effect.filled * 16:
                columns, rows = layers[(gx + gy if effect.filled == 100 else gy) % len(layers)]   # troué, le damier n'a plus qu'une parité : une ligne sur deux
                if columns[x] >= 0 and 0 <= rows[y] < picture.height:
                    out[at] = source[rows[y] * picture.width + columns[x]]
            at += 1
    return Picture(right - left, bottom - top, out.tobytes()), (-left, -top)
