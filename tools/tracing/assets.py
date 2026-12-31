"""Compare les ressources lues dans la ROM à la mémoire du jeu en marche (images mémoire de hd_trace).

L'écran montre un état calculé une trame plus tôt, ou deux quand le jeu ne calcule qu'une trame sur deux (état $C0 en
vol) : `before` est l'image mémoire où l'on lit les structures, `dump` celle où l'on lit la mémoire vidéo et les couleurs.

Chaque fonction rend le nombre d'éléments par résultat. Les cas qui ne sont pas des erreurs ont leur propre nom, pour
que rien ne soit écarté en silence.
"""
from __future__ import annotations

from collections import Counter

from gamedata.graphics import Piece, compose
from gamedata.objects import COMMON, ObjectTables
from gamedata.screens import Layer, ScreenTables
from gamedata.sound import SoundTables
from gamedata.stages import StageTables
from gamedata.tables import CHARACTERS
from snes.graphics import Image, colors, tile

from .traces import Dump

FIGHT, RUNNING = 1, 4                                            # mode de jeu ($32) et étape du combat ($37)
_PLAYERS = ((0x3100, 0x000, 0xC000), (0x3200, 0x100, 0xE000))    # structure, première tuile, adresse en VRAM
_VRAM_SPRITES, _FIGHTER_BYTES = 0xC000, 0x1000
_OBJECTS, _OBJECT_COUNT = 0x3300, 10
_HIDDEN = 0x80
Oam = dict[tuple[int, int, int, int], set[tuple[int, int]]]      # (tuile, palette, retournements, taille) -> positions


def _signed(value: int) -> int:
    return (value + 0x8000 & 0xFFFF) - 0x8000


def fighting(dump: Dump) -> bool:
    """Combat en cours ; faux pendant les chargements."""
    return dump.byte(0x32) & 0x3F == FIGHT and dump.byte(0x37) & 0x3F == RUNNING


