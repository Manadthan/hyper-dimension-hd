"""Confronte aux images enregistrées ce que la lecture du code affirme sur les combattants.

Chaque fonction rend un Counter ; les clés qui commencent par « écart » sont des désaccords.
"""
from __future__ import annotations

from collections import Counter
from typing import Iterable, Iterator

from gamedata.tables import FIRST_ATTACK_STATE, SCRIPTED_DAMAGE, GameTables, Move, damage, guarded_damage

from .traces import Snapshot

FIGHTERS = ((0x3100, 0x3200), (0x3200, 0x3100))
FIGHT, STEP_FIGHT, PRACTICE = 1, 4, 3
GROUND = 200
GUARDING = (0x0D, 0x0E, 0x0F, 0x10, 0x11, 0x12, 0x73)
HELD = (0x30, 0x34)                       # victime tenue par une projection
STATE_CHARGE, BUTTONS_CHARGE = 0x0C, 0xC000   # B + Y


def _reacting(state: int) -> bool:
    return 0x13 <= state < 0x25 or 0x30 <= state < 0x44 or 0x74 <= state < 0x84


def _s16(v: int) -> int:
    return v - 0x10000 if v & 0x8000 else v


def _pairs(images: Iterable[Snapshot]) -> Iterator[tuple[Snapshot, Snapshot]]:
    """Images consécutives d'un combat en cours (mode $32 = 1, étape $37 = 4)."""
    prev = None
    for s in images:
        playing = s.byte(0x32) == FIGHT and s.byte(0x37) & 0x3F == STEP_FIGHT
        if playing and prev is not None and s.frame == prev.frame + 1:
            yield prev, s
        prev = s if playing else None


def _moved_x(prev: Snapshot, s: Snapshot, me: int, foe: int) -> set[int]:
    """Positions X possibles après la seule vitesse : marche, recul, ou moyenne des deux corps en contact."""
    start = _s16(prev.word(me + 0x20)) * 256 + prev.byte(me + 0x1F)
    speeds = [_s16(i.word(me + f)) for i in (prev, s) for f in (0x7C, 0x88)]
    speeds.append((_s16(s.word(me + 0x7C)) + _s16(s.word(foe + 0x7C))) // 2)
    return {(start + v) >> 8 for v in speeds}


def check_movement(images: Iterable[Snapshot]) -> Counter:
    """X écran = X décor - caméra ; Y suit la vitesse, puis la vitesse suit la gravité."""
    out: Counter = Counter()
    for prev, s in _pairs(images):
        for me, foe in FIGHTERS:
            shown = _s16(s.word(me + 0x03)) + _s16(s.word(0x0571))
            if shown == _s16(s.word(me + 0x20)):
                out["x écran"] += 1
            elif shown in _moved_x(prev, s, me, foe):
                out["x écran, avant que l'état n'écrive X"] += 1    # l'état s'exécute après le déplacement
            else:
                out["x écran inexpliqué"] += 1
            if s.byte(0x0552):
                continue
            dy = _s16(s.word(me + 0x23)) * 256 + s.byte(me + 0x22) - _s16(prev.word(me + 0x23)) * 256 - prev.byte(me + 0x22)
            speed, gravity = _s16(s.word(me + 0x7E)), _s16(s.word(me + 0x86))
            if dy and speed and s.word(me + 0x23) != GROUND and s.byte(me + 0x40) == prev.byte(me + 0x40):
                expected = (speed - gravity, _s16(prev.word(me + 0x7E)))   # la gravité s'ajoute après le déplacement
                out["y += vitesse, vitesse += gravité" if dy in expected else "écart : y"] += 1
    return out


def _last_hit(tables: GameTables, s: Snapshot, me: int, foe: int) -> tuple[str, Move]:
    kind, number = s.byte(me + 0x92), s.byte(me + 0x93)
    if s.byte(me + 0x25) & 4:
        return "projectile", tables.projectile(kind, number)
    return "coup", tables.attack(s.byte(foe), kind, number)


def check_damage(images: Iterable[Snapshot], tables: GameTables) -> Counter:
    """Chaque perte de ki doit s'expliquer : coup reçu, projection, coup gardé ou coût d'une technique."""
    out: Counter = Counter()
    for prev, s in _pairs(images):
        for me, foe in FIGHTERS:
            lost, state = prev.word(me + 0x60) - s.word(me + 0x60), s.byte(me + 0x40)
            if not 0 < lost < 256:          # un dégât tient sur 8 bits ; au-delà, c'est un scénario à mémoire modifiée
                continue
            plain = s.byte(0x1B15) or s.byte(0x1A02) == PRACTICE or s.byte(foe + 0x27) & 4
            modify = (lambda v: v) if plain else (lambda v: damage(v, s.byte(foe + 0x6A), s.byte(me + 0x6B)))
            if state >= FIRST_ATTACK_STATE:
                kind, expected = "coût d'une technique", tables.technique_cost(s.byte(me), state)
            elif prev.byte(me + 0x40) in HELD:
                kind = "projection"         # l'attaquant peut avoir quitté son état sur cette image
                base = next((SCRIPTED_DAMAGE[k] for i in (s, prev) if (k := (s.byte(foe), i.byte(foe + 0x40)))
                             in SCRIPTED_DAMAGE), None)
                expected = modify(base) if base is not None else None
            elif state in GUARDING:
                kind, move = _last_hit(tables, s, me, foe)
                kind, expected = f"{kind} gardé", guarded_damage(move)
            elif _reacting(state):
                kind, move = _last_hit(tables, s, me, foe)
                expected = modify(move.damage)
            else:
                kind, expected = f"perte dans l'état ${state:02X}", None
            ko = expected is not None and s.word(me + 0x60) == 0 and lost <= expected
            out[kind if lost == expected or ko else f"écart : {kind}"] += 1
    return out


def check_charge(images: Iterable[Snapshot]) -> Counter:
    """L'état de recharge commence avec B + Y et rend 5 points de ki à la fois."""
    out: Counter = Counter()
    for prev, s in _pairs(images):
        for me, _ in FIGHTERS:
            if s.byte(me + 0x40) != STATE_CHARGE:
                continue
            if prev.byte(me + 0x40) != STATE_CHARGE:
                held = s.word(me + 0xEC) & BUTTONS_CHARGE == BUTTONS_CHARGE
                out["recharge avec B + Y" if held else "écart : recharge sans B + Y"] += 1
            elif (gain := s.word(me + 0x60) - prev.word(me + 0x60)) > 0:
                full = s.word(me + 0x60) == s.word(me + 0x62)
                out["ki + 5" if gain == 5 or gain < 5 and full else "écart : gain de ki"] += 1
    return out


def check_images(images: Iterable[Snapshot], tables: GameTables) -> Counter:
    """Les graphismes de l'image courante ($90), décompressés, doivent être ceux de la BW-RAM."""
    out: Counter = Counter()
    seen: set[tuple[int, int]] = set()
    for prev, s in _pairs(images):
        for me, offset in ((0x3100, 0x0C00), (0x3200, 0x1600)):
            resource = s.word(me + 0x90)
            if resource != prev.word(me + 0x90) or (me, resource) in seen:
                continue
            seen.add((me, resource))
            data = tables.fighter_image(resource)
            out["image" if s.bwram[offset:offset + len(data)] == data else "écart : image"] += 1
    return out
