"""Dessins du mode HD, sur des images fabriquées : PNG, contrôles, paquet, gabarits."""
import json
import struct
import zlib

import pytest

from sprite_converter.art import FIGHTERS, SHADOW, load_drawings, load_fighters, load_objects, load_stages, to_art
from sprite_converter.dissolve import Dissolution, dissolve
from sprite_converter.forms import load_forms, recolor
from sprite_converter.pack import MAGIC, Art, build, encode_row, fighter_name, formed_name, object_name, stage_name
from sprite_converter.png import Picture, PngError, read_png, write_png
from sprite_converter.templates import ANCHOR, FORM_MARGIN, MARGIN, write_form_templates, write_object_templates, write_stage_templates, write_templates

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
    (art,), problems = load_fighters(tmp_path)
    assert not problems and art.anchor == (3, 3)
    assert [c[:3] for c in art.colors] == [SHADOW[:3], RED[:3]]
    assert art.rows == [b"\0\1\1\1\1\0", b"\1\1\2\2\1\1", b"\0\1\1\1\1\0"]
    notes["ombres"]["001"][0] = -5
    (goku / "dessins.json").write_text(json.dumps(notes))
    assert [p.text for p in load_fighters(tmp_path)[1]] == ["ombre hors du dessin"]


def test_copies_show_the_same_drawing(tmp_path):
    goku = tmp_path / "goku"
    goku.mkdir()
    for name, color in (("001", RED), ("003", BLUE)):
        (goku / f"{name}.png").write_bytes(write_png(picture((color, color))))
    (goku / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {"001": [1, 1], "003": [0, 0]}, "copies": {"002": "001", "003": "001", "005": "004"}}))
    images, problems = load_fighters(tmp_path)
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
    images, problems = load_fighters(tmp_path)
    assert [a.name for a in images] == [fighter_name(0, 1)]
    texts = {p.path.name: p.text for p in problems}
    assert set(texts) == {"krilin", "002.png", "003.png", "004.png", "005.png", "006.png", "abc.png"}
    assert "à demi transparent en 0, 0" in texts["003.png"] and "256 couleurs" in texts["005.png"]


def test_pack_is_sorted_and_shares_its_palettes():
    images = [Art(fighter_name(c, 1), 4, (0, 0), [(1, 2, 3, 0)], [b"\1\0\1"]) for c in (5, 2)]
    data = build(images)
    assert data.startswith(MAGIC + struct.pack("<II", 2, 0))
    first, second = (struct.unpack_from("<IBBHHhhHII", data, 16 + 24 * i) for i in range(2))
    assert first[0] < second[0] and first[8:] == second[8:]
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


def test_objects_carry_the_palette_of_their_sequence(tmp_path):
    folder = tmp_path / "communs"
    folder.mkdir()
    for name in ("03_01", "04_00", "3_1"):
        (folder / f"{name}.png").write_bytes(write_png(picture((RED, BLUE))))
    (folder / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {"03_01": [1, 0], "04_00": [0, 0]}, "palettes": {"03": 34}, "couleurs": {"#fa140a": 9}}))
    (art,), problems = load_objects(tmp_path)
    assert (art.name, art.palette, art.anchor, dict((c[:3], c[3]) for c in art.colors)) == (object_name(10, 3, 1), 34, (1, 0), {RED[:3]: 9, BLUE[:3]: 0})
    assert {p.path.name for p in problems} == {"04_00.png", "3_1.png"}


def flat(width, height, color):
    return write_png(Picture(width, height, bytes(color) * width * height))


