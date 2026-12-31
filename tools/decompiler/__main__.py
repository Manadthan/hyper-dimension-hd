"""Ébauche en C d'une ou plusieurs routines : `python3 -m decompiler 20B38C [ADRESSE…]`. À relire, puis à comparer par hd_check."""
import argparse
import sys
from pathlib import Path

from rom_analyzer.locate import find_rom
from snes.rom import RomError, load_rom

from .conventions import CALLEES
from .emit import Emitter, names
from .lift import Lifter, Routine, Unsupported

GAME_H = Path(__file__).resolve().parents[2] / "decomp" / "memory" / "game.h"


def draft(rom: bytes, address: int, name: str | None = None, result: str = "", callees: dict | None = None,
          ends: tuple = (), tails: tuple = ()) -> str:
    """Fonction C, ou `Unsupported` si la routine sort de ce que l'outil sait suivre. `ends` et `tails` : voir `Lifter`."""
    callees = {a: c for a, c in (CALLEES if callees is None else callees).items() if a != address}
    routine = Routine(address, result=result)
    body = Lifter(rom, callees, ends=ends, tails=tails).lift(routine)
    return Emitter(names(GAME_H), callees).function(name or f"draft_{address:06X}", body, routine.pointer, routine.result)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="decompiler", description=__doc__)
    parser.add_argument("--rom")
    parser.add_argument("--result", default="", help="registre rendu : « c » pour la retenue, « y », « a8 », « a16 »")
    parser.add_argument("addresses", nargs="+", type=lambda text: int(text.replace("$", "").replace(":", ""), 16))
    args = parser.parse_args(argv)
    try:
        rom = bytes(load_rom(find_rom(args.rom)).data)
    except RomError as err:
        print(f"Erreur : {err}", file=sys.stderr)
        return 2
    failed = 0
    for address in args.addresses:
        try:
            print(draft(rom, address, result=args.result) + "\n")
        except Unsupported as err:
            failed = 1
            print(f"/* ${address >> 16:02X}:{address & 0xFFFF:04X} : à écrire à la main ({err}) */\n")
    return failed


if __name__ == "__main__":
    sys.exit(main())
