"""Contrôle des dessins HD, avec des fichiers fabriqués ici : aucune ROM n'est nécessaire."""
import json
import struct

import pytest

from animation_editor import scan_hd


def png(width: int, height: int) -> bytes:
    return b"\x89PNG\r\n\x1a\n" + struct.pack(">I4sII", 13, b"IHDR", width, height)


@pytest.fixture
def assets(tmp_path):
    source = tmp_path / "classic" / "combattants" / "essai"
    source.mkdir(parents=True)
    images = [{"numero": n, "fichier": f"00{n}.png", "taille": [10, 20], "ancre": [5, 19]} for n in range(2)]
    (source / "combattant.json").write_text(json.dumps({"images": images + [{"numero": 2}]}), encoding="utf-8")
    (tmp_path / "hd" / "combattants" / "essai" / "images").mkdir(parents=True)
    return tmp_path / "classic"


def drop(assets, name, content, anchors=None):
    folder = assets.parent / "hd" / "combattants" / "essai"
    (folder / "images" / name).write_bytes(content)
    if anchors is not None:
        (folder / "ancres.json").write_text(anchors, encoding="utf-8")


def test_no_drawing(assets):
    assert scan_hd(assets) == ({}, [])


def test_exact_size_keeps_the_original_anchor(assets):
    drop(assets, "000.png", png(40, 80))
    assert scan_hd(assets) == ({"essai": {"000.png": {"ancre": [20, 76]}}}, [])


def test_another_size_needs_its_anchor(assets):
    drop(assets, "000.png", png(60, 90))
    found, problems = scan_hd(assets)
    assert not found and "60 x 90 au lieu de 40 x 80" in problems[0]
    drop(assets, "000.png", png(60, 90), '{"000.png": [30, 86]}')
    assert scan_hd(assets) == ({"essai": {"000.png": {"ancre": [30, 86]}}}, [])


@pytest.mark.parametrize("name, content, anchors, reason", [
    ("009.png", png(40, 80), None, "aucune image"),
    ("000.png", b"texte", None, "pas un PNG"),
    ("000.png", png(40, 80), '{"000.png": [1]}', "ancre invalide"),
    ("000.png", png(60, 90), "{", "illisible"),
    ("000.png", png(60, 90), "[]", "illisible"),
])
def test_bad_drawings_are_explained(assets, name, content, anchors, reason):
    drop(assets, name, content, anchors)
    found, problems = scan_hd(assets)
    assert not found and reason in problems[0]