def oam(dump: Dump) -> Oam:
    out: Oam = {}
    for i in range(128):
        x, y, number, a = dump.oam[4 * i:4 * i + 4]
        high = dump.oam[512 + i // 4] >> 2 * (i % 4) & 3
        key = number | (a & 1) << 8, a >> 1 & 7, a >> 6, 16 if high & 2 else 8
        out.setdefault(key, set()).add((x - 256 * (high & 1), y))
    return out


def _placed(p: Piece, flip: int, base: int, palette: int) -> tuple[int, int, tuple[int, int, int, int]]:
    """Position relative et clé OAM d'un morceau, retourné comme le fait $00:8000 (SA-1)."""
    x, y = (-p.x - p.size if flip & 1 else p.x), (-p.y - p.size if flip & 2 else p.y)
    flips = (p.flip_x ^ flip & 1) | (p.flip_y ^ flip >> 1) << 1
    return x, y, (p.tile + base & 0x1FF, (p.palette ^ palette) & 7, flips, p.size)


def _shown(pieces: list, x: int, y: int, sprites: Oam) -> bool:
    """Tous les morceaux visibles à l'écran sont dans l'OAM, à leur place."""
    return all((x + dx, y + dy & 0xFF) in sprites.get(key, ()) for dx, dy, key in pieces
               if -16 < x + dx < 256 and 0 <= y + dy < 224)


def check_fighters(dump: Dump, before: Dump, t: ObjectTables) -> Counter:
    """Tuiles en mémoire vidéo et morceaux dans l'OAM de l'image courante de chaque combattant."""
    out, sprites = Counter(), oam(dump)
    for at, base, vram in _PLAYERS:
        character, image = before.byte(at), before.word(at + 0x0A)
        if before.byte(at + 0x28) & _HIDDEN:
            out["combattant caché"] += 1
            continue
        tiles = t.fighter_tiles(character, image)[:_FIGHTER_BYTES]
        out["combattant, tuiles " + ("justes" if dump.vram[vram:vram + len(tiles)] == tiles else "différentes")] += 1
        x = _signed(before.word(at + 3) + before.word(at + 0x0E))
        y = _signed(before.word(at + 7) + before.word(at + 0x10))
        flip, palette = (before.byte(at + 0x12) ^ before.byte(at + 0x14)) >> 6, before.byte(at + 0x15) >> 1 & 7
        pieces = [_placed(p, flip, base, palette) for p in t.fighter_pieces(character, image) or []]
        out["combattant, sprites " + ("justes" if _shown(pieces, x, y, sprites) else "différents")] += 1
    return out


def check_objects(dump: Dump, before: Dump, t: ObjectTables) -> Counter:
    """Même contrôle pour les objets, dont la position exacte dépend de la caméra : elle est déduite d'un morceau."""
    out, sprites = Counter(), oam(dump)
    shown = colors(dump.cgram)
    for at in range(_OBJECTS, _OBJECTS + 16 * _OBJECT_COUNT, 16):
        if not before.byte(at) & 0x80:
            continue
        kind, number, frame, flip = before.byte(at) & 15, before.byte(at + 1), before.byte(at + 2), before.byte(at + 4)
        sequences = t.sequences(kind)
        if number >= len(sequences) or frame >= len(sequences[number]):
            out["objet en fin de suite"] += 1
            continue
        definition = t.pieces(sequences[number][frame])
        if not definition:
            out["objet sans image"] += 1
            continue
        base = before.byte(at + 3) << 4 & 0x1FF
        pieces = [_placed(p, flip >> 6, base, flip >> 1) for p in definition]
        found = any(_shown(pieces, x - dx, y - dy, sprites) for dx, dy, key in pieces for x, y in sprites.get(key, ()))
        if not found:                              # premier ou dernier instant, ou objet hors de l'écran
            out["objet non affiché"] += 1
            continue
        out["objet affiché"] += 1
        wanted = compose([p._replace(palette=0) for p in definition], t.tiles(kind, number), (256, 256), (512, 512))
        there = {0: dump.vram[_VRAM_SPRITES + 32 * base:]}
        same = compose([p._replace(palette=0) for p in definition], there, (256, 256), (512, 512)).rows == wanted.rows
        out["objet, dessin " + ("juste" if same else f"différent : {CHARACTERS[kind] if kind < COMMON else 'commun'} {number}")] += 1
        palette = t.object_palette(kind, number)
        slot = 128 + 16 * pieces[0][2][1]
        if palette is not None:
            right = t.palette(palette)[:16][1:] == shown[slot + 1:slot + 16]
            out["objet, palette " + ("juste" if right else "animée")] += 1
    return out


def check_stage(dump: Dump, t: StageTables) -> Counter:
    """Cellules des plans du décor, comparées pixel par pixel, et ses couleurs."""
    picture, out = t.stage_picture(dump.byte(0x54E)), Counter()
    for i, (name, image) in enumerate(picture.layers.items()):
        first = (dump.register(0x210B) >> 4 * i & 15) << 8          # 4 Kmots par unité, 32 octets par tuile
        for y in range(0, image.height, 8):
            for x in range(0, image.width, 8):
                if name == "sol":
                    number = dump.vram[2 * (16 * y + x // 8)]
                    raw = dump.vram[128 * number + 1:128 * number + 129:2]
                    rows = [raw[8 * r:8 * r + 8] for r in range(8)]
                else:
                    at = 0x8000 + 0x1000 * i + 0x800 * (x >> 8) + 2 * (4 * y + (x >> 3 & 31))
                    word = dump.vram[at] | dump.vram[at + 1] << 8
                    rows = tile(dump.vram, first + (word & 0x3FF))
                    if word & 0x4000:
                        rows = [r[::-1] for r in rows]
                    if word & 0x8000:
                        rows = rows[::-1]
                    base = (word >> 10 & 7) << 4
                    rows = [bytes(base | c if c else 0 for c in r) for r in rows]
                same = all(rows[r] == image.rows[y + r][x:x + 8] for r in range(8))
                out["cellule " + ("juste" if same else "fausse")] += 1
    shown = colors(dump.cgram)
    out["couleur différente"] += sum(1 for i, c in enumerate(picture.palette) if c and shown[i] != c)
    return out


def check_layer(dump: Dump, t: ScreenTables, layer: Layer) -> Counter:
    """Compare un plan d'écran à la mémoire vidéo, s'il y est : mêmes mots de carte, puis mêmes couleurs de pixels."""
    out, raw = Counter(), t.lzss(layer.map)[layer.start:layer.start + 0x800]
    image, palette = t.layer(layer)
    shown, used = colors(dump.cgram), set()
    depths = {1: (4, 4, 2), 2: (4, 4)}.get(dump.register(0x2105) & 7, ())
    for plane, bpp in enumerate(depths):
        screen = dump.register(0x2107 + plane)
        first = (dump.register(0x210B + (plane >> 1)) >> 4 * (plane & 1) & 15) * 0x2000 // (8 * bpp)
        start = (screen & 0xFC) << 9
        for at in range(start, start + 0x800 * (1 + (screen & 1)) * (1 + (screen >> 1 & 1)), 0x400):   # carte ou demi-carte
            there = dump.vram[at:at + len(raw)]
            cells = [i for i in range(0, len(raw) & ~63, 2) if there[i:i + 2] == raw[i:i + 2]]
            if bpp != layer.bpp or len(cells) < max(200, len(raw) // 4):
                continue
            for i in cells:
                word, x, y = raw[i] | raw[i + 1] << 8, 8 * (i // 2 % 32), 8 * (i // 64)
                if layer.front and not word & 0x2000:
                    continue
                cell = Image(8, 8)
                cell.draw(tile(dump.vram, first + (word & 0x3FF), bpp), 0, 0, (word >> 10 & 7) << bpp,
                          bool(word & 0x4000), bool(word & 0x8000))
                here = image.crop(x, y, 8, 8).pixels()
                kind = "cellule fausse" if cell.pixels() != here else "cellule juste" if any(here) else "cellule vide"
                out[kind] += 1
                used |= {c for c in here if c}
    if out:
        out["couleurs justes" if all(shown[c] == palette[c] for c in used) else "couleurs en fondu"] += 1
    return out


def check_sound(dump: Dump, t: SoundTables) -> Counter:
    """Blocs envoyés au processeur sonore, comparés à sa mémoire. Un bloc peut être recouvert par un envoi suivant."""
    out = Counter()
    fighters = (dump.byte(0x3100), dump.byte(0x3200))

    def compare(name: str, at: int, data: bytes) -> None:
        out[f"{name}, " + ("identique" if dump.aram[at:at + len(data)] == data else "différent")] += 1

    compare("pilote", *t.block(0)[0])
    for side, character in enumerate(fighters):
        for at, data in t.fighter_sound(character, side):
            compare("tables du combattant", at, data)
        for _, data in t.fighter_sound(character, 2):
            compare("échantillons du combattant", 0x5600 if side else 0x4000, data)
    return out
