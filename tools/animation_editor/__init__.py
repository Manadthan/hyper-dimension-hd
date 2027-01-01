"""Visionneuse des ressources extraites : une page à ouvrir dans un navigateur, sans serveur ni connexion."""
from __future__ import annotations

import base64
import json
from pathlib import Path

_PAGE = Path(__file__).parent / "viewer.html"
_DATA = {"objets": "objets/objets.json", "decors": "decors/decors.json", "ecrans": "ecrans/ecrans.json",
         "textes": "textes/textes.json", "echantillons": "audio/echantillons.json", "voix": "audio/voix.json"}


def _drawings(folder: Path | None) -> dict:
    """Dessins HD, {personnage: {numéro: image, échelle, ancre}} ; les images sont dans le script, où que soit le dossier."""
    found: dict = {}
    for notes in sorted(folder.glob("*/dessins.json")) if folder else []:
        data = json.loads(notes.read_text(encoding="utf-8"))
        found[notes.parent.name] = {int(p.stem): {"src": "data:image/png;base64," + base64.b64encode(p.read_bytes()).decode(), "echelle": data["echelle"],
                                                  "ancre": data["ancres"][p.stem]}
                                    for p in sorted(notes.parent.glob("*.png")) if p.stem in data["ancres"]}
    return found


def write_viewer(assets: Path, drawings: Path | None = None) -> Path:
    """`drawings` : dessins HD à montrer à côté des originaux.

    Un navigateur refuse de lire un JSON voisin d'une page locale : chaque fichier est donc aussi écrit en script."""
    folder = assets / "visionneuse"
    folder.mkdir(parents=True, exist_ok=True)
    fighters = {p.parent.name: p.relative_to(assets).as_posix() for p in assets.glob("combattants/*/combattant.json")}
    for name, path in (_DATA | fighters).items():
        text = (assets / path).read_text(encoding="utf-8")
        (folder / f"{name}.js").write_text(f'(window.HD=window.HD||{{}})["{name}"]={text};', encoding="utf-8")
    (folder / "hd.js").write_text(f'(window.HD=window.HD||{{}})["hd"]={json.dumps(_drawings(drawings))};', encoding="utf-8")
    page = assets / "visionneuse.html"
    page.write_text(_PAGE.read_text(encoding="utf-8"), encoding="utf-8")
    return page
