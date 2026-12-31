"""Ébauches de C : petits programmes écrits pour le test, sans ROM."""
import pytest

from decompiler.__main__ import draft
from decompiler.lift import Callee, Unsupported

AT = 0x0F9000
SOUND = 0x0D8000


def lift(code: str, **places) -> str:
    rom = bytearray(0x10 * 0x8000)
    program = bytes.fromhex(code)
    rom[0x0F * 0x8000 + 0x1000:0x0F * 0x8000 + 0x1000 + len(program)] = program
    callees = {SOUND: Callee("fighter_sound", ("x", "a8"))} | places.pop("callees", {})
    return draft(bytes(rom), AT, "test", callees=callees, **places)


def lines(text: str) -> list[str]:
    return [line.strip() for line in text.split("\n")[2:-1]]


def test_store_and_field_names():
    # lda #$05 / sta $44,x / plp / rtl
    assert lines(lift("A9 05 95 44 28 6B")) == ["hd_w8(m, fighter + FT_STATE_TIME, 5);"]


def test_condition_and_call():
    # lda $44,x / cmp #$10 / bne +6 / lda #$0C / jsl $0D8000 / plp / rtl
    assert lines(lift("B5 44 C9 10 D0 06 A9 0C 22 00 80 0D 28 6B")) == [
        "if (hd_r8(m, fighter + FT_STATE_TIME) == 0x10)", "fighter_sound(m, fighter, 0x0C);"]


def test_speed_follows_facing():
    # lda $12,x / and #$40 / beq + / rep #$20 / lda #$FD00 / bra ++ / + rep #$20 / lda #$0300 / ++ sta $7C,x / sep #$20 / plp / rtl
    assert lines(lift("B5 12 29 40 F0 07 C2 20 A9 00 FD 80 05 C2 20 A9 00 03 95 7C E2 20 28 6B")) == ["fighter_forward(m, fighter, 0x300);"]


def test_sixteen_bit_index_wraps():
    """`lda $44,x / sec / sbc #2 / asl` sur 16 bits perd le bit 16 : l'indice doit être ramené sur 16 bits en C."""
    # rep #$20 / lda $44,x / and #$00FF / sec / sbc #$0002 / asl a / phx / tax / lda.l $0FA000,x / plx / sta $F0,x / sep #$20 / plp / rtl
    text = lift("C2 20 B5 44 29 FF 00 38 E9 02 00 0A DA AA BF 00 A0 0F FA 95 F0 E2 20 28 6B")
    assert "(uint16_t)" in text and "0x0FA000u" in text


@pytest.mark.parametrize("code", ["D6 44 D0 FC 28 6B", "48 28 6B"], ids=["boucle", "pile"])
def test_what_it_cannot_follow_is_refused(code):
    with pytest.raises(Unsupported):
        lift(code)


def test_jump_to_a_common_end_is_a_return():
    # lda #$05 / sta $44,x / jmp $A000, où toutes les routines de la famille finissent
    assert lines(lift("A9 05 95 44 4C 00 A0", ends=(0x0FA000,))) == ["hd_w8(m, fighter + FT_STATE_TIME, 5);"]


def test_shared_tail_becomes_a_call():
    # lda #$05 / sta $44,x / jmp $A000, une fin écrite une seule fois pour plusieurs routines
    text = lift("A9 05 95 44 4C 00 A0", callees={0x0FA000: Callee("state_finish", ("x",))}, tails=(0x0FA000,))
    assert lines(text) == ["hd_w8(m, fighter + FT_STATE_TIME, 5);", "state_finish(m, fighter);"]
