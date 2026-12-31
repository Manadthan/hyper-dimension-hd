# Rétro-ingénierie : méthode et résultats

## Méthode

Le traceur part des vecteurs et suit le code comme le ferait le processeur, en propageant les constantes et les
drapeaux E/M/X, dont dépend la taille des instructions. Il ne balaie pas la ROM à l'aveugle. Le SA-1 n'a pas de
vecteurs en ROM : son point d'entrée est trouvé en relevant ce que le S-CPU écrit dans `$2203-$2208`.

Chaque instruction porte un niveau de confiance :

| Niveau | Signification |
|---|---|
| tracé | Atteinte depuis un vecteur par des branchements entièrement résolus |
| déduit | Passe par un pointeur en RAM aux écritures connues, une table à fin démontrée ou une annotation justifiée |
| hypothèse | Repose sur une supposition ; aucune instruction du jeu n'est à ce niveau |

La fin d'une table est « démontrée » si la lecture s'arrête exactement sur du code : une cible de la table, ou du code
déjà atteint. Les autres cas exigent une annotation dans `decomp/annotations.json`, avec sa justification.

## Contrôles

1. **Correspondance binaire** : les 57 923 instructions, réassemblées par asar, redonnent les octets de la ROM.
2. **Table d'opcodes** : vérifiée par deux assembleurs indépendants, pour les 256 opcodes et les 4 états M/X.
3. **Vérité terrain** : sur 4 programmes SA-1 libres, toutes les routines prouvées correspondent à des étiquettes du
   source.
4. **Cohérence** : un seul conflit de largeur et 7 instructions chevauchantes sur l'ensemble du jeu.
5. **Exécution** : le jeu réel n'exécute que du code prévu par l'analyse (section suivante).

Le premier contrôle prouve que le désassemblage est exact, pas que la fonction est comprise.

### Traces d'exécution

`hd_trace` joue la ROM dans le cœur de Mesen 2, sans écran, avec quatre points d'observation ajoutés. Il enregistre
chaque instruction exécutée par les deux processeurs, les sauts indirects, les accès mémoire, les DMA et l'état du jeu
à chaque trame. Les appuis viennent de scénarios écrits dans `tools/tracing/scenarios.py` ; une même partie donne
toujours les mêmes fichiers, à l'octet près.

26 scénarios, soit 59 minutes de jeu : introduction, menus, options, entraînement, histoire, tournoi, et des versus où
chaque personnage joue au sol et en vol.

| | S-CPU | SA-1 |
|---|---:|---:|
| Instructions connues par l'analyse | 52 823 | 5 100 |
| Exécutées | 28 579 (54 %) | 2 938 (58 %) |
| Prévues par l'analyse, avec la même largeur de registres | 28 579 | 2 938 |
| Inconnues, ou exécutées hors de la ROM | 0 | 0 |
| Sauts indirects distincts observés, tous vers une cible prévue | 814 | 27 |

- Ce contrôle peut échouer : sans les annotations, il signale plus de 1 000 instructions inconnues
  (`tests/regression/test_execution.py`).
- Trois scénarios modifient le ki et l'avancement de l'histoire en mémoire pour atteindre la fin du jeu. Sans eux, 26
  684 et 2 879 instructions sont exécutées, toutes prévues aussi.
- Les 46 % restants ne sont pas « faux » : ils n'ont pas été atteints. Des techniques, des actions de l'ordinateur et
  les modes 0 et `$0D` en font partie.

## Résultats

### Démarrage

`$00:FF11` quitte le mode émulation, `$00:91F3` configure le Super MMC et les protections, écrit les vecteurs du SA-1
(RESET `$8040`, IRQ `$94D0`), puis libère le SA-1 en `$00:929C`. Le jeu démarre dans le mode 5 (`$02:8D98`).

### Dialogue entre les processeurs

Le SA-1 est un exécuteur de commandes. Sa boucle (`$00:8083`) lit un numéro dans `$3020`, saute par une table de
16 entrées (`$00:809A`), puis remet `$3020` à 0. Le rôle et la durée de chaque commande sont dans
[architecture.md](architecture.md). Le S-CPU dispose de quatre routines :

