"""Écriture des rapports (JSON, CSV, Markdown) dans reports/, dossier ignoré par Git."""
from __future__ import annotations

import csv
import json
from collections import Counter
from pathlib import Path

from disassembler.listing import hex24, make_labels, write_listing
from disassembler.system import SystemAnalysis
from disassembler.tracer import DEDUCED, HYPOTHESIS, TRACED, CellSource
from gamedata.coverage import known_regions
from snes import registers
from snes.bus import CPUS, MAIN, SA1

from .regions import build_regions, data_references, dma_transfers, shared_iram

_HARDWARE = [
    # (cpu, début, fin, banques, contenu)
    (MAIN, "$0000-$1FFF", "$00-$3F, $80-$BF", "WRAM (8 premiers Kio)"),
    (MAIN, "$2100-$21FF", "$00-$3F, $80-$BF", "Registres PPU, APU, WRAM"),
    (MAIN, "$4000-$43FF", "$00-$3F, $80-$BF", "Registres CPU, manettes, DMA"),
    (MAIN, "$0000-$FFFF", "$7E-$7F", "WRAM (128 Kio)"),
    (MAIN, "$0000-$FFFF", "$40-$4F", "BW-RAM"),
    (SA1, "$0000-$07FF", "$00-$3F, $80-$BF", "I-RAM (2 Kio)"),
    (SA1, "$0000-$FFFF", "$40-$5F", "BW-RAM"),
    (SA1, "$0000-$FFFF", "$60-$6F", "BW-RAM vue comme bitmap 2 ou 4 bpp"),
    ("les deux", "$2200-$23FF", "$00-$3F, $80-$BF", "Registres SA-1"),
    ("les deux", "$3000-$37FF", "$00-$3F, $80-$BF", "I-RAM (2 Kio)"),
    ("les deux", "$6000-$7FFF", "$00-$3F, $80-$BF", "Fenêtre BW-RAM (BMAPS / BMAP)"),
    ("les deux", "$8000-$FFFF", "$00-$3F, $80-$BF", "ROM, vue par blocs de 32 Kio"),
    ("les deux", "$0000-$FFFF", "$C0-$FF", "ROM, vue linéaire par blocs de 1 Mio (CXB à FXB)"),
]


