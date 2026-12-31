"""Chargement, empreintes, en-tête, recherche de la ROM locale et comparaison de versions."""
import zlib

import pytest

from rom_analyzer import locate
from rom_analyzer.identify import compare, identify
from snes.header import find_header
from snes.rom import RomError, load_rom, snes_checksum
from synthetic import build, image


def test_copier_header_is_removed(tmp_path):
    data = build({0x8000: "78 80 FE"})
    plain, copied = tmp_path / "a.sfc", tmp_path / "b.smc"
    plain.write_bytes(data)
    copied.write_bytes(bytes(512) + data)
    a, b = load_rom(plain), load_rom(copied)
    assert (a.copier_header, len(b.copier_header)) == (b"", 512)
    assert a.data == b.data == bytes(data)


def test_archives_and_tiny_files_are_rejected(tmp_path):
    archive, tiny = tmp_path / "a.sfc", tmp_path / "b.sfc"
    archive.write_bytes(b"PK\x03\x04" + bytes(0x10000))
    tiny.write_bytes(bytes(100))
    with pytest.raises(RomError, match="ZIP"):
        load_rom(archive)
    with pytest.raises(RomError, match="trop petit"):
        load_rom(tiny)


def test_truncated_image_is_reported(tmp_path):
    path = tmp_path / "a.sfc"
    path.write_bytes(bytes(build({}))[:-1024])
    assert "multiple" in load_rom(path).warnings[0]


def test_checksum_counts_mirrored_part():
    one, two = bytes([1]) * 0x100000, bytes([2]) * 0x100000
    assert snes_checksum(one + one) == (0x200000 * 1) & 0xFFFF
    # 24 Mbit : 16 Mbit + 8 Mbit comptés deux fois
    data = bytes(0x200000 - 1) + b"\x05" + bytes(0x100000 - 1) + b"\x07"
    assert snes_checksum(data) == 5 + 2 * 7
    # 20 Mbit : le dernier morceau de 4 Mbit est compté quatre fois
    assert snes_checksum(bytes(0x200000) + bytes(0x80000 - 1) + b"\x03") == 12
    assert snes_checksum(two) == (0x100000 * 2) & 0xFFFF


def test_header_fields_and_evidence():
    info = identify(image(build({0x8000: "78 80 FE"})))
    h = info["header"]
    assert info["is_sa1"] and h["location"] == "LoROM" and h["checksum_valid"]
    assert (h["title"], h["game_code"], h["coprocessor"]) == ("SYNTHETIC SA-1 TEST", "TEST", "SA-1")
    assert info["known_dump"] is None
    assert len(info["header_candidates"]) == 2 and info["header_candidates"][0]["evidence"]


def test_sa1_needs_two_agreeing_fields():
    assert not find_header(image(build({}, map_mode=0x20))).is_sa1
    assert not find_header(image(build({}, chipset=0x02))).is_sa1


def test_corrupted_byte_breaks_checksum():
    data = build({})
    data[0x12345] ^= 1
    info = identify(image(data))
    assert not info["header"]["checksum_valid"]
    assert info["hashes"]["crc32"] == f"{zlib.crc32(data):08X}"


def test_compare_reports_ranges():
    a = build({})
    b = bytearray(a)
    b[0x100:0x104] = b"abcd"
    b[0x3000] ^= 0xFF
    d = compare(image(a), image(b))
    assert d["ranges"] == [{"start": 0x100, "end": 0x103}, {"start": 0x3000, "end": 0x3000}]
    assert d["different_bytes"] == 5 and not d["identical"]
    assert compare(image(a), image(a))["identical"]


def test_rom_lookup(tmp_path, monkeypatch):
    monkeypatch.setattr(locate, "ROM_DIR", tmp_path)
    monkeypatch.delenv(locate.ENV_VAR, raising=False)
    with pytest.raises(RomError, match="Aucune ROM"):
        locate.find_rom()
    first = tmp_path / "a.sfc"
    first.write_bytes(b"")
    (tmp_path / "README.md").write_text("")
    assert locate.find_rom() == first
    second = tmp_path / "b.smc"
    second.write_bytes(b"")
    with pytest.raises(RomError, match="Plusieurs"):
        locate.find_rom()
    monkeypatch.setenv(locate.ENV_VAR, str(second))
    assert locate.find_rom() == second
    assert locate.find_rom(str(first)) == first
