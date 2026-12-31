"""Scénarios de jeu : suites d'appuis reproductibles, écrites pour hd_trace.

Les dates (en images depuis la mise sous tension) ont été relevées sur la ROM japonaise de référence.
Une même graine donne toujours la même partie.
"""
from __future__ import annotations

import random
from typing import Callable

# Écran de sélection, de gauche à droite puis de haut en bas, d'après les noms affichés par le jeu :
# 孫悟空, ベジータ, ゴテンクス, 孫悟飯, ベジット / ピッコロ, ミスター・ブウ, ブウ, フリーザ, セル.
ROSTER = ("goku", "vegeta", "gotenks", "gohan", "vegetto", "piccolo", "mr_buu", "buu", "freezer", "cell")
MENU = ("story", "versus", "tournament", "practice", "options")


class Script:
    def __init__(self, end: int):
        self.end, self.lines = end, [f"end {end}"]

    def add(self, line: str) -> None:
        self.lines.append(line)

    def pad(self, port: int, frame: int, buttons: str, hold: int = 5) -> int:
        self.add(f"pad {port} {frame} {frame + hold - 1} {buttons}")
        return frame + hold

    def shots(self, start: int, step: int) -> None:
        for f in range(start, self.end + 1, step):
            self.add(f"shot {f}")

    def text(self) -> str:
        return "\n".join(self.lines) + "\n"


def menu(s: Script, entry: str) -> int:
    """Passe l'introduction, ouvre le menu et valide une entrée ; rend l'image de la validation."""
    s.pad(1, 320, "Start")
    s.pad(1, 620, "A", 7)
    t = 700
    for _ in range(MENU.index(entry)):
        t = s.pad(1, t, "Down") + 15
    return s.pad(1, max(t, 760), "A", 7)


def _cursor(s: Script, port: int, start: int, target: int, t: int) -> int:
    """Déplace le curseur de la case `start` à la case `target` (grille de 5 × 2)."""
    if start // 5 != target // 5:
        t = s.pad(port, t, "Down") + 12
    step = target % 5 - start % 5
    for _ in range(abs(step)):
        t = s.pad(port, t, "Right" if step > 0 else "Left") + 12
    return t


def select_fighters(s: Script, p1: int, p2: int, t: int, cpu: bool = False) -> int:
    """Depuis l'écran des combattants : choix, décor, handicaps ; rend le début du combat.

    Quand les deux manettes ont un nouvel appui sur la même image, le jeu ne retient que celui du joueur 1 : les deux
    choix sont donc faits l'un après l'autre. Contre l'ordinateur, le joueur 1 choisit aussi l'adversaire.
    """
    t = s.pad(1, _cursor(s, 1, 0, p1, t), "A", 7) + 40
    port = 1 if cpu else 2
    t = s.pad(port, _cursor(s, port, 4, p2, t), "A", 7)
    t = s.pad(1, t + 790, "A", 7)     # décor, après la présentation des combattants
    t = s.pad(1, t + 130, "A", 7)     # handicaps
    return t + 260


def random_fight(s: Script, rng: random.Random, port: int, start: int, end: int) -> None:
    """Appuis pseudo-aléatoires : déplacements, sauts, coups, gardes et manipulations directionnelles."""
    t = start
    while t < end:
        side, back = rng.choice((("Right", "Left"), ("Left", "Right")))
        button = rng.choice("ABXYLR")
        kind = rng.random()
        if kind < 0.20:
            t = s.pad(port, t, side, rng.randint(8, 40))
        elif kind < 0.30:
            t = s.pad(port, t, rng.choice(("Up", "Up+" + side, "Down")), rng.randint(5, 25))
            t = s.pad(port, t + rng.randint(2, 12), button)
        elif kind < 0.40:                                         # double appui
            t = s.pad(port, t, side, 4) + 3
            t = s.pad(port, t, side, rng.randint(4, 30))
        elif kind < 0.55:                                         # quart de cercle
            t = s.pad(port, t, "Down", 4)
            t = s.pad(port, t, "Down+" + side, 4)
            t = s.pad(port, t, f"{side}+{button}", 5)
        elif kind < 0.63:                                         # avant, bas, bas-avant
            t = s.pad(port, t, side, 4)
            t = s.pad(port, t, "Down", 4)
            t = s.pad(port, t, f"Down+{side}+{button}", 5)
        elif kind < 0.72:                                         # demi-cercle
            for d in (back, "Down+" + back, "Down", "Down+" + side):
                t = s.pad(port, t, d, 4)
            t = s.pad(port, t, f"{side}+{button}", 5)
        elif kind < 0.78:
            t = s.pad(port, t, rng.choice(("A+B", "X+Y", "L+R", "A+X", "B+Y")), rng.randint(5, 60))
        elif kind < 0.83:
            t = s.pad(port, t, button, rng.randint(20, 90))       # appui long
        else:
            t = s.pad(port, t, f"{side}+{button}" if rng.random() < 0.5 else button)
        t += rng.randint(1, 14)