def test_a_stage_lends_its_planes(tmp_path):
    """Un plan reste entier, même vide sur ses bords, et sert aux décors nommés qui n'ont pas le leur."""
    for number in ("03", "05", "18"):
        (tmp_path / number).mkdir()
    plane = Picture(256, 256, bytes(NONE) * (256 * 256 - 1) + bytes(RED))
    (tmp_path / "03/plan1.png").write_bytes(write_png(plane))
    (tmp_path / "03/plan2.png").write_bytes(flat(256, 256, BLUE))
    (tmp_path / "05/plan1.png").write_bytes(flat(256, 256, BLUE))
    (tmp_path / "03/dessins.json").write_text(json.dumps({"echelle": 1, "palette": 19, "aussi": [4, 5]}))
    (tmp_path / "05/dessins.json").write_text(json.dumps({"echelle": 1, "palette": 21}))
    images, problems = load_stages(tmp_path)
    assert [p.path.name for p in problems] == ["18"]
    assert {(a.name, a.palette) for a in images} == {(stage_name(s, p), 21 if (s, p) == (5, 1) else 19) for s in (3, 4, 5) for p in (1, 2)}
    art = next(a for a in images if a.name == stage_name(4, 1))
    assert (len(art.rows), {len(r) for r in art.rows}, art.rows[-1][-1]) == (256, {256}, 1)
    assert len(build(images)) < 2 * len(build([a for a in images if a.name >> 16 & 15 != 4]))


@pytest.mark.parametrize("stage, plane, size, scale, text", (
    ("00", "plan1", (256, 256), 1, "attendu : 512 × 256"), ("00", "sol", (512, 512), 1, "plan1, plan2"), ("06", "plan2", (512, 256), 1, "plan1, sol"),
    ("06", "sol", (512, 256), 1, "attendu : 512 × 512"), ("00", "ciel", (512, 256), 1, "plan1, plan2"), ("00", "plan1", (512, 256), 5, "échelle de 1 à 4")))
def test_bad_planes_are_named(tmp_path, stage, plane, size, scale, text):
    (tmp_path / stage).mkdir()
    (tmp_path / stage / f"{plane}.png").write_bytes(flat(*size, RED))
    (tmp_path / stage / "dessins.json").write_text(json.dumps({"echelle": scale, "palette": 16}))
    images, (problem,) = load_stages(tmp_path)
    assert not images and text in problem.text


def test_the_folder_gathers_the_three_kinds(tmp_path):
    for name in ("combattants/goku", "objets/goku", "decors/00", "musique"):
        (tmp_path / name).mkdir(parents=True)
    notes = {"echelle": 1, "ancres": {"001": [0, 0], "01_02": [0, 0]}, "palettes": {"01": 280}, "palette": 16}
    for name, data in (("combattants/goku/001", flat(1, 1, RED)), ("objets/goku/01_02", flat(1, 1, RED)), ("decors/00/plan2", flat(512, 256, RED))):
        (tmp_path / f"{name}.png").write_bytes(data)
        (tmp_path / name).parent.joinpath("dessins.json").write_text(json.dumps(notes))
    images, problems = load_drawings(tmp_path)
    assert {(a.name, a.palette) for a in images} == {(fighter_name(0, 1), 64), (object_name(0, 1, 2), 280), (stage_name(0, 2), 16)}
    assert [p.path.name for p in problems] == ["musique"]


def test_templates_of_objects_and_stages_can_be_loaded_back(tmp_path):
    """Un guide, recopié tel quel dans le dossier des dessins, est accepté : place, taille, ancre et palette conviennent."""
    classic = tmp_path / "classic"
    for name in ("objets/00", "objets/10", "decors"):
        (classic / name).mkdir(parents=True)
    for name in ("objets/00/05_00", "objets/10/01_00"):
        (classic / f"{name}.png").write_bytes(write_png(picture((RED, NONE), (BLUE, RED))))
    image = {"taille": [2, 2], "ancre": [1, 1]}
    suites = [[{"palette": 1, "images": []}] * 5 + [{"palette": "combattant", "images": [None, image | {"fichier": "05_00.png"}]}]] + [[]] * 9
    suites += [[{"palette": 1, "images": []}, {"palette": 34, "images": [image | {"fichier": "01_00.png"}]}]]
    (classic / "objets/objets.json").write_text(json.dumps([{"suites": s} for s in suites]))
    chunk = lambda name, body: struct.pack(">I", len(body)) + name + body + struct.pack(">I", zlib.crc32(name + body))
    indexed = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 512, 256, 8, 3, 0, 0, 0)) + chunk(b"PLTE", bytes(3 * 33) + bytes((1, 2, 3)) * 223)
               + chunk(b"tRNS", b"\0") + chunk(b"IDAT", zlib.compress((b"\0" + bytes(200) + b"\x21" * 312) * 256)) + chunk(b"IEND", b""))
    (classic / "decors/plan.png").write_bytes(indexed)
    stages = [{"numero": n, "ressource": 16, "palette": 16 + n, "animees": [33], "plans": {"plan1": "plan.png", "plan2": "plan.png"}} for n in range(3)]
    (classic / "decors/decors.json").write_text(json.dumps(stages))
    out = tmp_path / "hd"
    assert write_object_templates(classic, "goku", out / "objets/goku", 4) == write_object_templates(classic, "communs", out / "objets/communs", 4) == 1
    assert write_stage_templates(classic, 1, out / "decors/01", 2) == 2
    assert (out / "decors/01/guides/couleurs.txt").read_text().splitlines()[0] == "33 #010203 animée"
    for guide in out.glob("*/*/guides/*.png"):
        (guide.parent.parent / guide.name).write_bytes(guide.read_bytes())
    images, problems = load_drawings(out)
    assert not problems
    assert {(a.name, a.palette) for a in images} == {(object_name(0, 5, 0), 64), (object_name(10, 1, 0), 34), *((stage_name(s, p), 17) for s in range(3) for p in (1, 2))}
    with pytest.raises(ValueError):
        write_stage_templates(classic, 1, out / "decors/01", 5)


