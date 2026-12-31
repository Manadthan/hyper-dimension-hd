"""Rapport d'exécution : reports/execution.md, execution.json et routines.csv (dossier ignoré par Git)."""
from __future__ import annotations

import csv
import json
import struct
from collections import Counter, defaultdict
from pathlib import Path

from disassembler.listing import hex24
from disassembler.system import SystemAnalysis
from gamedata.tables import GameTables
from snes.bus import MAIN

from . import facts
from .compare import blocks, compare
from .routines import Routine, routines
from .scenarios import FORCED
from .traces import CPU, Trace, read_watch, snapshots

MASTER_CLOCK = 21_477_272
COMMAND = 0x3020


def sa1_commands(folders: list[Path]) -> dict[int, dict]:
    """Durée de chaque commande : de l'écriture de $3020 par le S-CPU à sa remise à 0 par le SA-1."""
    out: dict[int, dict] = defaultdict(lambda: {"count": 0, "total": 0, "max": 0})
    for folder in folders:
        sent = None
        for w in read_watch(folder):
            if w.addr != COMMAND:
                continue
            if w.cpu == MAIN:
                sent = w
            elif sent is not None and w.value == 0:
                c, took = out[sent.value], w.clock - sent.clock
                c["count"], c["total"], c["max"] = c["count"] + 1, c["total"] + took, max(c["max"], took)
                sent = None
    return {k: {"count": v["count"], "mean_us": round(v["total"] / v["count"] / MASTER_CLOCK * 1e6),
                "max_us": round(v["max"] / MASTER_CLOCK * 1e6)} for k, v in sorted(out.items())}


def poked(folder: Path) -> set[int]:
    """Images où le scénario réécrit la mémoire : elles ne disent rien des règles du jeu."""
    lines = (folder / "scenario.txt").read_text(encoding="utf-8").splitlines()
    return {int(line.split()[1]) for line in lines if line.startswith("poke")}


def check_facts(folders: list[Path], tables: GameTables) -> dict[str, Counter]:
    total: dict[str, Counter] = defaultdict(Counter)
    for folder in folders:
        changed = poked(folder)
        images = [s for s in snapshots(folder) if s.frame not in changed]
        total["Déplacements"] += facts.check_movement(images)
        total["Dégâts"] += facts.check_damage(images, tables)
        total["Recharge"] += facts.check_charge(images)
        total["Graphismes"] += facts.check_images(images, tables)
    return dict(total)


def frames(folder: Path) -> int:
    """Numéro de la dernière image enregistrée."""
    raw = (folder / "snap.bin").read_bytes()
    size = 4 + 0x2000 + 0x800 + 0x2000
    return struct.unpack_from("<I", raw, len(raw) - size)[0] if raw else 0


def write_routines(rows: dict[tuple[str, int], Routine], a: SystemAnalysis, path: Path) -> None:
    info = {(n["cpu"], n["address"]): n for n in a.annotations.names}
    totals = Counter()
    for r in rows.values():
        totals[r.cpu] += r.cycles
    with path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["cpu", "adresse", "nom", "statut_nom", "domaine", "instructions", "observées", "appels",
                    "part_du_temps", "appelants_observés", "justification"])
        for r in sorted(rows.values(), key=lambda r: (r.cpu, r.address)):
            n = info.get((r.cpu, r.address), {})
            share = 100 * r.cycles / totals[r.cpu] if totals[r.cpu] else 0
            w.writerow([r.cpu, hex24(r.address), r.name, "nom de travail" if r.named else "automatique",
                        n.get("domain", ""), r.instructions, r.executed, r.calls, f"{share:.3f}",
                        " ".join(hex24(c) for c in sorted(r.callers)[:8]), n.get("why", "")])