def versus(p1: int, p2: int, seed: int, end: int = 6000, cpu: bool = False) -> Callable[[], Script]:
    def build() -> Script:
        s = Script(end)
        t = menu(s, "versus") + 130
        if cpu:
            s.pad(1, t - 50, "Down")
        s.pad(1, t, "A", 7)
        t = select_fighters(s, p1, p2, t + 310, cpu)
        rng = random.Random(seed)
        random_fight(s, rng, 1, t, end)
        if not cpu:
            random_fight(s, rng, 2, t, end)
        return s
    return build


# Manipulations + X qui projettent l'adversaire dans un autre décor : vers le haut, le côté, le bas.
LAUNCHES = (("Down", "Down+Right", "Right"), ("Right", "Left", "Right"), ("Down", "Down+Left", "Left"))


def flight(p1: int, p2: int, seed: int, end: int = 6000, cpu: bool = False) -> Callable[[], Script]:
    """Versus qui change de décor, donc passe dans les arènes « en vol » : projections, puis combat libre, en alternance."""
    def build() -> Script:
        s = Script(end)
        t = menu(s, "versus") + 130
        if cpu:
            s.pad(1, t - 50, "Down")
        s.pad(1, t, "A", 7)
        t = select_fighters(s, p1, p2, t + 310, cpu) + 60
        turn = 0
        while t < end - 700:
            for i in (0, 0) if turn == 0 else (turn, turn + 1):
                t = s.pad(1, t, "Right", 90) + 12
                for d in LAUNCHES[i % 3]:
                    t = s.pad(1, t, d, 4)
                t = s.pad(1, t, LAUNCHES[i % 3][2] + "+X", 5) + 60
            for port in (1,) if cpu else (1, 2):
                random_fight(s, random.Random(1000 * turn + 10 * seed + port), port, t, t + 600)
            t, turn = t + 700, turn + 1
        return s
    return build


# Essai contrôlé : (image relative au début, manette, durée, boutons, action attendue)
CONTROLLED = ((60, 1, 40, "Right", "marche avant"), (140, 1, 40, "Left", "marche arrière"), (220, 1, 6, "Up", "saut"),
              (320, 1, 40, "Down", "accroupi"), (400, 1, 6, "A", "bouton A"), (460, 1, 6, "B", "bouton B"),
              (520, 1, 6, "X", "bouton X"), (580, 1, 6, "Y", "bouton Y"), (640, 1, 6, "L", "bouton L"),
              (720, 1, 6, "R", "bouton R"), (800, 1, 110, "Right", "approche"), (930, 1, 6, "A", "bouton A"),
              (990, 1, 6, "B", "bouton B"), (1050, 1, 6, "X", "coup X au contact"),
              (1110, 1, 6, "Y", "coup Y au contact"), (1210, 2, 70, "Right", "le joueur 2 recule : garde"),
              (1215, 1, 6, "A", "coup A gardé"), (1300, 1, 80, "Right", "approche"),
              (1385, 2, 60, "Right", "le joueur 2 recule : garde"), (1390, 1, 6, "Y", "coup Y gardé"),
              (1470, 1, 50, "Right", "approche"), (1530, 1, 6, "Y", "coup Y au corps à corps"),
              (1620, 1, 60, "Right", "approche"), (1690, 1, 6, "X", "coup X au corps à corps"))
CONTROLLED_START = 2480


def controlled() -> Script:
    """Goku (manette 1) contre Vegetto (manette 2) : une action à la fois."""
    s = Script(CONTROLLED_START + 1760)
    t = menu(s, "versus") + 130
    s.pad(1, t, "A", 7)
    if select_fighters(s, 0, 4, t + 310) > CONTROLLED_START:
        raise ValueError("CONTROLLED_START précède le début du combat")
    for at, port, hold, buttons, _ in CONTROLLED:
        s.pad(port, CONTROLLED_START + at, buttons, hold)
    return s


def intro(end: int = 12000) -> Script:
    return Script(end)


def _mash(s: Script, seed: int, start: int, players: int = 1) -> None:
    for port in range(1, players + 1):
        random_fight(s, random.Random(seed * 10 + port), port, start, s.end)


STORY_FIGHT = 0x7E1B28     # avancement de l'histoire


def story(seed: int, end: int, first: int | None = None) -> Callable[[], Script]:
    """Mode histoire. `first` : mémoire modifiée pour commencer à cette étape et gagner tous les combats."""
    def build() -> Script:
        s = Script(end)
        t = menu(s, "story") + 300
        _mash(s, seed, t)
        for f in range(t, end, 60):
            s.pad(1, f, "A", 4)
        if first is not None:
            s.add(f"poke {t - 170} {STORY_FIGHT:X} {first:X} 7E0032 A")
            for f in range(t, end, 60):
                # Ki adverse ramené sous 256 (octet haut à 0), ki du joueur à 400, seulement en combat.
                s.add(f"poke {f} 3260 1 3261 1")
                s.add(f"poke {f} 3261 0 3261 1")
                s.add(f"poke {f} 3160 90 7E0032 1")
                s.add(f"poke {f} 3161 1 7E0032 1")
        return s
    return build


