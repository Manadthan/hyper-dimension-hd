"""Dessins du mode HD, sur des images fabriquées : PNG, contrôles, paquet, gabarits."""
import json
import struct
import zlib

import pytest

from sprite_converter.art import FIGHTERS, SHADOW, load_folder, to_art
from sprite_converter.pack import MAGIC, Art, build, encode_row, fighter_name
from sprite_converter.png import Picture, PngError, read_png, write_png
from sprite_converter.templates import ANCHOR, MARGIN, write_templates

RED, BLUE, NONE = (250, 20, 10, 255), (10, 30, 240, 255), (0, 0, 0, 0)


def picture(*rows):
    return Picture(len(rows[0]), len(rows), b"".join(bytes(p) for row in rows for p in row))


def decode_row(data, width):
    out, at = bytearray(), 0
    while data[at] or data[at + 1]:
        out += bytes(data[at]) + data[at + 2:at + 2 + data[at + 1]]
        at += 2 + data[at + 1]
    return bytes(out).ljust(width, b"\0")


def test_png_round_trip():
    p = picture((RED, NONE, BLUE), (NONE, BLUE, RED))
    assert read_png(write_png(p)) == p


@pytest.mark.parametrize("kind", range(5))
def test_png_filters_and_palette(kind):
    """Chaque filtre de ligne, sur une image à palette, comme en écrivent les logiciels de dessin."""
    width, rows = 5, [bytes((1, 2, 0, 2, 1)), bytes((2, 2, 1, 0, 1)), bytes((0, 1, 1, 2, 2))]
    raw, last = b"", bytes(width)
    for row in rows:
        raw += bytes([kind])
        for i, value in enumerate(row):
            a, b, c = row[i - 1] if i else 0, last[i], last[i - 1] if i else 0
            paeth = min((abs(b - c), 0, a), (abs(a - c), 1, b), (abs(a + b - 2 * c), 2, c))[2]
            raw += bytes([(value - (0, a, b, (a + b) // 2, paeth)[kind]) & 255])
        last = row
    chunk = lambda name, body: struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))
    data = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, 3, 8, 3, 0, 0, 0)) + chunk(b"PLTE", bytes((0, 0, 0, *RED[:3], *BLUE[:3])))
            + chunk(b"tRNS", b"\0") + chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    assert read_png(data) == picture(*([(NONE, RED, BLUE)[v] for v in row] for row in rows))


@pytest.mark.parametrize("damage", (lambda d: b"GIF89a" + d, lambda d: d[:40], lambda d: d.replace(b"IDAT", b"IDAX"), lambda d: d[:24] + b"\x10" + d[25:]))
def test_bad_png_is_refused(damage):
    with pytest.raises(PngError):
        read_png(damage(write_png(picture((RED, BLUE)))))


def test_row_encoding():
    for row in (b"", b"\0\0", b"\1", b"\0\1\2\0\0\3", bytes(600) + b"\7" * 600 + b"\0\1", b"\1" * 255 + b"\0" * 255 + b"\2"):
        assert decode_row(encode_row(row), len(row)) == row


def test_empty_borders_are_removed_and_the_anchor_follows():
    art = to_art(7, picture((NONE,) * 4, (NONE, NONE, RED, NONE), (NONE, BLUE, NONE, NONE)), 4, (3, 2), {RED[:3]: 5})
    assert (art.anchor, art.colors) == ((2, 1), [(*BLUE[:3], 0), (*RED[:3], 5)])
    assert art.rows == [b"\0\2", b"\1\0"]


def test_shadow_goes_behind_the_drawing(tmp_path):
    goku = tmp_path / "goku"
    goku.mkdir()
    (goku / "001.png").write_bytes(write_png(picture((NONE,) * 8, (NONE,) * 3 + (RED,) * 2 + (NONE,) * 3, (NONE,) * 8)))
    notes = {"echelle": 4, "ancres": {"001": [4, 3]}, "ombres": {"001": [-3, -3, 3, 0]}}
    (goku / "dessins.json").write_text(json.dumps(notes))
    (art,), problems = load_folder(tmp_path)
    assert not problems and art.anchor == (3, 3)
    assert [c[:3] for c in art.colors] == [SHADOW[:3], RED[:3]]
    assert art.rows == [b"\0\1\1\1\1\0", b"\1\1\2\2\1\1", b"\0\1\1\1\1\0"]
    notes["ombres"]["001"][0] = -5
    (goku / "dessins.json").write_text(json.dumps(notes))
    assert [p.text for p in load_folder(tmp_path)[1]] == ["ombre hors du dessin"]


