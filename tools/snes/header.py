"""Recherche et lecture de l'en-tête interne SNES ($00:FFB0-$00:FFFF).

Le mapping n'est pas supposé : chaque emplacement possible est noté sur des indices
explicites, conservés dans le résultat pour être vérifiables.
"""
from __future__ import annotations

from dataclasses import dataclass, field

from .rom import RomImage, snes_checksum

# offset fichier de $00:FFB0 selon le câblage de la cartouche
CANDIDATES = {"LoROM": 0x7FB0, "HiROM": 0xFFB0, "ExLoROM": 0x407FB0, "ExHiROM": 0x40FFB0}

MAP_MODES = {0x0: "LoROM", 0x1: "HiROM", 0x2: "LoROM/S-DD1", 0x3: "SA-1", 0x5: "ExHiROM", 0xA: "SPC7110"}
# mode de mapping -> emplacement attendu de l'en-tête
_MODE_LOCATION = {0x0: "LoROM", 0x1: "HiROM", 0x2: "LoROM", 0x3: "LoROM", 0x5: "ExHiROM", 0xA: "HiROM"}
COPROCESSORS = {0x0: "DSP", 0x1: "SuperFX (GSU)", 0x2: "OBC1", 0x3: "SA-1", 0x4: "S-DD1", 0x5: "S-RTC",
                0xE: "autre (Super Game Boy / Satellaview)", 0xF: "spécifique (voir $FFBF)"}
CHIPSET_CONTENT = {0x0: "ROM", 0x1: "ROM + RAM", 0x2: "ROM + RAM + pile", 0x3: "ROM + coprocesseur",
                   0x4: "ROM + coprocesseur + RAM", 0x5: "ROM + coprocesseur + RAM + pile",
                   0x6: "ROM + coprocesseur + pile"}
REGIONS = {0x00: "Japon", 0x01: "Amérique du Nord", 0x02: "Europe", 0x03: "Suède/Scandinavie", 0x04: "Finlande",
           0x05: "Danemark", 0x06: "France", 0x07: "Pays-Bas", 0x08: "Espagne", 0x09: "Allemagne", 0x0A: "Italie",
           0x0B: "Chine", 0x0C: "Indonésie", 0x0D: "Corée du Sud", 0x0F: "Canada", 0x10: "Brésil", 0x11: "Australie"}

# (nom, offset depuis $FFB0) ; $FFEC et $FFF6 ne sont pas utilisés par le 65C816
VECTORS = {
    "native": {"COP": 0x34, "BRK": 0x36, "ABORT": 0x38, "NMI": 0x3A, "IRQ": 0x3E},
    "emulation": {"COP": 0x44, "ABORT": 0x48, "NMI": 0x4A, "RESET": 0x4C, "IRQ/BRK": 0x4E},
}
_LIKELY_FIRST_OPCODES = {0x78, 0x18, 0x38, 0x9C, 0x4C, 0x5C, 0xC2, 0xE2}  # SEI CLC SEC STZ JMP JML REP SEP
_UNLIKELY_FIRST_OPCODES = {0x00, 0x02, 0x40, 0x42, 0x60, 0x6B, 0xDB, 0xFF}


@dataclass
class HeaderCandidate:
    location: str
    offset: int
    score: int = 0
    evidence: list[str] = field(default_factory=list)

    def add(self, points: int, text: str) -> None:
        self.score += points
        self.evidence.append(f"{points:+d} {text}")


@dataclass
class CartHeader:
    location: str
    offset: int
    fields: dict
    vectors: dict[str, dict[str, int]]
    candidates: list[HeaderCandidate]

    @property
    def is_sa1(self) -> bool:
        """Deux champs indépendants doivent concorder : mode de mapping et jeu de puces."""
        return self.fields["map_mode_id"] == 0x3 and self.fields["coprocessor"] == "SA-1"