| Routine | Comportement |
|---|---|
| `$00:8000` | attend `$3020 = 0` |
| `$00:800C` | attend, envoie la commande Y, attend la fin |
| `$00:802B` | attend, envoie, n'attend pas la fin |
| `$00:8038` | envoie sans aucune attente |

Commandes envoyées dans le code suivi : 2, 3, 4, 5, 10, 13, 14, 15 ; ce sont aussi les seules observées. Le SA-1
utilise son unité arithmétique (`$2250-$2254`, `$2306-$2307`). Aucun accès direct à son DMA au-delà de
l'initialisation, ni à son lecteur de bits, n'a été relevé.

### Structure du jeu

- **Interruptions** : seule la NMI a été observée (202 261 fois) ; aucune IRQ, d'un processeur vers l'autre ou d'ailleurs.
- **Modes** : `$00:9315` (15 pointeurs longs, indexés par `$32`) donne le code principal, `$00:944E` la routine NMI.
  Les entrées 2 et 3 sont nulles dans les deux tables.
- **Sous-étapes** : `$00:953C` est un `switch` dont la table suit l'appel ; 22 sites, le plus souvent sur `$1A04`.
- **États des combattants** : `$0F:8004` et la table `$0F:8075`, décrits dans [gameplay.md](gameplay.md).
- **Objets et effets** : `$0F:B445` met à jour 10 objets de 16 octets en `$3300`.
- **Ordinateur** : `$2A:AE91`, 512 pointeurs indexés par l'action `$54` du combattant, dont 256 pour les arènes en
  vol. La phase 1 attribuait cette table aux objets et effets : c'était une erreur.

### Fonctions identifiées

139 routines ont un nom de travail, un domaine et une justification dans `decomp/annotations.json` ;
`reports/routines.csv` les liste avec leurs appels et leur coût. Elles couvrent 93 % du temps du S-CPU et 97 % de
celui du SA-1, attente comprise. **Les autres routines gardent un nom automatique**, et nommer une routine ne veut pas
dire que chacune de ses branches est comprise.

| Table | Routines distinctes | Observées |
|---|---:|---:|
| Modes | 13 | 11 |
| Étapes du combat | 32 | 22 |
| États des combattants | 431 | 195 |
| Actions de l'ordinateur | 207 | 75 |

## Points ouverts

- **Points non résolus** : 7, listés dans `reports/unresolved.json`. L'exécution en éclaire cinq :
  - `$00:9551`, `$02:A430`, `$0F:B4EC` et `$10:D69A` sont des `RTL` à pile calculée ; exécutés, ils reviennent
    toujours à du code connu ;
  - `$02:A7C5` a été exécutée 12 562 fois, toujours avec A en 8 bits : le `BRK` en `$02:A7CC` n'a jamais été atteint ;
  - `$00:D25A` (mode 0) et le vecteur COP (`$43:F810`, hors de la ROM) n'ont jamais été exécutés.
- **Anomalie possible du jeu original (hypothèse)** : `$20:A6F2` a la forme d'une routine écrite pour A en 8 bits,
  mais son seul appelant connu (`$20:A677`) l'appelle en 16 bits. Aucun des deux n'a été exécuté : toujours à
  confirmer.
- **Position à l'écran** : 114 cas sur 221 634 où X écran ne suit pas la règle générale restent inexpliqués.
- **Code non atteint** : 87 motifs ressemblant à un `JSL` vers une routine connue subsistent hors du code suivi (dont 40
  dans la banque `$5F`). La plupart sont probablement des données ; à trier.
- **80 % de la ROM** n'est pas encore identifié : graphismes, palettes, animations, sons (phase 3).

## Prochaines analyses

1. Phase 3 : extraire graphismes, palettes, animations et rectangles à partir des tables listées dans
   [memory_map.md](memory_map.md).
2. Format des sons et de la musique : partir de `$00:D914` et de la table `$00:DC30`.
3. Compléter les états et les techniques propres à chaque personnage, avec des scénarios ciblés.
