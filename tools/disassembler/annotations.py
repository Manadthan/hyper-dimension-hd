"""Annotations manuelles : points d'entrée, tailles de tables, noms.

Chaque annotation porte une justification ; elles ne s'appliquent qu'à la ROM dont le SHA-256
correspond. Aucune donnée de la ROM n'y figure.
"""
from __future__ import annotations

import json
from dataclasses import dataclass, field
from pathlib import Path

DEFAULT_PATH = Path(__file__).resolve().parents[2] / "decomp" / "annotations.json"


@dataclass
class Annotations:
    entries: list[dict] = field(default_factory=list)
    tables: list[dict] = field(default_factory=list)
    switches: list[dict] = field(default_factory=list)  # routines à table en ligne après le JSL
    names: list[dict] = field(default_factory=list)


def load_annotations(rom_sha256: str, path: Path = DEFAULT_PATH) -> Annotations:
    if not path.exists():
        return Annotations()
    doc = json.loads(path.read_text(encoding="utf-8"))
    if doc["rom_sha256"] != rom_sha256:
        return Annotations()
    out = Annotations()
    for section in ("entries", "tables", "switches", "names"):
        for item in doc.get(section, []):
            if not item.get("why"):
                raise ValueError(f"{path} : annotation sans justification : {item}")
            getattr(out, section).append(item | {"address": int(item["address"].replace(":", ""), 16)})
    return out
