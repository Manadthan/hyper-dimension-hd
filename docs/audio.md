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
| `$20-$3F` | jouer un morceau avec fondu |
| `$40-$7F` | décaler le tempo |
| `$80-$97` | arrêt, pause, reprise, fondus, mono ou stéréo, volume réduit, écho : table `$182C` |
| `$98`, `$99` | envoi d'une voix |
| `$FF` | recevoir un nouveau bloc |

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
- Seul le morceau 19 a été comparé au jeu. Les 20 se lisent en entier et produisent du son.
- Le sens exact de quelques commandes rares et des ordres `$F0`, `$F1` et `$FD` n'est pas testé.
- Le lien entre numéro de morceau et scène du jeu n'est pas encore documenté.
