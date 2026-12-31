"""Formats de la Super Famicom sur des données fabriquées : aucun octet de la ROM."""
import io
import struct
import wave
import zlib

import pytest

from disassembler import spc700
from gamedata import sound
from gamedata.animation import AnimationError, Beam, End, Flags, Frame, Offset, Spawn, Wait, decode
from gamedata.graphics import Piece, compose, pieces_from
from gamedata.objects import spawned
from gamedata.screens import draw_map
from gamedata.text import TextTables
from snes import brr
from snes.graphics import Image, colors, rgb, tile
from verification.roundtrip import assemble, find_asar


@pytest.mark.parametrize("bpp", (2, 4, 8))
def test_tile_planes(bpp):
    """Le pixel (x, y) reçoit une couleur connue ; les octets sont écrits plan par plan, comme sur la console."""
    wanted = [[(x + 3 * y) % (1 << bpp) for x in range(8)] for y in range(8)]
    data = bytearray(8 * bpp)
    for y, row in enumerate(wanted):
        for x, color in enumerate(row):
            for plane in range(bpp):
                data[16 * (plane // 2) + 2 * y + plane % 2] |= (color >> plane & 1) << 7 - x
    assert [list(r) for r in tile(bytes(data), 0, bpp)] == wanted
    assert not any(map(any, tile(bytes(data), 1, bpp)))          # au-delà des données : vide


def test_colors():
    assert colors(b"\x1F\x00\xE0\x03\x00\x7C") == [0x001F, 0x03E0, 0x7C00]
    assert [rgb(c) for c in (0x001F, 0x03E0, 0x7C00, 0x4210)] == [(255, 0, 0), (0, 255, 0), (0, 0, 255), (132, 132, 132)]


def test_image_and_png():
    corner = [bytes((5, 0, 0, 0, 0, 0, 0, 0))] + [bytes(8)] * 7
    image = Image(24, 16)
    image.draw(corner, 4, 2)
    image.draw(corner, 8, 2, 0x10, flip_x=True, flip_y=True)
    image.draw(corner, 23, 15)
    image.draw(corner, -1, 0)                                    # hors de l'image : ignoré
    assert image.bounds() == (4, 2, 24, 16) and Image(8, 8).bounds() is None
    assert (image.rows[2][4], image.rows[9][15], image.rows[15][23]) == (5, 0x15, 5)
    assert sum(map(bool, image.pixels())) == 3
    palette = [0] * 32
    palette[5], palette[0x15] = 0x001F, 0x7C00
    chunks = _chunks(image.crop(4, 2, 12, 8).png(palette))
    assert chunks[b"IHDR"] == struct.pack(">IIBBBBB", 12, 8, 8, 3, 0, 0, 0)
    assert (chunks[b"PLTE"][15:18], chunks[b"PLTE"][63:66]) == (b"\xFF\0\0", b"\0\0\xFF")
    assert (chunks[b"tRNS"][0], chunks[b"tRNS"][16], chunks[b"tRNS"][5]) == (0, 0, 255)
    lines = zlib.decompress(chunks[b"IDAT"])
    assert len(lines) == 8 * 13 and (lines[1], lines[-1]) == (5, 0x15)


def _chunks(png: bytes) -> dict[bytes, bytes]:
    out, at = {}, 8
    while at < len(png):
        size, kind = struct.unpack(">I4s", png[at:at + 8])
        body = png[at + 8:at + 8 + size]
        assert png[at + 8 + size:at + 12 + size] == struct.pack(">I", zlib.crc32(kind + body))
        out[kind], at = body, at + 12 + size
    return out


def test_composed_sprite():
    """Un sprite de 16 × 16 prend ses tuiles dans la même rangée de 16, puis dans la suivante ; le premier est devant."""
    pieces = pieces_from(bytes((0xF8, 0xF0, 0x1F, 0x50, 0x00, 0xF0, 0x05, 0x02, 0x80)))
    assert pieces == [Piece(-8, -16, 0x1F, 16, 0, True, False), Piece(0, -16, 5, 8, 1, False, False)]
    assert pieces_from(bytes(8)) is None                         # liste sans fin
    colors_of = {0x1F: 1, 0x10: 2, 0x2F: 3, 0x20: 4, 0x05: 5}
    tiles = bytearray(32 * 0x30)
    for number, color in colors_of.items():
        for y in range(8):
            for plane in range(4):
                tiles[32 * number + 16 * (plane // 2) + 2 * y + plane % 2] = 0xFF if color >> plane & 1 else 0
    image = compose(pieces, {0: bytes(tiles)}, (8, 16), (24, 24))
    assert [image.rows[y][x] for y in (0, 8) for x in (0, 8)] == [2, 1, 4, 3]
    assert compose(pieces[::-1], {0: bytes(tiles)}, (8, 16), (24, 24)).rows[0][8] == 0x15


def test_tilemap_word():
    """vhopppcc cccccccc : retournements, palette, numéro."""
    data = bytes(32) + b"\x80\x00" + bytes(30)                   # tuile 1 : un seul point, en haut à gauche
    image = draw_map([0x0001, 0x4401, 0x8801, 0x0002], 4, {0: data}, 4)
    assert [(x, y, image.rows[y][x]) for y in range(8) for x in range(32) if image.rows[y][x]] == [
        (0, 0, 0x01), (15, 0, 0x11), (16, 7, 0x21)]


def test_animation_script():
    data = bytes((0x06, 0x46, 0x00, 0xD0, 0xFE, 0xFF, 0x04, 0x00, 0xC0, 0x09, 0xB1, 1, 2, 0x10, 0, 0xF0, 0xFF, 3, 4,
                  0xB0, 0, *range(14), 0xF1, 0x07, 0x00, 0x03, 0xEE, 0xEE, 0x00))
    commands, size = decode(data + b"\xFF")
    assert size == len(data)
    assert commands == [Frame(6, 0x46), Offset(-2, 4), Flags(9), Beam(1, 2, 16, -16, 3, 4), Spawn(0, bytes(range(14))),
                        Wait(0xF1, 7), Frame(3, None), End(True)]
    for wrong in (b"\x81\x00", b"\x05\x01"):                     # commande inconnue, script tronqué
        with pytest.raises(AnimationError):
            decode(wrong)


def test_spawned_object():
    o = spawned(bytes((0x9A, 13, 2, 0x88, 0x46, 0xFF, 0xFF, 0x20, 0, 7, 0, 1, 0, 0xFF)))
    assert (o.kind, o.timer, o.sequence, o.frame, o.base, o.by_player) == (10, 1, 13, 2, 8, True)
    assert (o.x, o.y, o.speed_x, o.speed_y) == (-1, 32, 256, -256)


def test_text_columns():
    assert [TextTables.columns(80, 14), TextTables.columns(0, 9)] == [14, 9]


def test_brr():
    """Filtre 0 : le demi-octet décalé, sur 15 bits puis doublé. Filtre 1 : ajoute 15/16 de la valeur précédente."""
    block = bytes((0x40 | 0x03, 0x17, 0x8F)) + bytes(6)
    assert brr.decode(block)[:4] == [16, 112, -128, -16]
    second = brr.decode(bytes((0x40,)) + b"\x70" * 1 + bytes(7) + bytes((0x45,)) + bytes(8))
    assert second[0] == 112 and second[1:] == [0] * 31
    ramp = brr.decode(bytes((0x47,)) + b"\x70" + bytes(7))
    assert ramp[:3] == [112, 104, 96]
    assert brr.length(bytes((0x00,)) + bytes(8) + block + block) == 18
    with pytest.raises(ValueError):
        brr.length(bytes(9))
    with wave.open(io.BytesIO(brr.wav([1, -2, 3], 8000))) as file:
        assert (file.getframerate(), file.getnchannels()) == (8000, 1)
        assert struct.unpack("<3h", file.readframes(3)) == (1, -2, 3)


def _sound_memory(track: bytes) -> bytes:
    memory = bytearray(0x10000)
    memory[0x2000:0x2000 + len(track)] = track
    memory[sound.SIZES:sound.SIZES + 32] = bytes([1] * 32)
    memory[sound.GATES:sound.GATES + 8] = bytes(range(8))
    memory[sound.VELOCITIES:sound.VELOCITIES + 16] = bytes(range(16))
    return bytes(memory)


def test_music_track():
    """Une durée reste valable jusqu'à la suivante ; son second octet, facultatif, donne la tenue et la force."""
    events = sound.track(_sound_memory(bytes((0x18, 0x7F, 0x80, 0x81, 0x0C, 0xC9, 0x00))), 0x2000)
    assert [(e.kind, e.ticks) for e in events] == [("note", 0x18), ("note", 0x18), ("silence", 0x0C)]


def test_spc700_disassembly():
    assert len(spc700.OPCODES) == 256 and all(1 <= spc700.size(op) <= 3 for op in range(256))
    memory = bytearray(0x10000)
    # mov a,#$05 ; mov $10,a ; dbnz $10,-3 ; bbs1 $20,+1 ; nop ; call $0510 ; ret … $0510 : mov $12,#$34 ; ret
    memory[0x500:0x50F] = bytes.fromhex("E805 C410 6E10FD 232001 00 3F1005 6F")
    memory[0x510:0x514] = bytes.fromhex("8F3412 6F")
    code = spc700.trace(memory, [0x500], 0x500, 0x514)
    assert sorted(code) == [0x500, 0x502, 0x504, 0x507, 0x50A, 0x50B, 0x50E, 0x510, 0x513]
    source = spc700.listing(memory, code, 0x500, 0x514, {0x500: "start"})
    assert "mov $12,#$34" in source and "call spc_0510" in source
    if find_asar() is None:
        pytest.skip("asar absent (scripts/bootstrap_tools.sh)")
    assert assemble("norom\n" + source, 0x14) == bytes(memory[0x500:0x514])
