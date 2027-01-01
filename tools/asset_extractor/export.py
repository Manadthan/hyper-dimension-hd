"""Écrit les ressources du jeu dans des formats ouverts : PNG indexés, WAV, SPC et JSON (docs/asset_formats.md).

Rien n'est retouché : une image garde les indices de couleur d'origine et n'est ni lissée ni remise à l'échelle.
"""
from __future__ import annotations

import json
import re
from pathlib import Path

from gamedata import sound
from gamedata.animation import (Attributes, Beam, Command, End, Flags, Frame, Offset, OpponentImages, Sound, Spawn, Voice,
                                Wait)
from gamedata.graphics import BOX_ROLES, STAGE_COUNT, Piece, compose
from gamedata.objects import COMMON, ObjectTables, spawned
from gamedata.screens import LAYERS, SHEETS, UNSEEN_LAYERS, ScreenTables
from gamedata.sound import SoundTables
from gamedata.stages import StageTables
from gamedata.tables import CHARACTERS
from gamedata.text import MESSAGE_COUNT, QUOTE_BASE, TextTables
from snes.brr import decode, wav
from snes.graphics import Image, rgb, tile
from snes.rom import RomImage

ANIMATION_STATES = 256
CANVAS, ORIGIN = (512, 512), (256, 256)
_PALETTES = 400
_NOTE = 36                              # do de référence pour écouter un échantillon
_SAMPLE_RATE = 32000


def slug(name: str) -> str:
    return re.sub(r"[^a-z0-9]+", "_", name.lower()).strip("_")


def write_json(path: Path, value: object) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")