def test_copies_show_the_same_drawing(tmp_path):
    goku = tmp_path / "goku"
    goku.mkdir()
    for name, color in (("001", RED), ("003", BLUE)):
        (goku / f"{name}.png").write_bytes(write_png(picture((color, color))))
    (goku / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {"001": [1, 1], "003": [0, 0]}, "copies": {"002": "001", "003": "001", "005": "004"}}))
    images, problems = load_folder(tmp_path)
    assert not problems
    assert {(a.name & 0xFFFF, a.anchor, a.colors[0][:3]) for a in images} == {(1, (1, 1), RED[:3]), (2, (1, 1), RED[:3]), (3, (0, 0), BLUE[:3])}


def test_bad_drawings_are_named(tmp_path):
    goku = tmp_path / "goku"
    goku.mkdir()
    (tmp_path / "krilin").mkdir()
    good = write_png(picture((RED,)))
    for name, data in {"001": good, "002": good, "003": write_png(picture(((1, 2, 3, 128),))), "004": write_png(picture((NONE,))), "abc": good,
                       "005": write_png(picture([(i, j, 0, 255) for i in range(16) for j in range(16)])), "006": b"rien"}.items():
        (goku / f"{name}.png").write_bytes(data)
    (goku / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {n: [0, 0] for n in ("001", "003", "004", "005", "006")}}))
    images, problems = load_folder(tmp_path)
    assert [a.name for a in images] == [fighter_name(0, 1)]
    texts = {p.path.name: p.text for p in problems}
    assert set(texts) == {"krilin", "002.png", "003.png", "004.png", "005.png", "006.png", "abc.png"}
    assert "à demi transparent en 0, 0" in texts["003.png"] and "256 couleurs" in texts["005.png"]


def test_pack_is_sorted_and_shares_its_palettes():
    images = [Art(fighter_name(c, 1), 4, (0, 0), [(1, 2, 3, 0)], [b"\1\0\1"]) for c in (5, 2)]
    data = build(images)
    assert data.startswith(MAGIC + struct.pack("<I", 2))
    first, second = (struct.unpack_from("<IBBHHhhII", data, 12 + 22 * i) for i in range(2))
    assert first[0] < second[0] and first[7:] == second[7:]
    with pytest.raises(ValueError):
        build(images + images[:1])


def test_template_marks_the_anchor(tmp_path):
    folder = tmp_path / "classic/combattants/goku"
    (folder / "images").mkdir(parents=True)
    (folder / "images/003.png").write_bytes(write_png(picture((RED, NONE), (BLUE, RED))))
    (folder / "combattant.json").write_text(json.dumps({"images": [{"numero": 0}, {"numero": 3, "fichier": "003.png", "ancre": [1, 2], "rectangles": [["corps", -4, -6, 5, 0]]}]}))
    out = tmp_path / "gabarits"
    assert write_templates(tmp_path / "classic", "goku", out, 4) == 1
    notes, guide = json.loads((out / "dessins.json").read_text()), read_png((out / "guides/003.png").read_bytes())
    x, y = notes["ancres"]["003"]
    assert (x, y) == ((4 + MARGIN) * 4, (6 + MARGIN) * 4)
    assert tuple(guide.pixels[4 * (y * guide.width + x):][:4]) == ANCHOR
    with pytest.raises(ValueError):
        write_templates(tmp_path / "classic", "goku", out, 2)


def test_order_of_fighters_is_the_game_s():
    from asset_extractor.export import slug
    from gamedata.tables import CHARACTERS
    assert FIGHTERS == tuple(map(slug, CHARACTERS))