def _score(rom: RomImage, location: str, base: int) -> HeaderCandidate:
    cand = HeaderCandidate(location, base)
    d = rom.data
    title = d[base + 0x10:base + 0x25]
    if all(0x20 <= b <= 0x7E or 0xA1 <= b <= 0xDF for b in title):
        cand.add(2, "titre composé de caractères JIS X 0201 valides")
    else:
        cand.add(-2, "titre contenant des octets non imprimables")
    mode = d[base + 0x25]
    if mode & 0xE0 == 0x20 and _MODE_LOCATION.get(mode & 0x0F) == location:
        cand.add(3, f"mode de mapping ${mode:02X} cohérent avec cet emplacement")
    checksum, complement = rom.word(base + 0x2E), rom.word(base + 0x2C)
    if checksum ^ complement == 0xFFFF and checksum not in (0, 0xFFFF):
        cand.add(4, "somme de contrôle et complément cohérents")
    size_code = d[base + 0x27]
    if 0x05 <= size_code <= 0x0D:
        cand.add(1, f"code de taille ROM plausible (${size_code:02X})")
    reset = rom.word(base + 0x4C)
    if reset < 0x8000:
        cand.add(-8, f"vecteur RESET ${reset:04X} hors de la ROM")
        return cand
    opcode = d[(base & ~0x7FFF) | (reset & 0x7FFF)]
    if opcode in _LIKELY_FIRST_OPCODES:
        cand.add(4, f"première instruction plausible (opcode ${opcode:02X} à ${reset:04X})")
    elif opcode in _UNLIKELY_FIRST_OPCODES:
        cand.add(-4, f"première instruction improbable (opcode ${opcode:02X} à ${reset:04X})")
    return cand


def find_header(rom: RomImage) -> CartHeader:
    cands = [_score(rom, loc, off) for loc, off in CANDIDATES.items() if rom.size >= off + 0x50]
    cands.sort(key=lambda c: c.score, reverse=True)
    best = cands[0]
    return CartHeader(best.location, best.offset, _parse(rom, best.offset),
                      {mode: {n: rom.word(best.offset + o) for n, o in table.items()}
                       for mode, table in VECTORS.items()}, cands)


def _ascii(raw: bytes) -> str:
    return "".join(chr(b) if 0x20 <= b <= 0x7E else "." for b in raw)


def _parse(rom: RomImage, base: int) -> dict:
    h = rom.data[base:base + 0x50]
    extended = h[0x2A] == 0x33  # $FFDA = $33 : l'en-tête étendu $FFB0-$FFBF est valide
    mode, chipset = h[0x25], h[0x26]
    computed = snes_checksum(rom.data)
    checksum, complement = h[0x2E] | h[0x2F] << 8, h[0x2C] | h[0x2D] << 8
    has_copro = chipset & 0x0F >= 0x3
    return {
        "title": h[0x10:0x25].decode("shift_jis", errors="replace").rstrip(),
        "title_hex": h[0x10:0x25].hex(),
        "extended_header": extended,
        "maker_code": _ascii(h[0x00:0x02]) if extended else None,
        "game_code": _ascii(h[0x02:0x06]) if extended else None,
        "expansion_ram_code": h[0x0D] if extended else None,
        "map_mode": mode,
        "map_mode_id": mode & 0x0F,
        "map_mode_name": MAP_MODES.get(mode & 0x0F, "inconnu"),
        "fast_rom": bool(mode & 0x10),
        "chipset": chipset,
        "chipset_content": CHIPSET_CONTENT.get(chipset & 0x0F, "inconnu"),
        "coprocessor": COPROCESSORS.get(chipset >> 4, "inconnu") if has_copro else None,
        "rom_size_code": h[0x27],
        "rom_size_declared": 0x400 << h[0x27] if h[0x27] < 0x10 else None,
        "rom_size_actual": rom.size,
        "ram_size_code": h[0x28],
        "ram_size_declared": (0x400 << h[0x28] if h[0x28] else 0) if h[0x28] < 0x10 else None,
        "region_code": h[0x29],
        "region": REGIONS.get(h[0x29], "inconnue"),
        "developer_code": h[0x2A],
        "version": h[0x2B],
        "checksum": checksum,
        "checksum_complement": complement,
        "checksum_computed": computed,
        "checksum_valid": computed == checksum and checksum ^ complement == 0xFFFF,
    }
