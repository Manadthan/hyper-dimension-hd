"""Traceur à deux processeurs, sur de petits programmes fabriqués."""
from disassembler.annotations import Annotations
from disassembler.tracer import DEDUCED, HYPOTHESIS, TRACED
from snes.bus import MAIN, SA1
from synthetic import trace

NATIVE = "78 18 FB "                 # SEI / CLC / XCE : M = X = 1, D = DBR = 0
LOOP = "80 FE"                       # BRA sur soi-même


def test_sa1_reset_vector_16_and_8_bits():
    wide = trace({0x8000: NATIVE + "C2 10 A2 00 90 8E 03 22" + LOOP, 0x9000: LOOP})
    split = trace({0x8000: NATIVE + "A9 00 8D 03 22 A9 90 8D 04 22" + LOOP, 0x9000: LOOP})
    for a in (wide, split):
        (v,) = a.dynamic_vectors
        assert (v.cpu, v.name, v.address) == (SA1, "RESET", 0x9000)
        assert set(a.tracers[SA1].sizes) == {0x9000}


def test_unknown_vector_value_is_not_guessed():
    a = trace({0x8000: NATIVE + "C2 10 A6 10 8E 03 22" + LOOP})  # LDX $10 : valeur inconnue
    assert a.dynamic_vectors == [] and not a.tracers[SA1].sizes


def test_widths_follow_calls_and_saved_flags():
    a = trace({
        0x8000: NATIVE + "20 00 81 A9 34 12 08 E2 20 A9 56 28 A9 78 9A" + LOOP,
        0x8100: "C2 20 60",                                       # la routine rend A en 16 bits
    })
    t = a.tracers[MAIN]
    assert t.sizes[0x8006] == {3} and t.sizes[0x800C] == {2} and t.sizes[0x800F] == {3}
    assert not t.width_conflicts() and not t.unresolved


def test_native_interrupt_with_unknown_width_stops():
    code = {0x8000: NATIVE + LOOP, 0x9000: "A2 00 00 40"}
    t = trace(code, vectors={0xFFEA: 0x9000}).tracers[MAIN]
    assert any("largeur" in reason for _, reason in t.unresolved)
    known = Annotations(entries=[{"cpu": MAIN, "address": 0x9000, "e": 0, "m": 1, "x": 0, "why": "test"}])
    t = trace(code, vectors={0xFFEA: 0x9000}, annotations=known).tracers[MAIN]
    assert not t.unresolved and t.sizes[0x9000] == {3} and t.confidence[0x9000] == DEDUCED


def test_unreachable_emulation_vectors_are_skipped():
    a = trace({0x8000: NATIVE + LOOP, 0x9000: "40"}, vectors={0xFFFA: 0x9000})
    assert "NMI (emulation)" in a.skipped_vectors and 0x9000 not in a.tracers[MAIN].sizes
    a = trace({0x8000: "58" + LOOP, 0x9000: "40"}, vectors={0xFFFA: 0x9000})  # CLI en émulation
    assert 0x9000 in a.tracers[MAIN].sizes


DISPATCH = NATIVE + "C2 30 A6 10 BF 20 80 00 85 64 6C 64 00"  # LDA $008020,X / STA $64 / JMP ($0064)


def test_rom_table_with_proven_end():
    a = trace({0x8000: DISPATCH, 0x8020: "28 80 00 00 28 80 2A 80", 0x8028: LOOP + LOOP}, last_level=DEDUCED)
    table = a.tracers[MAIN].tables[0x8020]
    assert table["exact"] and table["entries"] == [0x8028, None, 0x8028, 0x802A]
    assert a.tracers[MAIN].confidence[0x802A] == DEDUCED


def test_rom_table_with_uncertain_end_stays_hypothetical():
    code = {0x8000: DISPATCH, 0x8020: "00 90 02 90 34 12", 0x9000: LOOP + LOOP}
    t = trace(code, last_level=DEDUCED).tracers[MAIN]
    assert not t.tables[0x8020]["exact"] and 0x9000 not in t.sizes
    t = trace(code).tracers[MAIN]
    assert t.confidence[0x9000] == HYPOTHESIS and t.tables[0x8020]["entries"] == [0x9000, 0x9002]


def test_long_pointer_table():
    a = trace({0x8000: NATIVE + "C2 30 A6 10 BF 20 80 00 85 64 E2 20 BF 22 80 00 85 66 DC 64 00",
               0x8020: "26 80 00 00 80 01", 0x8026: LOOP, 0x018000: LOOP})
    t = a.tracers[MAIN]
    assert t.tables[0x8020]["entries"] == [0x008026, 0x018000] and t.tables[0x8020]["width"] == 3
    assert 0x018000 in t.sizes


def test_pointer_written_by_other_cpu():
    """Le S-CPU écrit un pointeur en I-RAM $3040 ; le SA-1 saute à travers."""
    a = trace({0x8000: NATIVE + "C2 10 A2 00 91 8E 40 30 A2 00 90 8E 03 22" + LOOP,
               0x9000: "6C 40 30", 0x9100: LOOP})
    assert a.tracers[SA1].confidence[0x9100] == DEDUCED


def test_local_pointer_does_not_mix_dispatches():
    """Deux aiguillages passent par la même case $64 : leurs cibles restent séparées."""
    one = "A6 10 BF {t} 80 00 85 64 6C 64 00"
    a = trace({0x8000: NATIVE + "C2 30 A5 12 F0 0D " + one.format(t="40") + " EA EA" + one.format(t="50"),
               0x8040: "42 80", 0x8042: LOOP, 0x8050: "52 80", 0x8052: LOOP})
    targets = {frozenset(d.targets) for d in a.tracers[MAIN].dispatches.values()}
    assert targets == {frozenset({0x8042}), frozenset({0x8052})}


def test_push_address_then_return_is_a_jump():
    t = trace({0x8000: NATIVE + "F4 FF 8F 60", 0x9000: LOOP}).tracers[MAIN]
    assert t.confidence[0x9000] == TRACED and not t.unresolved


def test_inline_switch_needs_annotation():
    code = {0x8000: NATIVE + "C2 10 A5 10 22 00 81 00 0F 80 11 80", 0x800F: LOOP + LOOP,
            0x8100: "7A 84 64 7A 84 66 5A C2 20 29 FF 00 0A A8 C8 B7 64 3A 48 E2 20 6B"}
    ann = Annotations(switches=[{"cpu": MAIN, "address": 0x8100, "why": "test"}])
    t = trace(code, annotations=ann).tracers[MAIN]
    assert t.tables[0x800B]["entries"] == [0x800F, 0x8011]
    assert {0x800F, 0x8011} <= set(t.sizes) and not t.overlaps()


def test_code_outside_rom_is_reported():
    t = trace({0x8000: NATIVE + "22 00 00 7E" + LOOP}).tracers[MAIN]
    assert any("hors ROM (wram)" in reason for _, reason in t.unresolved)
