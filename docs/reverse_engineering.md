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

### Ressources

Les graphismes, palettes, animations, rectangles, décors, écrans, textes et sons sont extraits de la ROM par nos
outils, puis comparés au jeu en marche :

| Contrôle | Résultat |
|---|---|
| Images de jeu redessinées depuis la mémoire, contre captures | 113 identiques au pixel près sur 113 rendues |
| Décors, case par case | 18 sur 18 |
| Plans d'écran | 15 vus et exacts, 6 jamais vus |
| Mémoire du processeur sonore en combat | pilote, tables et échantillons identiques |
| Pilote sonore réassemblé par asar | 1 945 instructions, 0 octet différent |
| Morceau exporté contre son du jeu | identique pour une partie des extraits, proche pour les autres |

Détails et limites : [graphics_pipeline.md](graphics_pipeline.md), [audio.md](audio.md),
[asset_formats.md](asset_formats.md). La place de chaque donnée est dans [memory_map.md](memory_map.md) ; 4 % de la ROM
restent non identifiés.

### Structure du jeu

- **Interruptions** : seule la NMI a été observée (202 261 fois) ; aucune IRQ, d'un processeur vers l'autre ou d'ailleurs.
- **Modes** : `$00:9315` (15 pointeurs longs, indexés par `$32`) donne le code principal, `$00:944E` la routine NMI.
  Les entrées 2 et 3 sont nulles dans les deux tables.
- **Mode 0** : menu d'essai resté dans la ROM (`$00:CB4C`). Aucun menu du jeu n'y mène. Son essai de décors (`$00:CCE9`)
  charge les 18 décors l'un après l'autre ; nous l'utilisons, en modifiant la mémoire, pour les vérifier tous.
- **Sous-étapes** : `$00:953C` est un `switch` dont la table suit l'appel ; 22 sites, le plus souvent sur `$1A04`.
- **États des combattants** : `$0F:8004` et la table `$0F:8075`, décrits dans [gameplay.md](gameplay.md).
- **Objets et effets** : `$0F:B445` met à jour 10 objets de 16 octets en `$3300`.
- **Ordinateur** : `$2A:AE91`, 512 pointeurs indexés par l'action `$54` du combattant, dont 256 pour les arènes en
  vol. La phase 1 attribuait cette table aux objets et effets : c'était une erreur.

### Fonctions identifiées

154 routines ont un nom de travail, un domaine et une justification dans `decomp/annotations.json` ;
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
- **4 % de la ROM** (128 068 octets) restent non identifiés, contre 80 % à la fin de la phase 2. Les principales zones sont dans
  [memory_map.md](memory_map.md).
- **Images et entrées inutilisées** : les 2 165 numéros d'images se répartissent en 1 919 dessins cités par les
  scripts, 35 dessins jamais cités, 14 assemblages jamais cités et sans graphismes à eux (Goku 147 à 154, Mr. Buu 69 à
  74) et 197 numéros vides, dont 15 cités, sans doute pour rendre le combattant invisible. Du code pourrait encore
  afficher directement une image non citée. Les ressources 70, 128, 130 et 131 ont une taille fausse ; aucun code connu
  ne s'en sert.
- **Script de Piccolo, état `$D8`** : sa liste d'images de victime serait lue 9 octets trop loin. Dans un essai où cet
  état a été forcé, le jeu est passé à `$D9` avant de l'atteindre ; nous n'avons pas cherché d'autre chemin.

## Prochaines analyses

1. Phase 4, en cours : reconstruire les routines en C et les comparer au jeu ([decompilation.md](decompilation.md)).
   États et projectiles sont faits ; suivent l'ordinateur, puis les décors et le son.
2. Voir en jeu les états et objets que le tour des techniques n'atteint pas, avec des scénarios ciblés.
3. Sprites composés des menus, texte du générique, zones jamais lues.
