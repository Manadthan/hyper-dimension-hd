"""Son du moteur comparé à celui de Mesen, sur les parties de verification.engine.

    python -m verification.sound        compare, puis écrit reports/son.md
    python -m verification.sound NOM    écrit le son de la partie NOM, joué par le moteur, en WAV

Deux contrôles. Le générateur : il reçoit ce que la puce a reçu dans Mesen, aux mêmes cycles ; les échantillons doivent être les mêmes. La
chaîne entière : le jeu, le pilote et le générateur du moteur, avec les manettes de la partie et le rythme des trames de Mesen ; les notes
doivent être les mêmes, dans le même ordre, à quelques centièmes de seconde près.
"""
from __future__ import annotations

import struct
import sys
import wave
from bisect import bisect_left
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable, NamedTuple

from tracing.__main__ import REPO
from verification.engine import GAMES, ROM, _call, trace

REPORT = REPO / "reports/son.md"
CYCLES, RATE = 1025280, 32040       # par seconde
NEAR = 0.15                         # secondes : écart au-delà duquel deux notes ne sont plus la même


class Note(NamedTuple):
    time: float          # secondes depuis la mise sous tension
    voice: int
    sample: int
    pitch: int
    left: int
    right: int


@dataclass
class Sound:
    name: str
    samples: int         # comparés, générateur seul
    wrong: int
    notes: int           # dans Mesen
    played: int          # dans le moteur
    common: int          # même voix, même échantillon, moins de NEAR d'écart
    exact: int           # parmi elles, même hauteur et mêmes volumes
    shifts: list[float]  # écarts de temps des notes communes, en secondes, moteur moins Mesen


def mesen_registers(path: Path) -> Iterable[tuple[int, int, int]]:
    selected = 0
    for (r,) in struct.iter_unpack("<Q", path.read_bytes()):
        address = r >> 40 & 0xFFFF
        if address not in (0xF2, 0xF3) or r >> 39 & 1:
            continue
        if address == 0xF2:
            selected = r >> 56
        elif selected < 0x80:
            yield r & 0x7FFFFFFFFF, selected, r >> 56


def engine_registers(path: Path) -> Iterable[tuple[int, int, int]]:
    for time, word in struct.iter_unpack("<QQ", path.read_bytes()):
        yield time, word & 0xFF, word >> 8


def notes(writes: Iterable[tuple[int, int, int]]) -> list[Note]:
    registers, out = [0] * 256, []
    for time, register, value in writes:
        registers[register] = value
        if register == 0x4C:
            for v in range(8):
                if value >> v & 1:
                    r = registers[16 * v:]
                    out.append(Note(time / CYCLES, v, r[4], r[2] | r[3] << 8, r[0], r[1]))
    return out


def match(expected: list[Note], played: list[Note]) -> list[tuple[Note, Note]]:
    """Chaque note avec la première, pas encore prise, de la même voix et du même échantillon à moins de NEAR : à volumes et hauteur égaux d'abord."""
    pairs, taken = [], set()
    for key in (lambda n: n[1:], lambda n: n[1:3]):
        groups = defaultdict(list)
        for i, n in enumerate(played):
            if i not in taken:
                groups[key(n)].append((n.time, i))
        done = {id(a) for a, _ in pairs}
        for n in expected:
            if id(n) in done:
                continue
            group = groups[key(n)]
            at = bisect_left(group, (n.time - NEAR, -1))
            if at < len(group) and group[at][0] <= n.time + NEAR:
                taken.add(group[at][1])
                pairs.append((n, played[group.pop(at)[1]]))
    return pairs


def engine_sound(name: str, mode: str = "replay") -> Path:
    folder = trace(name)
    last = folder / "pictures.bin" if mode == "replay" else GAMES[name][1]
    script = folder / ("play.txt" if mode == "replay" else "pads.txt")
    _call(mode, ROM, script, last, sound=folder)
    return folder


def compare(name: str) -> Sound:
    folder = engine_sound(name)
    samples, wrong, _ = map(int, _call("dsp", folder / "sound.bin", folder / "samples.bin").split())
    expected, played = notes(mesen_registers(folder / "sound.bin")), notes(engine_registers(folder / "moteur_registres.bin"))
    pairs = match(expected, played)
    return Sound(name, samples, wrong, len(expected), len(played), len(pairs), sum(a[1:] == b[1:] for a, b in pairs),
                 sorted(b.time - a.time for a, b in pairs))


def compare_all(names=tuple(GAMES)) -> list[Sound]:
    with ThreadPoolExecutor(4) as pool:
        return list(pool.map(compare, names))


def write_wav(name: str) -> Path:
    folder = engine_sound(name, "run")
    out = folder / "son.wav"
    with wave.open(str(out), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((folder / "moteur_son.bin").read_bytes())
    return out


def report(results: list[Sound]) -> str:
    lines = ["# Son comparé à Mesen", "", "Fichier produit par `python -m verification.sound`.", "",
             "| Partie | Échantillons | Différents | Notes : Mesen | moteur | communes | exactes | Écart médian, ms | Écart à 99 % |",
             "|---|---:|---:|---:|---:|---:|---:|---:|---:|"]
    for r in results:
        middle = 1000 * r.shifts[len(r.shifts) // 2] if r.shifts else 0
        widest = 1000 * sorted(map(abs, r.shifts))[len(r.shifts) * 99 // 100] if r.shifts else 0
        lines.append(f"| {r.name} | {r.samples} | {r.wrong} | {r.notes} | {r.played} | {r.common} | {r.exact} | {middle:.0f} | {widest:.0f} |")
    total = [sum(getattr(r, k) for r in results) for k in ("samples", "wrong", "notes", "common", "exact")]
    lines += ["", f"Total : {total[0]} échantillons, {total[1]} différents ; {total[2]} notes, {total[3]} communes, {total[4]} exactes."]
    return "\n".join(lines) + "\n"


def main() -> None:
    if len(sys.argv) == 2:
        print(write_wav(sys.argv[1]))
        return
    text = report(compare_all())
    REPORT.write_text(text)
    print("\n".join(text.splitlines()[4:]))


if __name__ == "__main__":
    main()
