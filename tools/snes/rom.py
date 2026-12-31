"""Chargement d'une image ROM SNES et calcul des empreintes."""
from __future__ import annotations

import hashlib
import zlib
from dataclasses import dataclass
from pathlib import Path

ROM_EXTENSIONS = (".sfc", ".smc", ".fig", ".swc", ".bin")
COPIER_HEADER_SIZE = 512
_ARCHIVES = {b"PK\x03\x04": "ZIP", b"7z\xbc\xaf": "7-Zip", b"\x1f\x8b": "gzip", b"Rar!": "RAR"}


class RomError(Exception):
    """L'image n'est pas exploitable ; le message est destiné à l'utilisateur."""


@dataclass(frozen=True)
class RomImage:
    path: Path
    copier_header: bytes  # 512 octets ajoutés par certains copieurs, ou b""
    data: bytes           # contenu réel de la cartouche
    warnings: tuple[str, ...] = ()

    @property
    def size(self) -> int:
        return len(self.data)

    def word(self, offset: int) -> int:
        return self.data[offset] | self.data[offset + 1] << 8


def load_rom(path: Path) -> RomImage:
    raw = Path(path).read_bytes()
    for magic, name in _ARCHIVES.items():
        if raw.startswith(magic):
            raise RomError(f"{path} est une archive {name} : décompressez-la d'abord.")
    if len(raw) < 0x8000:
        raise RomError(f"{path} : {len(raw)} octets, trop petit pour une ROM SNES (minimum 32 Kio).")
    header = b""
    # Les puces ont des tailles multiples de 1 Kio : un excédent de 512 octets est un en-tête de copieur.
    if len(raw) % 0x400 == COPIER_HEADER_SIZE:
        header, raw = raw[:COPIER_HEADER_SIZE], raw[COPIER_HEADER_SIZE:]
    warnings = []
    if len(raw) % 0x8000:
        warnings.append(f"Taille {len(raw)} non multiple de 32 Kio : image tronquée ou modifiée ?")
    return RomImage(Path(path), header, raw, tuple(warnings))


def digests(data: bytes) -> dict[str, str]:
    return {
        "crc32": f"{zlib.crc32(data):08X}",
        "md5": hashlib.md5(data).hexdigest(),
        "sha1": hashlib.sha1(data).hexdigest(),
        "sha256": hashlib.sha256(data).hexdigest(),
    }


def snes_checksum(data: bytes) -> int:
    """Somme 16 bits telle que vue par la console, miroirs compris.

    Une ROM dont la taille n'est pas une puissance de 2 est complétée en répétant sa
    dernière partie (ex. 24 Mbit = 16 Mbit + 8 Mbit comptés deux fois).
    """
    total, _ = _mirrored_sum(memoryview(data))
    return total & 0xFFFF


def _mirrored_sum(view: memoryview) -> tuple[int, int]:
    size = len(view)
    if size == 0:
        return 0, 0
    base = 1 << (size.bit_length() - 1)
    if base == size:
        return sum(view), size
    rest, rest_size = _mirrored_sum(view[base:])
    return sum(view[:base]) + rest * (base // rest_size), base * 2
