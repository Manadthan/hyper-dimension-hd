# Architecture

## Modules existants

```
tools/snes            image ROM, en-tête, bus mémoire, registres        (aucune dépendance interne)
tools/disassembler    opcodes, traceur à deux CPU, annotations, listing  -> snes
tools/verification    réassemblage et comparaison binaire                -> disassembler, snes
tools/rom_analyzer    ligne de commande et rapports                      -> tous les précédents
decomp/memory         bus SA-1 en C11, sans dépendance à la plateforme
decomp/annotations.json   entrées, tables et noms justifiés un par un
```

Les dépendances vont dans un seul sens. `tools/snes` et `tools/verification` s'ajoutent à l'arborescence du cahier des
charges : le premier évite un cycle entre l'analyseur et le désassembleur. Les outils Python n'utilisent que la
bibliothèque standard ; `pytest` ne sert qu'aux tests.

## Modules réservés

`engine/`, `platform/`, `mods/`, `assets/` et les autres dossiers de `decomp/` et de `tools/` sont vides à dessein.
Leur conception dépend de structures de données qui restent à documenter (phases 2 à 4).

Règle prévue pour la suite : `engine/` ne connaîtra ni Android ni les outils ; `platform/` dépendra de `engine/`,
jamais l'inverse ; le mode HD lira les états du moteur Classic sans les modifier.

## Tests

| Dossier | Contrôle |
|---|---|
| `tests/cpu` | 256 opcodes × M/X contre asar et ca65 ; bus Python contre bus C sur 24 bits, puis contre asar |
| `tests/sa1` | Traceur sur programmes fabriqués, puis sur 4 programmes SA-1 libres dont les symboles sont connus |
| `tests/regression` | Faits établis sur la vraie ROM (ignorés sans elle) ; absence de ROM dans Git |
