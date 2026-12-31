"""Recherche de la ROM fournie localement par l'utilisateur."""
from __future__ import annotations

import os
from pathlib import Path

from snes.rom import ROM_EXTENSIONS, RomError

REPO = Path(__file__).resolve().parents[2]
ROM_DIR = REPO / "rom"
ENV_VAR = "HDHD_ROM"


def find_rom(explicit: str | None = None) -> Path:
    """Ordre : argument --rom, variable HDHD_ROM, unique fichier ROM de rom/."""
    chosen = explicit or os.environ.get(ENV_VAR)
    if chosen:
        path = Path(chosen)
        if not path.is_file():
            raise RomError(f"ROM introuvable : {path}")
        return path
    found = sorted(p for p in ROM_DIR.glob("*") if p.suffix.lower() in ROM_EXTENSIONS)
    if not found:
        raise RomError(f"Aucune ROM dans {ROM_DIR}.\nPlacez-y votre copie de la ROM japonaise (.sfc ou .smc), "
                       f"ou indiquez son chemin avec --rom ou la variable {ENV_VAR}.")
    if len(found) > 1:
        names = ", ".join(p.name for p in found)
        raise RomError(f"Plusieurs ROM dans {ROM_DIR} ({names}) : précisez laquelle avec --rom.")
    return found[0]
