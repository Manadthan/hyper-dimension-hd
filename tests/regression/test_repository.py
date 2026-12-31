"""Garde-fou : aucune ROM ni donnée dérivée dans Git (cahier des charges, règles 11 et 12)."""
import json
import re
import subprocess
from pathlib import Path

import pytest

from snes.rom import ROM_EXTENSIONS

REPO = Path(__file__).resolve().parents[2]
MAX_SIZE = 256 * 1024


def git(*args: str) -> str:
    done = subprocess.run(["git", "-C", str(REPO), *args], capture_output=True, text=True, timeout=30)
    if done.returncode:
        pytest.skip("hors d'un dépôt Git")
    return done.stdout


def tracked() -> list[Path]:
    names = git("ls-files", "-z", "--cached", "--others", "--exclude-standard").split("\0")
    return [REPO / n for n in names if n and (REPO / n).is_file()]


def test_no_rom_or_large_file():
    for path in tracked():
        assert path.suffix.lower() not in ROM_EXTENSIONS + (".spc", ".srm", ".wav", ".png"), path
        assert path.stat().st_size <= MAX_SIZE, path


def test_local_folders_are_ignored():
    for name in ("rom/jeu.sfc", "rom/jeu.bin", "reports/disasm/main_cpu.asm", "reports/report.md", "assets/classic/x.png",
                 "assets/hd/combattants/x/images/000.png"):
        assert git("check-ignore", name).strip() == name


def test_annotations_are_justified_and_contain_no_dump():
    doc = json.loads((REPO / "decomp" / "annotations.json").read_text(encoding="utf-8"))
    assert re.fullmatch(r"[0-9a-f]{64}", doc["rom_sha256"])
    items = [i for s in ("entries", "tables", "switches", "names") for i in doc[s]]
    assert items and all(len(i["why"]) >= 20 for i in items)
    names = [(n["cpu"], n["name"]) for n in doc["names"]]
    assert len(names) == len(set(names))
