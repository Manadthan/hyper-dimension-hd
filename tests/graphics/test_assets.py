"""Contenu extrait de la ROM locale : tout se lit, rien ne manque, et les proportions sont celles du jeu."""
import json
import struct
import subprocess
import sys

import pytest
from local_rom import PATH, REASON, ROM

from animation_editor import write_viewer
from gamedata import sound
from gamedata.animation import SIZES, Beam, Frame, OpponentImages, Spawn, Voice, Wait, decode
from gamedata.graphics import BOX_ROLES
from gamedata.objects import COMMON, ObjectTables, spawned
from gamedata.sound import SoundTables
from gamedata.tables import CHARACTERS
from gamedata.text import MESSAGE_COUNT, TextTables
from rom_analyzer.locate import REPO
from verification.roundtrip import assemble, find_asar

pytestmark = pytest.mark.skipif(REASON is not None, reason=REASON or "")
IMAGES = [194, 212, 197, 262, 208, 192, 217, 196, 189, 298]      # images définies par personnage
NO_DRAWING = {(3, 7), (6, 21), *((8, s) for s in range(15, 20)), *((9, s) for s in (23, 24, 25))}   # objets sans sprite


@pytest.fixture(scope="module")
def out(tmp_path_factory):
    folder = tmp_path_factory.mktemp("assets")
    done = subprocess.run([sys.executable, "-m", "asset_extractor", "--rom", PATH, "--out", folder], capture_output=True,
                          text=True, env={"PYTHONPATH": str(REPO / "tools"), "PATH": "/usr/bin:/bin"})
    assert done.returncode == 0, done.stderr
    return folder


@pytest.fixture(scope="module")
def tables():
    return ObjectTables(ROM)


def _size(path) -> tuple[int, int]:
    return struct.unpack(">II", path.read_bytes()[16:24])


def test_everything_is_extracted(out):
    index = json.loads((out / "index.json").read_text(encoding="utf-8"))
    assert index["totaux"] == {
        "images": 1954, "animations": 2560, "images_objets": 705, "decors": 18, "planches": 21, "plans": 21, "palettes": 400,
        "messages": 122, "echantillons": 44, "voix": 46, "effets": 111, "musiques": 20}
    for folder in out.glob("combattants/*"):
        data = json.loads((folder / "combattant.json").read_text(encoding="utf-8"))
        assert len(data["images"]) == IMAGES[data["numero"]]
        for image in data["images"]:
            if "fichier" in image:
                assert _size(folder / "images" / image["fichier"]) == tuple(image["taille"])
    assert all(_size(p) == (72, 88) for p in out.glob("combattants/*/portrait_*.png"))
    assert len(list(out.glob("combattants/*/portrait_*.png"))) == 20


def test_viewer_uses_the_extracted_files(out):
    page = write_viewer(out)
    text = page.read_text(encoding="utf-8")
    assert "http" not in text                                    # aucune connexion
    assert "http" not in (out / "apercu_hd.html").read_text(encoding="utf-8")
    names = {p.stem for p in (out / "visionneuse").glob("*.js")}
    assert names == {"objets", "decors", "ecrans", "textes", "echantillons", "voix", "hd"} | {p.name for p in out.glob("combattants/*")}


def test_every_animation_uses_existing_data(tables):
    for character, count in enumerate(IMAGES):
        for state in range(256):
            for command in tables.animation(character, state):
                match command:
                    case Frame(_, image) | Wait(_, image):
                        assert image is None or image < count, (character, state, image)
                    case Spawn(_, data):
                        o = spawned(data)
                        assert o.kind <= COMMON and o.frame < len(tables.sequences(o.kind)[o.sequence]), (character, state, o)
                    case Voice(_, number):
                        assert number < sound.VOICE_COUNT
                    case Beam(kind=kind):
                        assert kind < COMMON + 1
                    case OpponentImages(lists):
                        assert len(lists) == len(CHARACTERS)


def test_throws_impose_existing_images(tables):
    throws = {}
    for character in range(len(CHARACTERS)):
        for state in range(256):
            script = tables.animation(character, state)
            end = decode(tables.bytes(tables.animation_address(character, state), 0x400))[1]
            assert sum(SIZES[type(c)] for c in script) == end
            if images := tables.opponent_images(character, state):
                throws[character, state] = images
                for victim, numbers in enumerate(images):
                    assert len(numbers) == sum(isinstance(c, Frame) for c in script)
                    assert all(n is None or n < IMAGES[victim] for n in numbers), (character, state, victim)
    assert len(throws) == 23
    # Piccolo contre Goku, état $D9 : images relevées dans l'émulateur en forçant cet état.
    assert throws[5, 0xD9][0][:12] == [26, 59] * 6


def test_boxes_follow_the_drawings(tables, out):
    """Les rectangles sont relatifs à l'ancre, jamais à la taille du fichier : un dessin HD pourra les garder."""
    inside = total = 0
    for folder in out.glob("combattants/*"):
        for image in json.loads((folder / "combattant.json").read_text(encoding="utf-8"))["images"]:
            for role, left, top, right, bottom in image["rectangles"]:
                assert role in BOX_ROLES
                if left == top == right == bottom:               # rectangle réduit à un point : présent mais sans effet
                    assert left in (0, -1)
                    continue
                assert left < right and top < bottom
                if role == "touchable" and "taille" in image:
                    (x, y), (width, height) = image["ancre"], image["taille"]
                    total += 1
                    inside += left < width - x and right > -x and top < height - y and bottom > -y
    assert total > 2000 and inside / total > 0.99


def test_objects_have_a_drawing(tables):
    for kind in range(COMMON + 1):
        for sequence, addresses in enumerate(tables.sequences(kind)):
            pieces = [tables.pieces(a) for a in addresses]
            assert None not in pieces
            assert any(pieces) != ((kind, sequence) in NO_DRAWING), (kind, sequence)
            size = sum(len(data) // 32 for data in tables.tiles(kind, sequence).values())
            assert size or (kind, sequence) in NO_DRAWING


def test_messages():
    t = TextTables(ROM)
    for number in range(MESSAGE_COUNT):
        message = t.message(number)
        assert message.pages and all(0 <= g < len(t.font) // 16 for page in message.pages for g in page)
    assert {t.quote(a, b) for a in range(10) for b in range(10)} <= set(range(78, 112))


def test_sound_driver_reassembles():
    memory = SoundTables(ROM).memory()
    source, count = sound.driver_source(memory)
    assert count == 1945
    if find_asar() is None:
        pytest.skip("asar absent (scripts/bootstrap_tools.sh)")
    size = sound.DRIVER_END - sound.DRIVER_START
    assert assemble("norom\n" + source, size) == bytes(memory[sound.DRIVER_START:sound.DRIVER_END])


def test_music_and_effects_are_complete():
    t = SoundTables(ROM)
    for number in range(1, sound.SONG_COUNT):
        memory = t.memory(number)
        song = sound.song(memory)
        blocks = t.block(t.song_block(number))
        assert song.order and song.patterns
        assert all(any(at <= a < at + len(data) for at, data in blocks) for a in song.tracks), number
    for number in range(1, 112):
        assert sound.effect(memory, number), number
    assert all(len(t.voice(n)) % 9 == 0 for n in range(sound.VOICE_COUNT))
