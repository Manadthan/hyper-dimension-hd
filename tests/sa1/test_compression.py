"""Formats de compression des commandes 7, 11 et 13 du SA-1, sur des flux écrits à la main."""
import pytest

from snes.compression import CompressionError, decode_lz16, decode_lzss, decode_rle16


def flux(size: int, *parts) -> bytes:
    return size.to_bytes(2, "little") + b"".join(bytes(p) for p in parts)


def test_lzss_literals_copy_and_zero_fill():
    # Bits lus du poids faible au poids fort : 1 = octet brut, 0 = copie (longueur - 3, distance sur 12 bits).
    data = flux(11, [0b0000_0111], b"ABC", [0x31, 0x00], [0x51 | 0x80, 0x00])
    # copie de 4 octets à la distance 3, puis de 4 octets à la distance 13 : hors du début, donc des zéros.
    assert decode_lzss(data) == (b"ABC" + b"ABCA" + b"\0\0\0\0", len(data))


def test_lzss_overlapping_copy_and_size_limit():
    assert decode_lzss(flux(6, [0b01], b"Z", [0x1F, 0x00]))[0] == b"ZZZZZZ"


def test_rle16():
    data = flux(10, [0x01], b"abcd", [0x82], b"xy")
    assert decode_rle16(data) == (b"abcd" + b"xy" * 3, len(data))


def test_lz16_literal_run_and_copy():
    data = flux(16, [0x01], b"abcd", [0x41], b"xy", [0x83, 0x03, 0xEE])
    # copie de 4 mots, 4 mots en arrière ; l'octet qui suit la longueur est ignoré par la routine.
    assert decode_lz16(data) == (b"abcdxyxy" * 2, len(data))


def test_lz16_overlapping_copy():
    assert decode_lz16(flux(8, [0x00], b"ab", [0x80, 0x02, 0x00]))[0] == b"abababab"


@pytest.mark.parametrize("decode, data", [
    (decode_lzss, b"\x04"), (decode_lzss, flux(4, [1], b"A")), (decode_rle16, flux(4, [0x00], b"ab")),
    (decode_lz16, flux(4, [0x00], b"a")), (decode_lz16, flux(4, [0x81, 0x00, 0x00])),
])
def test_bad_streams_are_refused(decode, data):
    with pytest.raises(CompressionError):
        decode(data)
