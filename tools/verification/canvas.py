"""Mode HD comparé au mode Classic, sur les parties déjà relevées pour le moteur.

    python -m verification.canvas               compare une image sur dix de chaque partie, puis écrit reports/mode_hd.md
    python -m verification.canvas NOM IMAGE [PAQUET] [--large]   écrit l'image du mode HD en PNG, avec les dessins de PAQUET s'il est donné, en 4/3 ou en 16/9

Le paquet témoin contient chaque image de combattant du jeu, remontée en grand comme un dessin HD. Le mode HD, réglé pour ne rien embellir, doit
alors rendre l'image Classic agrandie, point pour point : position, retournement, ordre, couleurs et mélanges sont donc justes.
"""
from __future__ import annotations

import struct
import sys
import zlib
from pathlib import Path
from typing import NamedTuple

from asset_extractor.export import CANVAS, ORIGIN
from gamedata.graphics import compose
from gamedata.objects import ObjectTables
from gamedata.tables import CHARACTERS
from rom_analyzer.locate import find_rom
from snes.graphics import rgb
from snes.rom import load_rom
from sprite_converter.pack import Art, build, fighter_name

from .engine import FOLDER, GAMES, REPO, ROM, _call, play_all, trace

WITNESS = REPO / "reports/engine/temoin.hdpack"     # tiré de la ROM : reste sur la machine
REPORT = REPO / "reports/mode_hd.md"
WIDTH, WIDE, HEIGHT = 1024, 1392, 896


class Painted(NamedTuple):
    number: int
    mode: int
    wrong: int           # points de la console différents
    images: int          # images HD montrées
    micros: int
    middle: int          # points différents au milieu de l'image 16/9 ; -1 : non comparable


def witness(scale: int = 1) -> bytes:
    """`scale` : taille des dessins, en points HD pour un point d'origine. Le résultat à l'écran doit être le même."""
    t, out = ObjectTables(load_rom(find_rom(None))), []
    for character in range(len(CHARACTERS)):
        palette = t.palette(64 + 16 * character)
        for number in range(t.fighter_image_count(character)):
            pieces, data = t.fighter_pieces(character, number), t.fighter_tiles(character, number)
            image = compose(pieces, {0: data}, ORIGIN, CANVAS) if pieces and data else None
            bounds = image and image.bounds()
            if not bounds:
                continue
            left, top, right, bottom = bounds
            rows = image.crop(left, top, right - left, bottom - top).rows
            used = sorted(set(b"".join(rows)) - {0})
            table = bytes(used.index(i) + 1 if i in used else 0 for i in range(256))
            rows = [bytes(v for v in row.translate(table) for _ in range(scale)) for row in rows for _ in range(scale)]
            colors = [(*rgb(palette[i % 16]), i) for i in used]
            out.append(Art(fighter_name(character, number), scale, ((ORIGIN[0] - left) * scale, (ORIGIN[1] - top) * scale), colors, rows))
    return build(out)


def compare(name: str, step: int = 10, pack: Path | None = WITNESS) -> list[Painted]:
    folder = trace(name)
    lines = _call("canvas", ROM, folder / "play.txt", GAMES[name][1], step, pack or "-").splitlines()
    return [Painted(*map(int, line.split())) for line in lines]


def write_png(path: Path, picture: bytes) -> None:
    """`picture` : mots XRGB, petit-boutistes."""
    def chunk(kind: bytes, data: bytes) -> bytes:
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    width = len(picture) // 4 // HEIGHT
    rgb_bytes = bytearray(width * HEIGHT * 3)
    for i in range(3):
        rgb_bytes[i::3] = picture[2 - i::4]
    lines = b"".join(b"\0" + rgb_bytes[y:y + 3 * width] for y in range(0, len(rgb_bytes), 3 * width))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, HEIGHT, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(lines, 6)) + chunk(b"IEND", b""))


def picture(name: str, number: int, pack: Path | None = None, wide: bool = False) -> Path:
    folder = trace(name)
    _call("large" if wide else "canvas", ROM, folder / "play.txt", number, number, pack or "-", folder)
    raw, out = folder / f"hd_{number}.bin", folder / f"hd_{number}.png"
    write_png(out, raw.read_bytes())
    raw.unlink()
    return out


def compare_all(step: int = 10) -> dict[str, list[Painted]]:
    WITNESS.write_bytes(witness())
    return dict(zip(GAMES, play_all(tuple(GAMES), lambda name: compare(name, step))))


def report(results: dict[str, list[Painted]]) -> str:
    lines = ["# Mode HD comparé au mode Classic", "", "Fichier produit par `python -m verification.canvas`, avec le paquet témoin.", "",
             "| Partie | Images | Différentes | Points différents | Images HD montrées | Durée médiane | 16/9 : comparées | différentes |", "|---|---:|---:|---:|---:|---:|---:|---:|"]
    for name, r in results.items():
        lines.append(f"| {name} | {len(r)} | {sum(p.wrong > 0 for p in r)} | {sum(p.wrong for p in r)} | {sum(p.images for p in r)} "
                     f"| {sorted(p.micros for p in r)[len(r) // 2] / 1000:.1f} ms "
                     f"| {sum(p.middle >= 0 for p in r)} | {sum(p.middle > 0 for p in r)} |")
    lines += ["", "## Images différentes", ""]
    lines += [f"- {name} {p.number} : {p.wrong} points, mode {p.mode}" for name, r in results.items() for p in r if p.wrong]
    return "\n".join(lines) + "\n"


def main() -> None:
    given = [a for a in sys.argv[1:] if a != "--large"]
    if len(given) in (2, 3):
        print(picture(given[0], int(given[1]), Path(given[2]) if len(given) == 3 else None, "--large" in sys.argv))
        return
    text = report(compare_all())
    REPORT.write_text(text)
    print("\n".join(text.splitlines()[4:60]))


if __name__ == "__main__":
    main()
