"""Pages locales pour regarder les ressources extraites, sans serveur ni connexion : visionneuse et aperçu HD."""
from __future__ import annotations

import json
import struct
from pathlib import Path

_FOLDER = Path(__file__).parent
_PAGES = {"viewer.html": "visionneuse.html", "preview.html": "apercu_hd.html"}
_DATA = {"objets": "objets/objets.json", "decors": "decors/decors.json", "ecrans": "ecrans/ecrans.json",
         "textes": "textes/textes.json", "echantillons": "audio/echantillons.json", "voix": "audio/voix.json"}
HD_SCALE = 4


def _png_size(path: Path) -> tuple[int, int] | None:
    head = path.read_bytes()[:24]
    return struct.unpack(">II", head[16:]) if len(head) == 24 and head[:8] == b"\x89PNG\r\n\x1a\n" else None


def _pair(value: object) -> bool:
    return isinstance(value, list) and len(value) == 2 and all(type(v) in (int, float) for v in value)


def scan_hd(assets: Path) -> tuple[dict, list[str]]:
    """Dessins HD utilisables, par combattant et par fichier, et les raisons d'écarter les autres."""
    found: dict[str, dict] = {}
    problems = []
    for source in sorted(assets.glob("combattants/*/combattant.json")):
        name = source.parent.name
        folder = assets.parent / "hd" / "combattants" / name
        files = sorted((folder / "images").glob("*.png"))
        if not files:
            continue
        images = {i["fichier"]: i for i in json.loads(source.read_text(encoding="utf-8"))["images"] if i.get("fichier")}
        anchors = {}
        if (folder / "ancres.json").is_file():
            try:
                anchors = json.loads((folder / "ancres.json").read_text(encoding="utf-8"))
                if not isinstance(anchors, dict):
                    raise ValueError("un objet est attendu")
            except ValueError as error:
                problems.append(f"{name}/ancres.json : illisible ({error})")
                anchors = {}
        for path in files:
            label, image, size = f"{name}/images/{path.name}", images.get(path.name), _png_size(path)
            if image is None:
                problems.append(f"{label} : aucune image d'origine de ce nom")
            elif size is None:
                problems.append(f"{label} : ce n'est pas un PNG")
            elif path.name in anchors:
                if _pair(anchors[path.name]):
                    found.setdefault(name, {})[path.name] = {"ancre": anchors[path.name]}
                else:
                    problems.append(f"{label} : ancre invalide, [x, y] attendu")
            elif size == tuple(v * HD_SCALE for v in image["taille"]):
                found.setdefault(name, {})[path.name] = {"ancre": [v * HD_SCALE for v in image["ancre"]]}
            else:
                wanted = " x ".join(str(v * HD_SCALE) for v in image["taille"])
                problems.append(f"{label} : {size[0]} x {size[1]} au lieu de {wanted} ; donnez son ancre dans ancres.json")
    return found, problems


def _write_script(folder: Path, name: str, text: str) -> None:
    (folder / f"{name}.js").write_text(f'(window.HD=window.HD||{{}})["{name}"]={text};', encoding="utf-8")


def write_viewer(assets: Path) -> Path:
    """Un navigateur refuse de lire un JSON voisin d'une page locale : chaque fichier est donc aussi écrit en script."""
    folder = assets / "visionneuse"
    folder.mkdir(parents=True, exist_ok=True)
    fighters = {p.parent.name: p.relative_to(assets).as_posix() for p in assets.glob("combattants/*/combattant.json")}
    for name, path in (_DATA | fighters).items():
        _write_script(folder, name, (assets / path).read_text(encoding="utf-8"))
    _write_script(folder, "hd", json.dumps(scan_hd(assets)[0]))
    for source, page in _PAGES.items():
        (assets / page).write_text((_FOLDER / source).read_text(encoding="utf-8"), encoding="utf-8")
    return assets / _PAGES["viewer.html"]