def test_order_of_fighters_is_the_game_s():
    from asset_extractor.export import slug
    from gamedata.tables import CHARACTERS
    assert FIGHTERS == tuple(map(slug, CHARACTERS))


FORM = {"nom": "Essai", "personnage": "gohan", "attaque": 10, "defense": 5, "trames_a_tenir": 30, "ki_par_seconde": 5, "ki_minimum": 80,
        "originaux": {"cheveux": 3, "peau": 2, "teintes": {"4": "#0000ff"}, "sommet": [1, 2, 3]}, "dessins": {"#ff0000": ["#0000ff", 5]}}


def form_folder(root, name, **changes):
    folder = root / name
    folder.mkdir(parents=True)
    (folder / "forme.json").write_text(json.dumps({k: v for k, v in (FORM | changes).items() if v != "absent"}))
    return folder


def test_a_form_and_its_drawings_go_into_the_pack(tmp_path):
    folder = form_folder(tmp_path, "essai")
    (folder / "004.png").write_bytes(write_png(picture((RED, BLUE))))
    (folder / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {"004": [1, 1]}}))
    mods, images, problems = load_forms(tmp_path, tmp_path / "hd")
    assert not problems and [a.name for a in images] == [formed_name(fighter_name(2, 4))]
    data = build(images, [m.form for m in mods])
    assert data.startswith(MAGIC + struct.pack("<II", 1, 1))
    assert struct.unpack_from("<BBBxHHHBB", data, 16) == (2, 10, 5, 30, 12, 80, 3, 2)
    assert data[28:52] == b"\4\0\0\xff".ljust(20, b"\0") + b"\1\2\3\0" and struct.unpack_from("<I", data, 52)[0] == images[0].name


@pytest.mark.parametrize("changes, text", [({"personnage": "krilin"}, "personnage inconnu"), ({"attaque": 101}, "de 0 à 100"), ({"attaque": True}, "de 0 à 100"),
                                           ({"ki_minimum": 0}, "de 1 à 999"), ({"originaux": {"cheveux": 3}}, "une à 5 teintes"), ({"dessins": {"bleu": ["#ffffff", 1]}}, "couleur mal notée"),
                                           ({"dessins": {"#ffffff": ["#ffffff", 16]}}, "de 1 à 15"),
                                           ({"vitesse": 2}, "inconnu : vitesse"), ({"defense": "absent"}, "absent : defense")])
def test_bad_forms_are_named(tmp_path, changes, text):
    form_folder(tmp_path, "essai", **changes)
    mods, _, problems = load_forms(tmp_path, tmp_path / "hd")
    assert not mods and len(problems) == 1 and text in problems[0].text


