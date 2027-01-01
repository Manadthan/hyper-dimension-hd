# Son

Relevé dans le pilote SPC700 du jeu et dans la banque `$00`. **E** : vérifié à l'exécution. **C** : lu dans le code.

## Vue d'ensemble

Le jeu envoie au processeur sonore un pilote, des échantillons BRR et des partitions, puis lui donne des ordres par
les ports `$2140-$2143`. Le pilote a la structure de la famille « N-SPC » de Nintendo (hypothèse : aucun nom d'origine
n'a été trouvé).

Vérifié (E) :

- le contenu de la mémoire sonore prévu par `SoundTables.memory` est identique à celui de l'émulateur en combat : pilote,
  tables et échantillons des deux personnages ;
- le pilote désassemblé (1 945 instructions) redonne ses octets une fois réassemblé par asar ;
- le morceau 19, exporté en `.spc` puis joué seul, a été comparé à l'introduction du jeu par extraits d'un quart de
  seconde : corrélation de 0,86 à 1,00 pour la plupart, au même décalage. Les extraits les plus faibles (0,63 à 0,80)
  s'expliquent sans doute par la phase des minuteries (hypothèse).

## Le pilote, reconstruit en C

`decomp/audio/driver.c` (départ, boucle, ordres, réceptions), `tracks.c` (partitions) et `channels.c` (hauteurs, volumes, écho) remplacent le
programme du SPC700. Ils forment une bibliothèque à part, `hd_sound_driver`, qui ne connaît que 64 Kio de mémoire et seize registres
(`apu.h`). Ils lisent les tables de notes, de forces et de filtres dans la mémoire envoyée par le jeu : aucune n'est recopiée dans le dépôt.

**Étapes.** L'original attend les ports dans des boucles : accusé de réception, octet suivant d'une voix ou d'un envoi. Le C s'arrête à ces endroits et rend la main
(`driver_step`) ; la routine reprend là où elle en était. `driver_turn`, `blocks_receive` et `speech_receive` enchaînent ces étapes et gardent
les noms et les effets de l'original : ce sont elles que les contrôles ci-dessous comparent. `apu_spend` compte le temps estimé de chaque partie.
Avant de lire l'adresse d'un bloc, le pilote tourne 256 fois à vide (`$18F3`, 1,5 ms) ; le programme de démarrage de la puce ne le fait pas.

**Un tour.** Le pilote lit le minuteur (périodes de 2 ms), avance les seize pistes, envoie les changements au générateur, puis lit les ports. Sur la
console, un tour dure 2 à 7 périodes ; le pilote les rattrape, et la musique garde son tempo.

**Contrôle** (`PYTHONPATH=tools python3 -m verification.driver`, environ 30 secondes) :

| Contrôle | Ce qui est comparé | Résultat |
|---|---|---|
| Interpréteur et Mesen | le programme `spc_check` exécute le pilote d'origine, durées des instructions comprises ; 20 morceaux avec un effet chacun, 4 relevés par morceau | 80 relevés sur 80 retrouvés exactement, mémoire et registres, jusqu'à 1,87 million d'instructions après le départ |
| Parties | C et original côte à côte, comparés à chaque tour : 20 morceaux, effets, voix, pauses, fondus et envois tirés au hasard | 40 parties, 800 000 tours identiques |
| Appels et variantes | 39 routines seules et un tour entier, depuis des états relevés puis modifiés | 852 289 appels et 1 438 120 variantes, 0 écart |

À chaque fois sont comparées toute la mémoire et la suite des écritures dans les registres et les ports, dans l'ordre. Sont ignorés : la pile, les
temporaires `$00-$07`, `$0E`, `$0F`, `$1C` et `$1D`, et, face à Mesen, le tampon d'écho et les niveaux que la puce écrit elle-même.

1 943 des 1 945 instructions ont été exécutées pendant ces comparaisons. Les deux autres (`$0DCE`, `$0DD1`) ne peuvent pas l'être : voir la montée du
volume, ci-dessous. Le générateur de son lui-même (échantillons, enveloppes, mélange, écho) est un composant de la console, pas du code du jeu :
il est dans le moteur, `engine/audio/dsp.c` ([engine.md](engine.md)).

97 fautes glissées dans le C (`verification.mutate`) : 90 signalées, 5 sans effet, 2 manquées. Ces deux-là touchaient le tour de la boucle, comparé depuis
avec ses propres variantes ; elles sont maintenant signalées.

### Particularités de l'original, conservées

- **Montée du volume sans effet.** Les ordres `$85` et `$20-$3F` règlent le fondu à 1, puis ajoutent 0 à chaque pas (`$0DC7`) : le fondu n'avance jamais et
  la musique reste muette. Aucun appel connu du jeu ne les envoie.
- **Recherche de la note suivante.** Dans un passage répété, `$0B70` prend l'adresse de l'autre cas : au dernier tour il regarde le début du passage, aux
  autres la suite. Une note peut donc être relâchée un pas trop tôt ou trop tard.
- **Silence.** Après un silence, la durée tenue dépend de ce qu'une autre piste a laissé en `$0D` : résultat d'une recherche, ou hauteur d'une voix (`$0BDE`).
- **Fin du morceau.** La piste qui lit la fin laisse l'index à 8 : la suite de son tour agit sur la première piste des effets.
- **Ordre `$93`.** Il partage la fin de la commande `$F5`, et lit donc un octet de la dernière piste, sans conséquence pour elle.
- **Commande `$F8`.** Son dernier octet, sans doute le volume de l'autre côté, est lu puis ignoré.
- **Ordres sans routine.** Au-delà de `$97`, `$98`, `$99` et `$F0` à `$FF` exceptés, l'original sauterait à une adresse quelconque. Le C ne fait rien ; ces
  ordres sont exclus de la comparaison.

### Routines comparées

<!-- registre -->
| Adresse | Fonction | Fichier |
|---|---|---|
| `$0893` | `driver_turn` | `decomp/audio/driver.c` |
| `$09B7` | `track_play` | `decomp/audio/tracks.c` |
| `$09F2` | `track_steps` | `decomp/audio/tracks.c` |
| `$0A31` | `track_read` | `decomp/audio/tracks.c` |
| `$0C12` | `track_glides` | `decomp/audio/channels.c` |
| `$0CA1` | `track_waves` | `decomp/audio/channels.c` |
| `$0D42` | `track_glide_between` | `decomp/audio/channels.c` |
| `$0D66` | `general_step` | `decomp/audio/channels.c` |
| `$0D85` | `general_glides` | `decomp/audio/channels.c` |
| `$0DBB` | `fade_step` | `decomp/audio/channels.c` |
| `$0DF2` | `track_noise` | `decomp/audio/channels.c` |
| `$0E05` | `voices_send` | `decomp/audio/channels.c` |
| `$0ED1` | `track_marks` | `decomp/audio/channels.c` |
| `$0FB7` | `track_byte` | `decomp/audio/tracks.c` |
| `$0FBE` | `step_to` | `decomp/audio/tracks.c` |
| `$0FE5` | `part_of` | `decomp/audio/channels.c` |
| `$1019` | `pitch_compute` | `decomp/audio/channels.c` |
| `$1086` | `volume_send` | `decomp/audio/channels.c` |
| `$1117` | `echo_prepare` | `decomp/audio/channels.c` |
| `$116A` | `echo_voices_send` | `decomp/audio/channels.c` |
| `$117A` | `track_command` | `decomp/audio/tracks.c` |
| `$11D9` | `instrument_set` | `decomp/audio/tracks.c` |
| `$13FA` | `echo_off` | `decomp/audio/channels.c` |
| `$1492` | `glide_to` | `decomp/audio/tracks.c` |
| `$14DF` | `song_start` | `decomp/audio/tracks.c` |
| `$14FB` | `pattern_next` | `decomp/audio/tracks.c` |
| `$1558` | `song_stop` | `decomp/audio/tracks.c` |
| `$1578` | `effect_start` | `decomp/audio/tracks.c` |
| `$15BD` | `track_start` | `decomp/audio/tracks.c` |
| `$15DC` | `music_defaults` | `decomp/audio/tracks.c` |
| `$1601` | `track_defaults` | `decomp/audio/tracks.c` |
| `$1675` | `speech_check` | `decomp/audio/driver.c` |
| `$16A6` | `orders_read` | `decomp/audio/driver.c` |
| `$172D` | `answers_write` | `decomp/audio/driver.c` |
| `$17DF` | `effects_stop` | `decomp/audio/tracks.c` |
| `$17F1` | `effect_stop` | `decomp/audio/tracks.c` |
| `$181F` | `order_run` | `decomp/audio/driver.c` |
| `$18C7` | `blocks_receive` | `decomp/audio/driver.c` |
| `$1963` | `speech_receive` | `decomp/audio/driver.c` |
| `$1996` | `speech_receive_stop` | `decomp/audio/driver.c` |
<!-- fin -->

## Envois

| Table (ROM) | Contenu |
|---|---|
| `$00:DC30` | 36 blocs : pilote (0), effets (1), banques d'échantillons (2, 3, 4), partitions (16 à 35) |
| `$00:DCA8` | morceau → bloc de partition |
| `$00:98D6` | morceau → banque : 4 pour les morceaux 6, 10, 18, 19 et 20, 2 pour les autres |
| `$00:DD48` | par personnage : tables du joueur 1, tables du joueur 2, échantillons |
| `$00:DB98` | 46 voix |

Un bloc est une suite « longueur, destination, données », close par une longueur nulle.

| Mémoire sonore | Contenu |
|---|---|
| `$0800-$19BB` | pilote |
| `$1A00`, `$1AA0` | répertoire des échantillons, instruments (6 octets : source, ADSR, gain, hauteur) |
| `$1B90`, `$1B92` | pointeurs du morceau et des 111 effets |
| `$3700` | tampon des voix |
| `$4000`, `$5600` | échantillons du joueur 1 et du joueur 2 |

## Partitions

Un morceau est une liste de motifs ; un motif donne une piste à chacune des 8 voies. Les effets utilisent 8 autres
pistes. Le minuteur avance toutes les 2 ms ; un pas de musique est compté chaque fois que `tempo × temps` déborde de
8 bits, soit `tempo × 500 / 256` pas par seconde. (C)

| Octet | Sens |
|---|---|
| `$00` | fin de la piste, ou retour d'un passage répété |
| `$01-$7F` | durée en pas ; un second octet facultatif donne la tenue (4 bits) et la force (4 bits) |
| `$80-$C7` | note, six octaves |
| `$C8`, `$C9` | note tenue, silence |
| `$CA-$DF` | percussion |
| `$E0-$FF` | commandes : instrument, panoramique, vibrato, volume, tempo, écho… (`COMMANDS` dans `tools/gamedata/sound.py`) |

Dans la liste des motifs, une valeur de `$01` à `$FE` répète un passage ce nombre de fois ; `$FF` le répète sans fin.

## Ordres donnés au pilote (C)

| Ordre | Effet |
|---|---|
| `$01-$1F` | jouer un morceau |
| `$20-$3F` | jouer un morceau, avec une montée du volume qui n'avance pas |
| `$40-$7F` | décaler le tempo de `ordre - $60` |
| `$80` | arrêter la musique |
| `$81`, `$82`, `$F0` | pause, reprise, l'une ou l'autre |
| `$83`, `$84` | descente du volume, avec ou sans pause à la fin |
| `$85` | montée du volume, sans effet |
| `$86`, `$87` | stéréo, mono |
| `$8A` à `$8D` | page du répertoire d'échantillons, tables d'instruments, de morceaux et d'effets |
| `$91`, `$F1` | tempo doublé et volume réduit de moitié, ou retour à la normale |
| `$92` | rendre une piste muette, ou non |
| `$93` à `$96` | volume, longueur et retour, filtre, arrêt de l'écho |
| `$97` | transposer et accorder la première piste |
| `$98`, `$99` | envoi d'une voix, en arrêtant d'abord la précédente pour `$99` |
| `$FD` | effacer la mémoire à partir d'une page |
| `$FE` | rendre la main au programme de démarrage de la console |
| `$FF` | recevoir un nouveau bloc |

Dans le port 1 : `$01-$7F` lance un effet, `$80` les arrête tous, `$81-$FE` arrête l'effet de ce numéro moins `$80`.

## Voix

Une voix est trop longue pour la mémoire sonore. Le jeu l'envoie par morceaux au même tampon pendant que l'effet `$36` le
joue en boucle, à environ 7 980 valeurs par seconde. Un moteur natif pourra lire la voix entière : le résultat sera le
même tant que l'envoi suit le rythme du jeu.

Envoi (C, comparé à l'original) : `$00:DA04` compte à chaque trame les octets que la voix consomme, 75 par défaut ; `$00:DA1D` envoie un
morceau de 80 octets tant que l'envoi est en retard, et lance l'effet `$36` à la cinquième trame. Chaque octet attend l'accusé de réception du
précédent, 1 024 essais au plus ; sans réponse, la voix est abandonnée et le combat continue. Les autres envois, eux,
attendent sans fin.

## Limites

- Les WAV des échantillons sont à la hauteur d'une note de référence ; l'enveloppe et l'écho, appliqués par la puce, n'y sont
  pas. Les `.spc` donnent le son complet.
- Les durées du C sont estimées, pas celles du SPC700 : 1 à 2 % d'écart par tour. Dans `spc_check`, le nombre de périodes par tour lui est donné.
- Le lien entre numéro de morceau et scène du jeu n'est pas encore documenté.