def _png(path: Path, image: Image, palette: list[int]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(image.png(palette))


def _hex(palette: list[int]) -> list[str]:
    return ["#%02x%02x%02x" % rgb(c) for c in palette]


def _sprite(path: Path, pieces: list[Piece], tiles: dict[int, bytes], palette: list[int]) -> dict:
    """Écrit l'image réduite à ses pixels visibles ; `ancre` est le point d'ancrage dans cette image."""
    image = compose(pieces, tiles, ORIGIN, CANVAS)
    bounds = image.bounds()
    if bounds is None:
        return {}
    left, top, right, bottom = bounds
    _png(path, image.crop(left, top, right - left, bottom - top), palette)
    return {"fichier": path.name, "taille": [right - left, bottom - top], "ancre": [ORIGIN[0] - left, ORIGIN[1] - top]}


def command(c: Command, opponents: list[list[int | None]]) -> dict:
    """Commande d'animation en JSON ; `type` reprend les noms de docs/asset_formats.md."""
    match c:
        case Frame():
            return {"type": "image", "duree": c.duration, "image": c.image}
        case Wait():
            return {"type": "attente", "signal": c.signal, "image": c.image}
        case Attributes():
            return {"type": "retournement", "valeur": c.flip}
        case Offset():
            return {"type": "decalage", "x": c.x, "y": c.y}
        case Flags():
            return {"type": "drapeaux", "valeur": c.value}
        case Spawn():
            o = spawned(c.data)
            return {"type": "objet", "ordre": c.order, "genre": o.kind, "suite": o.sequence, "image": o.frame, "x": o.x, "y": o.y,
                    "vitesse": [o.speed_x, o.speed_y], "octets": c.data.hex()}
        case Beam():
            return {"type": "rayon", "ordre": c.order, "genre": c.kind, "x": c.x, "y": c.y, "a": c.a, "b": c.b}
        case Sound():
            return {"type": "son", "ordre": c.order, "numero": c.number}
        case Voice():
            return {"type": "voix", "ordre": c.order, "numero": c.number}
        case OpponentImages():
            return {"type": "images_adversaire", "par_adversaire": opponents}
        case End():
            return {"type": "fin", "boucle": c.loops}
    raise TypeError(c)


def animation(t: ObjectTables, character: int, state: int) -> list[dict]:
    opponents = t.opponent_images(character, state)
    return [command(c, opponents) for c in t.animation(character, state)]


def fighter(rom: RomImage, out: Path, character: int) -> dict:
    t, name = ObjectTables(rom), CHARACTERS[character]
    folder = out / "combattants" / slug(name)
    numbers = [t.fighter_palette(character, stage) for stage in range(STAGE_COUNT)]
    palette, images = t.palette(numbers[0]), []
    for number in range(t.fighter_image_count(character)):
        entry: dict = {"numero": number, "ressource": t.fighter_resource(character, number)}
        pieces, data = t.fighter_pieces(character, number), t.fighter_tiles(character, number)
        if pieces and data:
            entry |= _sprite(folder / "images" / f"{number:03}.png", pieces, {0: data}, palette)
        entry["rectangles"] = [[role, *box] for role, box in zip(BOX_ROLES, t.fighter_boxes(character, number)) if box]
        entry["ombre"] = t.has_shadow(character, number)
        images.append(entry)
    shadows = []
    for size, address in enumerate(t.shadows(character)):
        tiles = {0: t.resource_data(t.word(0x01848B + 2 * character))}
        shadows.append(_sprite(folder / "ombres" / f"{size}.png", t.pieces(address) or [], tiles, palette))
    portraits = []
    for second in (False, True):
        image, colors = ScreenTables(rom).portrait(character, second)
        _png(folder / f"portrait_{int(second) + 1}.png", image, colors)
        portraits.append(f"portrait_{int(second) + 1}.png")
    write_json(folder / "combattant.json", {
        "nom": name, "numero": character, "images": images, "ombres": shadows, "portraits": portraits,
        "palettes": {"par_decor": numbers, "couleurs": {n: _hex(t.palette(n)) for v in sorted(set(numbers)) for n in (v, v + 1)}},
        "animations": [animation(t, character, state) for state in range(ANIMATION_STATES)],
    })
    return {"images": sum("fichier" in i for i in images), "animations": ANIMATION_STATES}


def objects(rom: RomImage, out: Path) -> dict:
    t, folder, kinds, count = ObjectTables(rom), out / "objets", [], 0
    for kind in range(COMMON + 1):
        sequences = []
        for sequence, addresses in enumerate(t.sequences(kind)):
            number, tiles, frames = t.object_palette(kind, sequence), t.tiles(kind, sequence), []
            colors = t.palette(t.fighter_palette(kind if kind < COMMON else 0, 0) if number is None else number)
            for i, address in enumerate(addresses):
                path = folder / f"{kind:02}" / f"{sequence:02}_{i:02}.png"
                frames.append(_sprite(path, t.pieces(address) or [], tiles, colors))
            count += sum(bool(f) for f in frames)
            sequences.append({"palette": "combattant" if number is None else number, "images": frames})
        kinds.append({"genre": kind, "nom": CHARACTERS[kind] if kind < COMMON else "communs", "suites": sequences})
    write_json(folder / "objets.json", kinds)
    return {"images_objets": count}


def stages(rom: RomImage, out: Path) -> dict:
    t, folder, entries = StageTables(rom), out / "decors", []
    for number in range(STAGE_COUNT):
        picture = t.stage_picture(number)
        for name, image in picture.layers.items():
            _png(folder / f"{number:02}_{name}.png", image, picture.palette)
        s = picture.stage
        entries.append({"numero": number, "carte": f"${s.map:06X}", "animees": t.turning_colors(number), "mode": s.mode, "routine": s.routine, "ressource": s.resource, "palette": s.palette,
                        "plans": {name: f"{number:02}_{name}.png" for name in picture.layers}})
    write_json(folder / "decors.json", entries)
    return {"decors": STAGE_COUNT}


def _sheet(data: bytes, bpp: int) -> Image:
    """Planche de 16 tuiles de large, dans l'ordre de la mémoire vidéo."""
    count = len(data) // (8 * bpp)
    image = Image(128, 8 * -(-count // 16))
    for i in range(count):
        image.draw(tile(data, i, bpp), 8 * (i % 16), 8 * (i // 16))
    return image


def screens(rom: RomImage, out: Path) -> dict:
    t, folder = ScreenTables(rom), out / "ecrans"
    for sheet in SHEETS:
        step = 1 << sheet.bpp
        colors = t.palette(sheet.palette)[sheet.row * step:]
        _png(folder / "planches" / f"{sheet.name}.png", _sheet(t.lzss(sheet.address), sheet.bpp), colors)
    for layer in LAYERS:
        _png(folder / "plans" / f"{layer.name}.png", *t.layer(layer))
    _png(folder / "planches" / "combat_jauges.png", _sheet(t.resource_data(15), 2), t.palette(15))
    write_json(folder / "ecrans.json", {
        "planches": [{"nom": s.name, "adresse": f"{s.address:06X}", "bits": s.bpp, "palette": s.palette, "ligne": s.row} for s in SHEETS],
        "plans": [{"nom": x.name, "carte": f"{x.map:06X}", "bits": x.bpp, "observe": x.name not in UNSEEN_LAYERS}
                  for x in LAYERS]})
    write_json(out / "palettes.json", [_hex(t.palette(n)) for n in range(_PALETTES)])
    return {"planches": len(SHEETS) + 1, "plans": len(LAYERS), "palettes": _PALETTES}


def texts(rom: RomImage, out: Path) -> dict:
    t, folder, entries = TextTables(rom), out / "textes", []
    colors = t.palette(57)
    for number in range(MESSAGE_COUNT):
        message = t.message(number)
        files = []
        for i, page in enumerate(message.pages):
            files.append(f"{number:03}_{i}.png")
            _png(folder / files[-1], t.page(page, message.columns), colors)
        entries.append({"numero": number, "colonnes": message.columns, "glyphes": message.pages, "images": files,
                        "mots": t.message_words(number)})
    write_json(folder / "textes.json", {"messages": entries, "victoires": [
        [t.quote(a, b) for b in range(len(CHARACTERS))] for a in range(len(CHARACTERS))], "premiere_victoire": QUOTE_BASE})
    return {"messages": MESSAGE_COUNT}


def _sample(path: Path, data: bytes, rate: float) -> dict:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(wav(decode(data), round(rate)))
    return {"fichier": path.name, "cadence": round(rate), "valeurs": len(data) // 9 * 16}


def sounds(rom: RomImage, out: Path) -> dict:
    t, folder = SoundTables(rom), out / "audio"
    banks, count = {}, 0

    def instruments(memory: bytes, numbers: range, name: str) -> list[dict]:
        entries = []
        for number in numbers:
            i = sound.instrument(memory, number)
            data, loop = sound.sample(memory, i.sample)
            entry = {"instrument": number, "echantillon": i.sample, "adsr": [i.adsr1, i.adsr2], "gain": i.gain, "hauteur": i.pitch}
            entry |= _sample(folder / "echantillons" / f"{name}_{number:02}.wav", data,
                             sound.pitch(memory, _NOTE, i.pitch) / 0x1000 * _SAMPLE_RATE)
            entries.append(entry | ({"boucle": loop // 9 * 16} if data[-9] & 2 else {}))
        return entries

    for bank, song in ((2, 1), (4, 6)):              # premier morceau qui utilise chaque banque
        memory = t.memory(song)
        assert t.song_bank(song) == bank
        banks[f"banque_{bank}"] = instruments(memory, range(9), f"banque{bank}")
    banks["effets"] = instruments(memory, range(20, 26), "effets")
    for character, name in enumerate(CHARACTERS):
        banks[slug(name)] = instruments(t.memory(1, (character,)), range(30, 32), slug(name))
    write_json(folder / "echantillons.json", banks)
    count += sum(map(len, banks.values()))

    memory = t.memory(1)
    play = next(e for e in next(iter(sound.effect(memory, sound.VOICE_EFFECT).values())) if e.kind == "note")
    rate = sound.pitch(memory, play.value, sound.instrument(memory, 38).pitch) / 0x1000 * _SAMPLE_RATE
    voices = [_sample(folder / "voix" / f"{n:02}.wav", t.voice(n), rate) for n in range(sound.VOICE_COUNT)]
    write_json(folder / "voix.json", voices)

    def events(tracks: dict) -> dict:
        return {f"{a:04X}": [[e.kind, e.value, e.ticks, e.gate, e.velocity] if e.ticks else [e.kind, *e.data] for e in track]
                for a, track in tracks.items()}

    (folder / "pilote_spc700.asm").write_text(sound.driver_source(memory)[0], encoding="utf-8")
    effects = (sound.word(memory, sound.EFFECT_POINTERS) - sound.EFFECT_POINTERS) // 2
    write_json(folder / "effets.json", {n: events(sound.effect(memory, n)) for n in range(1, effects + 1)})
    for number in range(1, sound.SONG_COUNT):
        memory = t.memory(number)
        song = sound.song(memory)
        (folder / "musiques").mkdir(parents=True, exist_ok=True)
        (folder / "musiques" / f"{number:02}.spc").write_bytes(sound.spc_file(memory, f"HDHD {number:02}"))
        write_json(folder / "musiques" / f"{number:02}.json", {
            "banque": t.song_bank(number), "ordre": song.order, "motifs": [[f"{a:04X}" for a in p] for p in song.patterns],
            "pistes": events(song.tracks)})
    return {"echantillons": count, "voix": len(voices), "effets": effects, "musiques": sound.SONG_COUNT - 1}