def test_only_the_hair_changes_color(tmp_path):
    """Le plus grand ensemble, et ce qu'il entoure ; la même couleur ailleurs ne change pas. Un dessin fait pour la transformation passe avant."""
    drawing, other = picture((RED, RED, NONE, NONE), (RED, BLUE, NONE, NONE), (NONE, NONE, NONE, RED)), (0, 255, 0, 255)
    assert recolor(drawing, {RED[:3]: (other[:3], 5)}).pixels == picture((other, other, NONE, NONE), (other, BLUE, NONE, NONE), (NONE, NONE, NONE, RED)).pixels
    assert recolor(drawing, {other[:3]: (RED[:3], 5)}).pixels == drawing.pixels
    own = tmp_path / "hd/combattants/gohan"
    own.mkdir(parents=True)
    for name in ("003", "004"):
        (own / f"{name}.png").write_bytes(write_png(drawing))
    notes = json.dumps({"echelle": 4, "ancres": {"003": [1, 1], "004": [1, 1]}})
    (own / "dessins.json").write_text(notes)
    folder = form_folder(tmp_path / "mods", "essai", dessins={"#" + bytes(RED[:3]).hex(): ["#00ff00", 5]})
    (folder / "004.png").write_bytes(write_png(picture((BLUE,))))
    (folder / "dessins.json").write_text(notes)
    _, images, problems = load_forms(tmp_path / "mods", tmp_path / "hd")
    assert not problems and {a.name & 0xFF: a.colors for a in images} == {3: [(0, 255, 0, 5), (*BLUE[:3], 0), (*RED[:3], 0)], 4: [(*BLUE[:3], 0)]}


def test_long_hair_cut_by_an_arm():
    """Une longue mèche séparée de la tête change de couleur, avec la pointe voisine ; un petit point de la même couleur, loin d'elle, non."""
    def draw(hair):
        rows = [[NONE] * 60 for _ in range(200)]
        for x0, y0, x1, y1, color in ((20, 0, 50, 30, hair), (0, 120, 20, 140, hair), (24, 120, 26, 124, hair), (50, 190, 52, 192, RED)):
            for y in range(y0, y1):
                rows[y][x0:x1] = [color] * (x1 - x0)
        return picture(*rows)
    assert recolor(draw(RED), {RED[:3]: (BLUE[:3], 5)}).pixels == draw(BLUE).pixels


def test_aura_changes_with_the_hair():
    """L'aura et sa lueur changent ; la même lueur, petit reflet sur la peau, non ; sans aura, rien de plus que les cheveux."""
    glow, light, skin, new = (255, 226, 86, 255), (255, 240, 220, 255), (200, 150, 100, 255), (1, 2, 3, 255)
    def draw(glow, light):
        rows = [[glow] * 3 + [light] * 94 + [glow] * 3 for _ in range(200)]
        for y in range(60, 150):
            rows[y][30:70] = [skin] * 40
        rows[100][50] = (255, 240, 220, 255)
        return picture(*rows)
    aura = {glow[:3]: (new[:3], 3), light[:3]: (BLUE[:3], 1)}
    assert recolor(draw(glow, light), {RED[:3]: (new[:3], 5)}, aura).pixels == draw(new, BLUE).pixels
    plain = picture((light, skin, RED))
    assert recolor(plain, {RED[:3]: (new[:3], 5)}, aura).pixels == picture((light, skin, new)).pixels