def tournament(seed: int, end: int) -> Callable[[], Script]:
    def build() -> Script:
        s = Script(end)
        t = menu(s, "tournament") + 400
        for i in range(8):
            t = s.pad(1, t, "Down", 5) + 20
            t = s.pad(1, t, "A" if i % 2 == 0 else "Y", 5) + 60
        _mash(s, seed, t, 2)
        for f in range(t, end, 90):
            s.pad(1, f, "A", 4)
        return s
    return build


def tournament_computer() -> Script:
    """Tournoi entre ordinateurs : Start inscrit les huit concurrents, et le jeu tire les vainqueurs sans jouer les combats."""
    s = Script(11000)
    t = menu(s, "tournament") + 400
    s.pad(1, t, "Start")
    for f in range(t + 2100, s.end, 90):
        s.pad(1, f, "A", 4)
    return s


def _story_from(end: int, fight: int, ki: int) -> tuple[Script, int]:
    """Histoire commencée comme après le combat `fight`, fini avec ce ki (mémoire modifiée pendant le titre)."""
    s = Script(end)
    t = menu(s, "story")
    for f in range(t, t + 60):
        for address, value in ((STORY_FIGHT, fight), (0x3160, ki & 255), (0x3161, ki >> 8)):
            s.add(f"poke {f} {address:X} {value:X} 7E0032 4")
    return s, t


def ending() -> Script:
    """Dernier combat gagné : la fin, puis le générique."""
    return _story_from(7000, 15, 400)[0]


def epilogue() -> Script:
    """La même, la fin et le générique aussitôt abrégés (mémoire modifiée), jusqu'au dernier écran."""
    s, t = _story_from(6000, 15, 400)
    s.add(f"poke {t + 900} 7E1A04 5 7E0036 C")
    s.add(f"poke {t + 1300} 7E1A04 38 7E0036 E")
    return s


def defeat() -> Script:
    """Combat perdu : « continuer », accepté, puis le même combat."""
    s, t = _story_from(5000, 3, 0)
    for f in range(t + 300, s.end, 90):
        s.pad(1, f, "A", 4)
    return s


STAGE_FRAMES = tuple(780 + 90 * n for n in range(18))     # trame où chaque décor est affiché par stage_viewer


def stage_viewer() -> Script:
    """Les 18 décors l'un après l'autre, chargés par l'écran d'essai resté dans la ROM ($00:CCE9, mode 0).

    Aucun menu du jeu n'y mène : la mémoire est modifiée pour y entrer depuis l'écran-titre, puis pour choisir le décor.
    """
    s = Script(STAGE_FRAMES[-1])
    s.pad(1, 320, "Start")
    for address, value in ((0x7E0032, 0), (0x7E0036, 0), (0x7E0687, 0xE9), (0x7E0688, 0xCC)):
        s.add(f"poke 700 {address:X} {value:X}")
    for number, frame in enumerate(STAGE_FRAMES):
        for address, value in ((0x7E054E, number), (0x7E054F, 0), (0x7E0689, 1), (0x7E068A, 0)):
            s.add(f"poke {frame - 80} {address:X} {value:X}")
    return s


def practice(end: int = 6000) -> Script:
    s = Script(end)
    t = select_fighters(s, 5, 9, menu(s, "practice") + 310, cpu=True)
    _mash(s, 50, t)
    for f in range(t + 900, end, 900):
        s.pad(1, f, "Start")
    return s


def options(end: int = 2600) -> Script:
    """Parcourt chaque ligne du menu des options, puis revient au menu."""
    s = Script(end)
    t = menu(s, "options") + 150
    for _ in range(7):
        for _ in range(4):
            t = s.pad(1, t, "Right") + 15
        t = s.pad(1, t, "Left") + 15
        t = s.pad(1, t, "Down") + 20
    s.pad(1, t, "B")
    s.pad(1, t + 200, "Start")
    return s


SCENARIOS: dict[str, Callable[[], Script]] = {
    "intro": intro, "controlled": controlled, "options": options, "practice": practice,
    "story": story(1, 12000), "tournament": tournament(2, 12000),
    "versus_cpu": versus(1, 7, seed=20, end=7000, cpu=True),
}
for _i, _name in enumerate(ROSTER):
    SCENARIOS[f"versus_{_name}"] = versus(_i, (_i + 3) % 10, seed=_i)
for _i in range(5):
    SCENARIOS[f"flight_{ROSTER[_i]}"] = flight(_i, _i + 5, seed=_i)
SCENARIOS["flight_cpu"] = flight(0, 6, seed=9, end=7000, cpu=True)
# Mémoire modifiée : utile pour atteindre du code, mais ce ne sont pas des parties normales.
FORCED = {"story_forced_1": story(3, 20000, 0), "story_forced_2": story(4, 20000, 8), "story_forced_3": story(5, 20000, 14)}
SCENARIOS |= FORCED
