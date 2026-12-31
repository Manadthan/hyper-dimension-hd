# Hyper Dimension HD — projet de décompilation

Reconstruction progressive du moteur de *Dragon Ball Z: Hyper Dimension* (Super Famicom, 1996), en vue d'un
portage natif Android avec un mode Classic fidèle et un mode HD Pixel Art.

**État : phase 4 (décompilation), en cours.** 1 140 routines du jeu sont écrites en C et comparées à l'original : le
combat, avec l'ordinateur, les décors et l'envoi du son, soit 73 % du code. Il n'y a pas encore de jeu jouable.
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

Pour extraire et regarder les ressources, sur votre machine uniquement :

```bash
PYTHONPATH=tools python3 -m asset_extractor      # quelques secondes ; écrit dans assets/classic, ignoré par Git
xdg-open assets/classic/visionneuse.html         # animations, rectangles, décors, écrans, textes, sons
xdg-open assets/classic/apercu_hd.html           # scène en écran large, Classic et HD côte à côte
PYTHONPATH=tools python3 -m animation_editor     # après avoir déposé un dessin dans assets/hd
```

Pour comparer l'analyse au jeu réel :

```bash
sudo apt install clang                      # ou g++, déjà installé
scripts/bootstrap_tracer.sh                 # une fois, 3 à 4 minutes : cœur de Mesen 2 (GPLv3)
export PYTHONPATH=tools
python3 -m tracing list                     # scénarios disponibles
python3 -m tracing run controlled --shots 100   # environ 30 secondes, captures toutes les 100 images
python3 -m tracing run                      # tous les scénarios, environ 10 minutes sur 4 cœurs
python3 -m tracing report                   # reports/execution.md et routines.csv
```

Pour comparer le code C à l'original (après `cmake --build build` et `scripts/bootstrap_tracer.sh`) :

```bash
PYTHONPATH=tools python3 -m verification.decomp           # 1 à 2 minutes ; 3 la première fois. reports/decompilation.md
PYTHONPATH=tools python3 -m verification.decomp tour      # 175 combats de plus, techniques de chaque personnage
PYTHONPATH=tools python3 -m verification.mutate 36 5      # le contrôle voit-il des fautes glissées dans le C ? 1 à 4 minutes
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
| Exécutées pendant 59 minutes de jeu | 28 579 | 2 938 |
| Exécutées mais inconnues de l'analyse | 0 | 0 |

| Code C comparé à l'original | |
|---|---:|
| Routines reconstruites | 1 140 |
| Appels réels comparés, sans écart | 12 746 662 |
| Variantes de ces appels, sans écart | 7 002 015 |
| Trames de combat identiques avec le code C | 77 053, puis 437 500 dans le tour des techniques |

Détails : [decompilation.md](docs/decompilation.md) (code reconstruit, contrôles, trous), [reverse_engineering.md](docs/reverse_engineering.md) (méthode, résultats, limites),
[architecture.md](docs/architecture.md) (rôle des deux processeurs, commandes du SA-1),
[memory_map.md](docs/memory_map.md), [gameplay.md](docs/gameplay.md) (combattants, états, dégâts, décors),
[graphics_pipeline.md](docs/graphics_pipeline.md), [audio.md](docs/audio.md),
[asset_formats.md](docs/asset_formats.md) (fichiers extraits).

| Ressources extraites | Nombre |
|---|---:|
| Images de combattants | 1 954 |
| Scripts d'animation | 2 560 |
| Images d'objets | 705 |
| Décors, tous comparés au jeu en marche | 18 |
| Écrans recomposés, dont 6 jamais observés | 21 |
| Messages, rendus en images | 122 |
| Musiques, effets, voix | 20, 111, 46 |

Avec le code et le remplissage, 96 % de la ROM sont identifiés.

Les règles relevées expliquent, à l'unité près, les 595 pertes de ki observées. Les 1 952 images de combattants
décompressées par nos outils sont identiques à celles du jeu.

« Réassemblé à l'identique » concerne le désassemblage. Cela ne veut pas dire que les fonctions sont comprises ou
décompilées : seules celles de [decompilation.md](docs/decompilation.md) le sont.

## Règles du dépôt

- Aucune ROM ni donnée extraite dans Git : `.gitignore` et `tests/regression/test_repository.py` y veillent.
- Un fait publié dans `docs/` est vérifiable par un test ou par une adresse ; le reste est marqué « hypothèse ».
- Les noms de routines sont des noms de travail, pas des symboles d'origine.

Projet non officiel, sans lien avec les ayants droit. La licence du dépôt ne couvre que son propre code ;
`tools/tracing/mesen_hook.patch` suit celle de Mesen (GPLv3).
