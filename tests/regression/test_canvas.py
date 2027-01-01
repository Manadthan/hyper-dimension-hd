"""Mode HD sur la vraie ROM : rend l'image Classic quand on ne lui demande rien de plus, et montre un dessin à sa place (programme engine_check, fixé par ctest)."""
import json
import os

import pytest
from local_rom import PATH, TRACE_REASON

from sprite_converter.art import load_fighters
from sprite_converter.pack import build
from sprite_converter.png import Picture, write_png
from verification import canvas, engine

pytestmark = [pytest.mark.skipif("ENGINE_CHECK" not in os.environ, reason="lancer par ctest (programme engine_check requis)"),
              pytest.mark.skipif(TRACE_REASON is not None, reason=TRACE_REASON or "")]


@pytest.fixture(scope="module")
def results():
    return canvas.compare_all()


def test_plain_hd_is_the_classic_picture(results):
    """Combattants, objets et décors passent par le chemin des dessins HD : place, retournement, ordre, couleurs, mélanges."""
    assert {name: bad for name, r in results.items() if (bad := [p.number for p in r if p.wrong])} == {}
    assert sum(len(r) for r in results.values()) > 11_000


def test_wide_picture_keeps_the_classic_one_in_its_middle(results):
    """En 16/9, tant que le décor n'a pas glissé, les 256 points du milieu sont ceux du mode Classic."""
    assert {name: bad for name, r in results.items() if (bad := [p.number for p in r if p.middle > 0])} == {}
    assert sum(p.middle == 0 and p.mode == 1 for r in results.values() for p in r) > 2_500


def test_fighters_really_come_from_the_pack(results):
    assert all(sum(p.images for p in r) > 400 for name, r in results.items() if name.startswith(("sol", "vol", "techniques", "continuer")))
    assert sum(p.images for r in results.values() for p in r) > 9_000


def test_objects_and_stages_really_come_from_the_pack(results):
    assert sum(p.objects for r in results.values() for p in r) > 1_000
    assert sum(p.lines for r in results.values() for p in r) > 800_000


def test_bigger_drawings_cover_the_same_points(tmp_path):
    """Les mêmes images, dessinées à l'échelle 4 puis 3."""
    for scale in (4, 3):
        pack = tmp_path / f"{scale}.hdpack"
        pack.write_bytes(canvas.witness(scale))
        seen = canvas.compare("techniques_0_5", 70, pack)
        assert sum(p.images for p in seen) > 100 and not any(p.wrong for p in seen)


def squares(folder, size, color):
    """Paquet où chaque image de Goku et de Gohan est un carré posé sur l'ancre."""
    for fighter in ("goku", "gohan"):
        (folder / fighter).mkdir(parents=True)
        for n in range(200):
            (folder / fighter / f"{n:03}.png").write_bytes(write_png(Picture(size, size, bytes(color) * size * size)))
        (folder / fighter / "dessins.json").write_text(json.dumps({"echelle": 4, "ancres": {f"{n:03}": [size // 2, size] for n in range(200)}}))
    images, problems = load_fighters(folder)
    assert len(images) == 400 and not problems
    pack = folder / "carres.hdpack"
    pack.write_bytes(build(images))
    return pack


def test_a_drawing_reaches_the_screen(tmp_path):
    """Du PNG à l'écran. Seuls deux carrés changent entre un paquet vert et un paquet rouge : ils sont à la place des combattants, à la bonne taille, et gardent
    leur teinte dans un décor de nuit, où le jeu change ses couleurs."""
    size, seen, folder = 40, [], engine.trace("sol_0_3")
    for name, color in (("vert", (20, 220, 60, 255)), ("rouge", (220, 30, 30, 255))):
        pack = squares(tmp_path / name, size, color)
        engine._call("canvas", PATH, folder / "play.txt", 3000, 3000, pack, tmp_path)
        picture = (tmp_path / "hd_3000.bin").read_bytes()
        seen.append([picture[i:i + 3] for i in range(0, len(picture), 4)])      # bleu, vert, rouge
    places = [i for i, (a, b) in enumerate(zip(*seen)) if a != b]
    rows, columns = sorted({i // canvas.WIDTH for i in places}), sorted({i % canvas.WIDTH for i in places})
    assert len(places) == 2 * size * size and len(columns) == 2 * size
    assert len(rows) == size and rows[-1] - rows[0] == size - 1                # tous deux au sol
    for i in places:
        (_, green, red), (_, other_green, other_red) = seen[0][i], seen[1][i]
        assert green > red and other_red > other_green


def test_a_drawing_fades_with_the_game(tmp_path):
    """Au noir complet, un dessin clair est noir aussi ; deux images plus tard, il ne l'est plus, mais reste plus sombre que le décor ne le sera."""
    pack, folder = squares(tmp_path / "clair", 40, (255, 230, 120, 255)), engine.trace("sol_0_3")
    brightest = []
    for number in (2466, 2470):
        engine._call("canvas", PATH, folder / "play.txt", number, number, pack, tmp_path)
        brightest.append(max(v for i, v in enumerate((tmp_path / f"hd_{number}.bin").read_bytes()) if i % 4 < 3))
    assert brightest[0] == 0 and 0 < brightest[1] < 128


def test_a_damaged_pack_is_refused(tmp_path):
    good = canvas.witness()
    for number, bad in enumerate((b"", good[:200], good[:-9000], b"X" + good[1:], good[:12 + 4] + b"\0" + good[12 + 5:])):
        path = tmp_path / f"{number}.hdpack"
        path.write_bytes(bad)
        with pytest.raises(engine.EngineError, match="paquet"):
            canvas.compare("sol_0_3", 4200, path)
