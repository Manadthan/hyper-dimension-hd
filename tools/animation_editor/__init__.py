"""Visionneuse des ressources extraites : une page à ouvrir dans un navigateur, sans serveur ni connexion."""
from __future__ import annotations

from pathlib import Path

_PAGE = Path(__file__).parent / "viewer.html"
_DATA = {"objets": "objets/objets.json", "decors": "decors/decors.json", "ecrans": "ecrans/ecrans.json",
         "textes": "textes/textes.json", "echantillons": "audio/echantillons.json", "voix": "audio/voix.json"}


def write_viewer(assets: Path) -> Path:
    """Un navigateur refuse de lire un JSON voisin d'une page locale : chaque fichier est donc aussi écrit en script."""
    folder = assets / "visionneuse"
    folder.mkdir(parents=True, exist_ok=True)
    fighters = {p.parent.name: p.relative_to(assets).as_posix() for p in assets.glob("combattants/*/combattant.json")}
    for name, path in (_DATA | fighters).items():
        text = (assets / path).read_text(encoding="utf-8")
        (folder / f"{name}.js").write_text(f'(window.HD=window.HD||{{}})["{name}"]={text};', encoding="utf-8")
    page = assets / "visionneuse.html"
    page.write_text(_PAGE.read_text(encoding="utf-8"), encoding="utf-8")
    return page
