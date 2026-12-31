# Hyper Dimension HD — projet de décompilation

Reconstruction progressive du moteur de *Dragon Ball Z: Hyper Dimension* (Super Famicom, 1996), en vue d'un
portage natif Android avec un mode Classic fidèle et un mode HD Pixel Art.

**État : phase 1 (ROM Analyzer).** Il n'y a pas encore de jeu jouable, ni de fonction reconstruite en C.
Ce dépôt ne contient ni ROM, ni graphismes, ni sons, ni désassemblage du jeu : vous devez fournir votre propre ROM.

## Démarrage (Ubuntu 24.04)

```bash
sudo apt install git cmake ninja-build gcc g++ python3 python3-pytest cc65
scripts/check_env.sh          # outils présents ou manquants
scripts/bootstrap_tools.sh    # facultatif : construit asar et des ROM de test libres dans .tools/

cp /chemin/vers/votre/rom.sfc rom/    # ROM japonaise ; dossier ignoré par Git
scripts/analyze.sh            # identification, analyse, rapports dans reports/
scripts/analyze.sh verify     # réassemble le code trouvé et le compare à la ROM

cmake -S . -B build -G Ninja && cmake --build build
ctest --test-dir build -j4 --output-on-failure
```

Autres commandes : `scripts/analyze.sh identify` et `scripts/analyze.sh compare autre.sfc`. La ROM peut aussi être
indiquée par `--rom` ou par la variable `HDHD_ROM`. Sans ROM, tout compile et les tests qui en dépendent sont ignorés.

## Résultats obtenus sur la ROM de référence

| Mesure | S-CPU | SA-1 |
|---|---:|---:|
| Instructions suivies | 52 823 | 5 100 |
| Réassemblées à l'identique | 52 823 | 5 100 |
| Points d'entrée de routines | 557 | 61 |
| Tables de pointeurs, toutes à fin démontrée | 333 | 13 |
| Points non résolus | 7 | 0 |

Détails : [reverse_engineering.md](docs/reverse_engineering.md) (méthode, résultats, limites),
[memory_map.md](docs/memory_map.md), [gameplay.md](docs/gameplay.md), [architecture.md](docs/architecture.md).

« Réassemblé à l'identique » concerne le désassemblage. Cela ne veut pas dire que les fonctions sont comprises ou décompilées.

## Règles du dépôt

- Aucune ROM ni donnée extraite dans Git : `.gitignore` et `tests/regression/test_repository.py` y veillent.
- Un fait publié dans `docs/` est vérifiable par un test ou par une adresse ; le reste est marqué « hypothèse ».
- Les noms de routines sont des noms de travail, pas des symboles d'origine.

Projet non officiel, sans lien avec les ayants droit. La licence du dépôt ne couvre que son propre code.
