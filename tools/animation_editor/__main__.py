"""Met à jour la visionneuse et l'aperçu HD, et contrôle les dessins déposés dans assets/hd."""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

from . import scan_hd, write_viewer

parser = argparse.ArgumentParser(prog="animation_editor", description=__doc__)
parser.add_argument("--assets", type=Path, default=Path(__file__).resolve().parents[2] / "assets" / "classic")
args = parser.parse_args()
if not (args.assets / "index.json").is_file():
    sys.exit("Ressources absentes : lancez d'abord python3 -m asset_extractor.")
write_viewer(args.assets)
found, problems = scan_hd(args.assets)
print(f"Aperçu : {args.assets / 'apercu_hd.html'}")
print(f"Dessins HD utilisés : {sum(map(len, found.values()))}")
for problem in problems:
    print(f"Écarté : {problem}")
sys.exit(1 if problems else 0)