def write_report(a: SystemAnalysis, folders: list[Path], out: Path) -> dict:
    trace = Trace()
    for folder in folders:
        trace.add(folder)
    result, rows = compare(a, trace), routines(a, trace)
    commands = sa1_commands(folders)
    checked = check_facts(folders, GameTables(a.rom))
    write_routines(rows, a, out / "routines.csv")
    length = {f.name: frames(f) for f in folders}
    doc = {
        "scenarios": length,
        "cpu": {cpu: {"static": c.static, "executed": c.executed, "confirmed": c.confirmed,
                      "unknown": [[hex24(x), hex24(y), n] for x, y, n in blocks(a, c.unknown)],
                      "width": [hex24(pc) for pc in sorted(c.width)],
                      "outside_rom": [hex24(pc) for pc in sorted(c.outside_rom)],
                      "indirect_jumps": c.jumps,
                      "unexpected_jumps": [[hex24(x), hex24(y)] for x, y in sorted(c.bad_jumps)]}
                for cpu, c in result.items()},
        "interrupts": [{"cpu": k[0], "kind": k[1], "target": hex24(k[2]), "count": v}
                       for k, v in sorted(trace.interrupts.items())],
        "sa1_commands": commands,
        "facts": {k: dict(v) for k, v in checked.items()},
    }
    (out / "execution.json").write_text(json.dumps(doc, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    (out / "execution.md").write_text(_markdown(doc, rows), encoding="utf-8")
    return doc


def _number(n: int) -> str:
    return f"{n:,}".replace(",", " ")


def _markdown(doc: dict, rows: dict[tuple[str, int], Routine]) -> str:
    total = sum(doc["scenarios"].values())
    text = ["# Rapport d'exécution", "",
            "Généré par `python3 -m tracing report` à partir des traces locales. Dérivé de la ROM : ne pas diffuser.", "",
            f"{len(doc['scenarios'])} scénarios, {_number(total)} images ({total / 60 / 60.1:.0f} minutes de jeu).", "",
            "## Code exécuté et analyse statique", "",
            "| Processeur | Instructions connues | Exécutées | Confirmées | Inconnues | Largeur différente | Hors ROM | Sauts indirects | Imprévus |",
            "|---|---|---|---|---|---|---|---|---|"]
    for cpu in CPU:
        c = doc["cpu"][cpu]
        text.append(f"| {cpu} | {_number(c['static'])} | {_number(c['executed'])} ({100 * c['executed'] / max(1, c['static']):.0f} %) "
                    f"| {_number(c['confirmed'])} | {sum(b[2] for b in c['unknown'])} | {len(c['width'])} | {len(c['outside_rom'])} "
                    f"| {c['indirect_jumps']} | {len(c['unexpected_jumps'])} |")
    text += ["", "Interruptions observées : " + ", ".join(f"{i['cpu']} {i['kind']} {i['target']} ({_number(i['count'])})"
                                                           for i in doc["interrupts"]) + ".", "",
             "## Commandes du SA-1", "", "| Commande | Envois | Durée moyenne | Durée maximale |", "|---|---|---|---|"]
    text += [f"| {k} | {_number(c['count'])} | {c['mean_us']} µs | {c['max_us']} µs |" for k, c in doc["sa1_commands"].items()]
    text += ["", "Une trame NTSC dure 16 639 µs.", "", "## Faits vérifiés sur les images enregistrées", "",
             "| Domaine | Constat | Nombre |", "|---|---|---|"]
    text += [f"| {k} | {what} | {_number(n)} |" for k, c in doc["facts"].items() for what, n in sorted(c.items())]
    for cpu in CPU:
        mine = sorted((r for r in rows.values() if r.cpu == cpu and r.cycles), key=lambda r: -r.cycles)
        whole = sum(r.cycles for r in mine) or 1
        text += ["", f"## Routines les plus coûteuses : {cpu}", "", "| Adresse | Nom | Temps | Appels |", "|---|---|---|---|"]
        text += [f"| {hex24(r.address)} | {r.name} | {100 * r.cycles / whole:.1f} % | {_number(r.calls)} |" for r in mine[:25]]
    forced = [n for n in doc["scenarios"] if n in FORCED]
    if forced:
        text += ["", f"Scénarios à mémoire modifiée (atteignent plus de code, mais ne sont pas des parties normales) : {', '.join(forced)}."]
    return "\n".join(text) + "\n"