def test_dissolution_interlaces_two_copies():
    """À partir d'un carré rouge de 8 sur 8 : damier de deux copies décalées, place de l'ombre, points retirés, étirement."""
    square = picture(*[[RED] * 8] * 8)
    def points(shown, anchor):
        return {(i % shown.width - anchor[0], i // shown.width - anchor[1]) for i in range(shown.width * shown.height) if shown.pixels[4 * i + 3]}
    inside = {(x, y) for x in range(-4, 4) for y in range(-8, 0)}
    assert points(*dissolve(square, (4, 8), Dissolution("000", [(0, 0, 100, 100)], 100), 2)) == inside
    both = points(*dissolve(square, (4, 8), Dissolution("000", [(0, 0, 100, 100), (0, 4, 100, 100)], 100), 2))
    assert both == {(x, y) for x, y in inside if (x // 2 + y // 2) % 2 == 0} | {(x, y + 4) for x, y in inside if (x // 2 + y // 2) % 2 == 1}
    assert len(points(*dissolve(square, (4, 8), Dissolution("000", [(0, 0, 100, 100)], 50), 1))) == 32
    assert points(*dissolve(square, (4, 8), Dissolution("000", [(0, 0, 200, 50)], 100), 2)) == {(x, y) for x in range(-8, 8) for y in range(-4, 0)}
    shown, anchor = dissolve(square, (4, 8), Dissolution("000", [(0, 0, 100, 100)], 100), 2, [-30, -2, 40, 9])
    assert anchor[0] == 30 and shown.width == 70 and shown.height - anchor[1] == 9


def test_dissolutions_follow_their_drawing(tmp_path):
    goku = tmp_path / "goku"
    goku.mkdir()
    effect = {"dessin": "045", "copies": [[0, -4, 100, 100], [0, 8, 100, 100]]}
    notes = {"echelle": 4, "ancres": {"045": [4, 8], "044": [0, 0]}, "ombres": {"043": [-6, -2, 6, 2]},
             "dissolutions": {"043": {**effect, "points": 57}, "044": effect, "039": {**effect, "dessin": "040"}}}
    (goku / "045.png").write_bytes(write_png(picture(*[[RED] * 8] * 8)))
    def load():
        (goku / "dessins.json").write_text(json.dumps(notes))
        images, problems = load_fighters(tmp_path)
        return {a.name & 0xFF: a for a in images}, problems
    images, problems = load()
    assert not problems and set(images) == {43, 44, 45} and len(images[43].colors) == 2 and len(images[44].colors) == 1      # 039 attend le dessin 040
    (goku / "044.png").write_bytes(write_png(picture((BLUE,))))
    assert load()[0][44].colors == [(*BLUE[:3], 0)]                                       # un vrai dessin passe devant
    for bad in ({"dessin": "045"}, {**effect, "points": 0}, {**effect, "copies": [[0, 0, 0, 100]]}, {**effect, "copies": [[0, 0, 100]]}, {**effect, "autre": 1}):
        notes["dissolutions"] = {"043": bad}
        assert "dissolution mal notée" in load()[1][0].text


def test_objects_already_in_the_drawings(tmp_path):
    goku = tmp_path / "goku"
    goku.mkdir()
    (goku / "003.png").write_bytes(write_png(picture((RED,))))
    def load(value):
        (goku / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {"003": [0, 0]}, "objets_inclus": value}))
        return load_fighters(tmp_path)
    images, problems = load([7, 5])
    assert not problems and [a.name for a in images] == [fighter_name(0, 3), 0x40000005, 0x40000007] and build(images)
    for bad in (5, ["5"], [256]):
        assert "objets_inclus" in load(bad)[1][0].text


def test_one_form_for_each_fighter(tmp_path):
    form_folder(tmp_path, "a")
    form_folder(tmp_path, "b")
    mods, _, problems = load_forms(tmp_path, tmp_path / "hd")
    assert len(mods) == 1 and "déjà une transformation" in problems[0].text


def test_form_templates_start_from_the_drawings(tmp_path):
    """La base est le dessin lui-même, sans un point de l'original, dans un cadre plus grand ; son ancre et celle du guide sont la même."""
    classic, own, out = tmp_path / "classic/combattants/goku", tmp_path / "hd/combattants/goku", tmp_path / "out"
    (classic / "images").mkdir(parents=True)
    own.mkdir(parents=True)
    for name in ("003", "004"):
        (classic / f"images/{name}.png").write_bytes(write_png(picture((RED,))))
    (classic / "combattant.json").write_text(json.dumps({"images": [{"numero": n, "fichier": f"{n:03}.png", "ancre": [0, 1]} for n in (3, 4)]}))
    (own / "003.png").write_bytes(write_png(picture((NONE, BLUE), (BLUE, NONE))))
    (own / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {"003": [1, 1]}, "copies": {"005": "003"}, "ombres": {"005": [-1, -1, 1, 1]}}))
    assert write_form_templates(tmp_path / "classic", tmp_path / "hd", "goku", out) == 1
    notes, base = json.loads((out / "dessins.json").read_text()), read_png((out / "bases/003.png").read_bytes())
    x, y = notes["ancres"]["003"]
    assert x == FORM_MARGIN * 4 and notes["copies"] == {"005": "003"} and notes["ombres"] == {"005": [-1, -1, 1, 1]}
    points = {(i % base.width - x, i // base.width - y) for i in range(base.width * base.height) if base.pixels[4 * i + 3]}
    assert points == {(0, -1), (-1, 0)}