def _dump(path: Path, doc) -> None:
    path.write_text(json.dumps(doc, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")


def _with_hex(region: dict) -> dict:
    out = {"address": hex24(region["address"]), "rom_start": f"0x{region['rom_start']:06X}",
           "rom_end": f"0x{region['rom_end']:06X}"}
    return out | {k: v for k, v in region.items() if k not in out}


def write_identity(info: dict, out: Path) -> None:
    out.mkdir(parents=True, exist_ok=True)
    _dump(out / "rom_info.json", info)


def write_all(a: SystemAnalysis, info: dict, out: Path) -> dict:
    write_identity(info, out)
    known = known_regions(a.rom) if a.annotations.names else []    # adresses valables pour cette seule version
    code, data = build_regions(a, known)
    unresolved = [{"cpu": cpu, "address": hex24(pc), "reason": reason, "level": level}
                  for cpu, t in a.tracers.items() for (pc, reason), level in sorted(t.unresolved.items())]
    summary = _summary(a, code, data, unresolved)
    _dump(out / "code_regions.json", {"summary": summary, "regions": [_with_hex(r) for r in code]})
    _dump(out / "data_regions.json", {"regions": [_with_hex(r) for r in data],
                                      "referenced_from_code": [r | {"address": hex24(r["address"])} for r in data_references(a)]})
    _dump(out / "interrupt_vectors.json", _vectors(a))
    _dump(out / "memory_map.json", _memory_map(a, code, data, summary))
    _dump(out / "coprocessor.json", _coprocessor(a))
    _dump(out / "dispatch_tables.json", _tables(a))
    _dump(out / "unresolved.json", unresolved)
    _symbols(a, out / "symbols.csv")
    (out / "memory_map.md").write_text(_memory_map_md(a, code, data, summary), encoding="utf-8")
    (out / "report.md").write_text(_report_md(a, info, summary, unresolved), encoding="utf-8")
    disasm = out / "disasm"
    disasm.mkdir(exist_ok=True)
    write_listing(a, MAIN, disasm / "main_cpu.asm")
    write_listing(a, SA1, disasm / "sa1_cpu.asm")
    return summary


def _summary(a: SystemAnalysis, code, data, unresolved) -> dict:
    cpus = {}
    for cpu, t in a.tracers.items():
        levels = Counter(t.confidence.values())
        cpus[cpu] = {"instructions": len(t.sizes), "by_confidence": {k: levels[k] for k in (TRACED, DEDUCED, HYPOTHESIS)},
                     "functions": len(t.functions), "pointer_tables": len(t.tables),
                     "tables_with_uncertain_end": sum(not v["exact"] for v in t.tables.values()),
                     "width_conflicts": [hex24(p) for p in t.width_conflicts()],
                     "overlaps": [f"{hex24(p)}/{hex24(q)}" for p, q in t.overlaps()]}
    kinds = Counter()
    for r in data:
        kinds[r["kind"]] += r["size"]
    return {"cpus": cpus, "bytes": {"code": sum(r["size"] for r in code), **kinds}, "rom_size": a.rom.size,
            "unresolved": len(unresolved)}


def _vectors(a: SystemAnalysis) -> dict:
    static = [{"mode": mode, "name": name, "address": hex24(addr), "in_rom": a.bus.rom_offset(addr) is not None,
               "note": a.skipped_vectors.get(f"{name} ({mode})")}
              for mode, table in a.header.vectors.items() for name, addr in table.items()]
    dynamic = [{"cpu": v.cpu, "name": v.name, "register": f"${v.register:04X}", "address": hex24(v.address),
                "written_by": v.written_by, "written_at": [hex24(p) for p in sorted(v.written_at)]} for v in a.dynamic_vectors]
    return {"rom_vectors": static, "sa1_register_vectors": dynamic}


def _coprocessor(a: SystemAnalysis) -> dict:
    regs: dict[str, dict] = {}
    for cpu, accesses in a.accesses.items():
        for acc in accesses:
            if acc.addr is None:
                continue
            loc = a.bus.resolve(cpu, acc.addr)
            if loc.kind == "mmio" and 0x2200 <= loc.offset < 0x2400:
                e = regs.setdefault(f"${loc.offset:04X}", {"name": registers.name(loc.offset)})
                e.setdefault(f"{cpu} {'write' if acc.write else 'read'}", []).append(hex24(acc.pc))
    return {"super_mmc_writes": [{"register": registers.name(r), "at": hex24(pc), "value": v}
                                 for r, w in sorted(a.mmc_writes.items()) for pc, v in w.items()],
            "sa1_registers_used": dict(sorted(regs.items())),
            "iram_cells_used_by_both": [c | {"address": f"${c['address']:04X}"} for c in shared_iram(a)]}


def _tables(a: SystemAnalysis) -> list[dict]:
    return [{"cpu": cpu, "address": hex24(addr), "entry_width": v["width"], "entries": len(v["entries"]),
             "null_entries": v["entries"].count(None), "distinct_targets": len(set(v["entries"]) - {None}),
             "exact_end": v["exact"], "annotated": v["annotated"], "confidence": v["confidence"],
             "used_at": [hex24(p) for p in sorted(v["sites"])],
             "targets": [None if t is None else hex24(t) for t in v["entries"]]}
            for cpu, t in a.tracers.items() for addr, v in sorted(t.tables.items())]


def _memory_map(a: SystemAnalysis, code, data, summary) -> dict:
    return {"hardware": [dict(zip(("cpu", "addresses", "banks", "content"), row)) for row in _HARDWARE],
            "super_mmc": [f"${r:02X}" for r in a.bus.mmc], "summary": summary, "rom_banks": _banks(a, code, data),
            "dma_with_constant_source": [t | {"pc": hex24(t["pc"]), "source": hex24(t["source"]),
                                              "destination": registers.name(t["destination"])} for t in dma_transfers(a)]}


def _banks(a: SystemAnalysis, code, data) -> list[dict]:
    banks = [Counter() for _ in range(a.rom.size >> 15)]
    for r in code + data:
        kind = r.get("kind") or f"code {r['cpu']}"
        pos = r["rom_start"]
        while pos <= r["rom_end"]:
            end = min(r["rom_end"], pos | 0x7FFF)
            banks[pos >> 15][kind] += end - pos + 1
            pos = end + 1
    return [{"bank": f"${a.bus.canonical(i << 15) >> 16:02X}", "rom_offset": f"0x{i << 15:06X}", "bytes": dict(c)}
            for i, c in enumerate(banks)]


def _symbols(a: SystemAnalysis, path: Path) -> None:
    justified = {(n["cpu"], n["address"]) for n in a.annotations.names}
    with path.open("w", newline="", encoding="utf-8") as f:
        w = csv.writer(f)
        w.writerow(["cpu", "adresse", "offset_rom", "nom", "statut_nom", "type", "appels", "confiance"])
        for cpu in CPUS:
            t = a.tracers[cpu]
            for addr, name in sorted(make_labels(a, cpu).items()):
                fn = t.functions.get(addr)
                named = (cpu, addr) in justified
                if fn is None and not named:
                    continue
                w.writerow([cpu, hex24(addr), f"0x{a.bus.rom_offset(addr):06X}", name,
                            "nom de travail" if named else "automatique",
                            ", ".join(sorted(fn.kinds)) if fn else "étiquette", len(fn.callers) if fn else "",
                            fn.confidence if fn else t.confidence[addr]])


def _pct(n: int, total: int) -> str:
    return f"{100 * n / total:.2f} %"


def _memory_map_md(a: SystemAnalysis, code, data, summary) -> str:
    L = ["# Carte mémoire de la ROM analysée", "", "Rapport généré ; ne pas modifier à la main.", "",
         "## Espace d'adressage", "", "| CPU | Adresses | Banques | Contenu |", "|---|---|---|---|"]
    L += [f"| {c} | {ad} | {b} | {t} |" for c, ad, b, t in _HARDWARE]
    total = summary["rom_size"]
    L += ["", "## Répartition de la ROM", "", "| Contenu | Octets | Part |", "|---|---:|---:|"]
    names = {"code": "Code", "pointer_table": "Tables de pointeurs", "header": "En-tête et vecteurs",
             "fill": f"Remplissage (≥ 256 octets identiques)", "unknown": "Non identifié", "table": "Tables de données"}
    L += [f"| {names.get(k, k.capitalize())} | {v:,} | {_pct(v, total)} |".replace(",", " ")
          for k, v in sorted(summary["bytes"].items(), key=lambda item: -item[1])]
    L += ["", "## Banques contenant du code", "", "| Banque | Offset ROM | S-CPU | SA-1 | Partagé | Tables | Inconnu |",
          "|---|---|---:|---:|---:|---:|---:|"]
    for b in _banks(a, code, data):
        c = b["bytes"]
        if any(k.startswith("code") for k in c):
            L.append(f"| {b['bank']} | {b['rom_offset']} | " + " | ".join(
                str(c.get(k, 0)) for k in ("code S-CPU", "code SA-1", "code partagé", "pointer_table", "unknown")) + " |")
    return "\n".join(L) + "\n"


def _report_md(a: SystemAnalysis, info: dict, s: dict, unresolved) -> str:
    h, known = info["header"], info["known_dump"]
    ident = (f"identique au dump « {known['name']} » de la base No-Intro" if known else "**inconnue** de la base de référence")
    L = ["# Rapport d'analyse", "", "Rapport généré à partir de la ROM locale ; ne pas modifier à la main.", "",
         "## Identification", "",
         f"- Fichier : `{info['file']}`, {info['size']} octets ({info['size_mbit']:g} Mbit), "
         f"{'avec' if info['copier_header'] else 'sans'} en-tête de copieur",
         f"- Image {ident}"]
    L += [f"- {k.upper()} : `{v}`" for k, v in info["hashes"].items()]
    L += [f"- Titre interne : `{h['title']}`, code jeu `{h['game_code']}`, région {h['region']}, version 1.{h['version']}",
          f"- Mapping `${h['map_mode']:02X}` ({h['map_mode_name']}), puces `${h['chipset']:02X}` ({h['chipset_content']}, "
          f"coprocesseur {h['coprocessor']})",
          f"- RAM déclarée : {h['ram_size_declared']} octets ; ROM déclarée : {h['rom_size_declared']} octets "
          f"(arrondi supérieur à une puissance de 2)",
          f"- Somme de contrôle : déclarée `${h['checksum']:04X}`, calculée `${h['checksum_computed']:04X}` "
          f"({'valide' if h['checksum_valid'] else 'INVALIDE'})",
          "", "## Vecteurs", "", "| Origine | Vecteur | Cible | Remarque |", "|---|---|---|---|"]
    v = _vectors(a)
    L += [f"| ROM ({x['mode']}) | {x['name']} | {x['address']} | {x['note'] or ''} |" for x in v["rom_vectors"]]
    L += [f"| {x['register']} | {x['cpu']} {x['name']} | {x['address']} | écrit par {x['written_by']} en "
          f"{', '.join(x['written_at'])} |" for x in v["sa1_register_vectors"]]
    L += ["", "## Code suivi", "", "| | S-CPU | SA-1 |", "|---|---:|---:|"]
    m, c = s["cpus"][MAIN], s["cpus"][SA1]
    rows = [("Instructions", m["instructions"], c["instructions"])]
    rows += [(f"… confiance « {k} »", m["by_confidence"][k], c["by_confidence"][k]) for k in (TRACED, DEDUCED, HYPOTHESIS)]
    rows += [("Points d'entrée de routines", m["functions"], c["functions"]),
             ("Tables de pointeurs", m["pointer_tables"], c["pointer_tables"]),
             ("… dont la fin est incertaine", m["tables_with_uncertain_end"], c["tables_with_uncertain_end"]),
             ("Conflits de largeur M/X", len(m["width_conflicts"]), len(c["width_conflicts"])),
             ("Instructions chevauchantes", len(m["overlaps"]), len(c["overlaps"]))]
    L += [f"| {n} | {x} | {y} |" for n, x, y in rows]
    L += ["", f"Le code représente {s['bytes']['code']} octets, soit {_pct(s['bytes']['code'], s['rom_size'])} de la ROM.",
          "", "## Points non résolus", ""]
    L += [f"- {u['cpu']} {u['address']} : {u['reason']} [{u['level']}]" for u in unresolved] or ["Aucun."]
    empty = [f"{cpu} {hex24(d.pc)}" for cpu, t in a.tracers.items() for d in t.dispatches.values()
             if not d.targets and isinstance(d.source, CellSource)]
    if empty:
        L += ["", "Sauts par pointeur sans cible connue : " + ", ".join(empty)]
    return "\n".join(L) + "\n"
