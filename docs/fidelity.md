# Bilan de fidélité du mode Classic

Ce que le moteur rend comme l'original, ce qui s'en écarte, et ce qui n'a pas été vérifié. La référence est l'émulateur Mesen 2.1.1 :
**rien n'a été comparé à une vraie console**.

## Ce qui a été comparé

22 parties, de la mise sous tension à la fin : les 13 modes, les 10 personnages, les 18 décors, et six combats où les deux joueurs essaient leurs
techniques l'une après l'autre (`tools/verification/parties/`, des appuis de manette, rien du jeu). Méthode et commandes : [engine.md](engine.md).

| | Comparé | Résultat |
|---|---:|---|
| Règles du jeu : trames de la partie reconstruite en C et de l'original | 734 625 | identiques ([decompilation.md](decompilation.md)) |
| Images | 115 810 | 115 626 identiques point par point, 184 différentes |
| Générateur de son : échantillons | 61 660 500 | tous identiques |
| Notes jouées | 36 177 | 36 113 retrouvées à 50 ms près (99,8 %), dont 35 993 avec la même hauteur et les mêmes volumes |
| Ralentissements, combats ordinaires | 838 | 828 sur la même image ; 20 de trop |
| Ralentissements, combats de techniques | 1 415 | 1 288 sur la même image ; 94 de trop |
| Chargements | 97 | écart moyen de 1,3 image, 4 au plus |
| Changements de décor en plein combat | 12 | 2 images d'écart au plus |

15 combats de techniques (105 000 images) ont aussi été joués une fois, avec d'autres personnages et d'autres ordres ; l'un d'eux est devenu `techniques_0_5`. Après
correction, 21 de leurs images diffèrent, toutes coupées comme ci-dessous. Toutes parties réunies, on passe par 272 des 431 routines d'état des combattants
et 93 des 151 routines d'objets. **Les autres n'ont pas été vues à l'écran** : leur code est comparé à l'original, pas leur image.

## Défauts trouvés et corrigés pendant ce bilan

| Défaut | Effet pour le joueur |
|---|---|
| Le halo d'une boule ou d'un rayon était calculé avec la caméra de la trame précédente | halo décalé de quelques points quand la caméra bouge |
| À certains changements de décor, l'affichage du nouveau décor était réglé trop tôt | barre de vie brouillée pendant 0,2 s |
| Décompression d'un décor en plein combat estimée trop courte | changement de décor jusqu'à 15 images trop rapide, sur 41 |
| Processeur sonore réglé à 32 040 échantillons par seconde au lieu de 32 000 | musique 0,125 % trop rapide |
| Pause de 1,5 ms du pilote sonore absente, envoi des sons et premier décor d'un combat estimés trop rapides | musique décalée de 10 à 80 ms |

L'avant-dernier défaut venait d'une erreur de notre part : la documentation attribuait 32 040 à Mesen. Dans nos relevés, Mesen tourne à 32 000, la valeur nominale de la puce.

## Écarts qui restent

**Images coupées.** Les 184 différences viennent du jeu qui modifie l'affichage pendant que l'écran le montre. Sur la console le haut de l'image montre
alors l'état d'avant ; le moteur montre tout dans l'état final. 158 sont sur le dernier écran. Cela dure une image à la fois.

**Durées estimées.** Le moteur ne compte pas les instructions d'origine. Il estime la durée de chaque trame, donc les ralentissements, les chargements et la
suite du hasard. Conséquence : la même partie, avec les mêmes appuis, n'aura pas la même suite de hasard que sur la console. Les règles et les
probabilités sont les mêmes.

**Notes.** 64 notes sur 36 177 n'ont pas de jumelle à 50 ms près, surtout quand un bruitage prend la voix d'une note à quelques millisecondes près, et aux
changements d'écran. Les autres sont décalées de 5 ms au plus d'habitude, de moins de 28 ms pour 99 % d'entre elles.

**Écran d'essai.** Une page d'un écran caché, accessible seulement en modifiant la mémoire, demande 239 lignes : elle n'est pas rendue juste.

**Luminosité.** La formule est celle de Mesen.

**Défaut de l'original non reproduit.** Un rayon dont le haut sort de l'écran bloquerait le SA-1 pour toujours ; ici il est dessiné (`decomp/sa1_cpu/beams.c`).

**Version de bureau.** L'image suit la cadence de l'écran et le son est ajusté de quelques millièmes pour la suivre ([desktop.md](desktop.md)).

## Jamais vérifié

- Une vraie console.
- L'appareil visé : ni la vitesse, ni l'affichage, ni les commandes.
- Le jeu à deux par une personne ; les parties comparées sont des appuis enregistrés.
