"""Contrôles des faits de combat, sur des images fabriquées : ils doivent accepter le bon cas et voir l'écart."""
from collections import Counter

import pytest

from gamedata.tables import Move, damage, guarded_damage
from tracing.facts import check_charge, check_damage, check_images, check_movement
from tracing.traces import SNAP_BWRAM, SNAP_IRAM, SNAP_WRAM, Snapshot

P1, P2 = 0x3100, 0x3200


class Tables:
    def attack(self, character, state, phase):
        assert (character, state, phase) == (4, 0x94, 2)
        return Move((0, 0, 0), 26, 4)

    def projectile(self, kind, number):
        return Move((0, 0, 0), 6, 2)

    def technique_cost(self, character, state):
        return 10 if state == 0xAB else 0

    def fighter_image(self, resource):
        return b"image %d" % resource


def image(frame: int, **fields) -> Snapshot:
    """Combat en cours. `p1_60=400` écrit un mot dans la structure du joueur 1, `p1_40b=1` un octet."""
    wram, iram, bwram = bytearray(SNAP_WRAM), bytearray(SNAP_IRAM), bytearray(SNAP_BWRAM)
    wram[0x32], wram[0x37], wram[0x1A02] = 1, 4, 1
    iram[P2 - 0x3000] = 4
    for name, value in fields.items():
        fighter, offset = name.split("_")
        at = {"p1": P1, "p2": P2}[fighter] - 0x3000 + int(offset.rstrip("b")[:2], 16)
        iram[at:at + (1 if offset.endswith("b") and len(offset) == 3 else 2)] = value.to_bytes(
            1 if offset.endswith("b") and len(offset) == 3 else 2, "little")
    return Snapshot(frame, bytes(wram), bytes(iram), bytes(bwram))


def hit(ki_after: int, **more):
    record = {"p1_40b": 0x16, "p1_92b": 0x94, "p1_93b": 2, "p1_6Bb": 13} | more
    return check_damage([image(1, p1_60=300), image(2, p1_60=ki_after, **record)], Tables())


def test_damage_formula():
    assert damage(26, 0, 13) == 13
    assert damage(6, 0, 10) == 0          # jamais négatif
    assert damage(40, 10, 8) == 42


def test_hits_are_predicted():
    assert hit(287) == Counter({"coup": 1})
    assert hit(289, p1_25b=4, p2_6Ab=18) == Counter({"projectile": 1})


def test_throws_use_the_scripted_damage():
    thrown = [image(1, p1_60=300, p1_40b=0x30, p2_40b=0x9D, p1_6Bb=8), image(2, p1_60=274, p1_40b=0x1B, p2_40b=0, p1_6Bb=8)]
    assert check_damage(thrown, Tables()) == Counter({"projection": 1})     # Vegetto : 34 - 8


def test_guarded_hits_and_technique_costs():
    assert [guarded_damage(Move((0, 0, flags), 40, 0)) for flags in (0, 0x20, 0x40)] == [0, 5, 2]
    assert hit(290, p1_40b=0xAB) == Counter({"coût d'une technique": 1})
    assert hit(295, p1_40b=0xAB) == Counter({"écart : coût d'une technique": 1})
    assert hit(299, p1_40b=0x0E) == Counter({"écart : coup gardé": 1})      # ce coup ne coûte rien s'il est gardé


def test_unexplained_loss_is_reported():
    assert hit(290, p1_40b=0x01) == Counter({"écart : perte dans l'état $01": 1})


def test_wrong_damage_is_reported():
    assert hit(286) == Counter({"écart : coup": 1})


def test_knock_out_may_lose_less():
    lost = check_damage([image(1, p1_60=5), image(2, p1_60=0, p1_40b=0x1C, p1_92b=0x94, p1_93b=2)], Tables())
    assert lost == Counter({"coup": 1})


def test_missing_frames_are_skipped():
    assert not check_damage([image(1, p1_60=300), image(3, p1_60=100, p1_40b=0x16)], Tables())


def test_movement():
    fall = [image(1, p1_23=100, p1_7E=0x200, p1_86=0x78), image(2, p1_23=102, p1_7E=0x278, p1_86=0x78)]
    assert check_movement(fall)["y += vitesse, vitesse += gravité"] == 1
    fall[1] = image(2, p1_23=105, p1_7E=0x278, p1_86=0x78)
    assert check_movement(fall)["écart : y"] == 1
    assert check_movement([image(1), image(2, p1_03=9)])["x écran inexpliqué"] == 1


@pytest.mark.parametrize("held, expected", [(0xC000, "recharge avec B + Y"), (0x8000, "écart : recharge sans B + Y")])
def test_charge(held, expected):
    assert check_charge([image(1), image(2, p1_40b=0x0C, p1_EC=held)]) == Counter({expected: 1})


def test_images():
    a, b = image(1, p1_90=5, p2_90=6), image(2, p1_90=5, p2_90=6)
    bwram = bytearray(b.bwram)
    bwram[0xC00:0xC07] = b"image 5"
    assert check_images([a, b._replace(bwram=bytes(bwram))], Tables()) == Counter({"image": 1, "écart : image": 1})
