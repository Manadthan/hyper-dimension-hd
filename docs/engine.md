# Moteur du mode Classic

État : premier jalon de la phase 5. Le moteur fait tourner tout le jeu, sans l'émuler : il exécute le code reconstruit en C (`decomp/`),
compilé pour la machine hôte, et dessine lui-même les images. Il n'a encore ni son, ni fenêtre, ni manette réelle.

## Modules

| Fichier | Rôle |
|---|---|
| `engine/core/engine.c` | répond aux registres que le code reconstruit écrit et lit : transferts, mémoire vidéo, manettes, commandes du SA-1 ; enchaîne les images |
| `engine/core/timing.c` | durée estimée du travail d'une trame |
| `engine/graphics/classic/ppu.c` | dessine une image à partir de la mémoire vidéo et des registres ; ne connaît ni le jeu ni le reste du moteur |
| `engine/audio/mute.c` | processeur sonore muet, provisoire : il donne les réponses attendues, sans délai |
| `tools/verification/engine_check.c`, `engine.py` | comparaison avec Mesen |

Dépendances : `engine` → `decomp`, jamais l'inverse ; rien dans `engine` ne dépend d'un outil ou d'une plateforme.

Interface, dans `engine.h` : `engine_init` refuse toute autre ROM que la version étudiée (taille et CRC-32), `engine_boot` met sous tension,
`engine_step` joue une image à partir de l'état des deux manettes et la laisse dans `picture`, 256 × 224 mots BGR555. Tout l'état tient
dans `hd_engine`, sans variable globale.

## Images

Chaque ligne est calculée à part, parce que le jeu change des registres entre deux lignes (HDMA : dégradés, fenêtres, perspective du sol).

Employé par le jeu dans les parties comparées : modes 1, 2 et 7, décalage vertical par colonne, sprites de 8 et 16 points, limite de
32 sprites par ligne, fenêtres, second écran, addition, soustraction, moitié, couleur fixe, mosaïque, luminosité.

Écrit mais jamais observé dans ces parties, donc couvert seulement par des images fabriquées (`tests/graphics/ppu_unit.c`) : modes 0 et 3,
décalage horizontal par colonne, couleur directe, limite de 34 tuiles par ligne, échange des bits d'adresse de la mémoire vidéo.

Absent : modes 4 à 6, tuiles de 16 × 16, entrelacement, 239 lignes, options du mode 7, premier sprite déplacé. `ppu.unsupported`
le signalerait ; aucune image comparée ne les demande. L'écran d'essai accessible seulement par une modification de la mémoire
règle 239 lignes (`test_menu.c`) : cette page-là n'est pas rendue juste.

La luminosité suit la formule de Mesen, `composante × luminosité / 15`. Elle n'a pas été vérifiée sur une console.

## Rythme

Le moteur fait d'un coup le travail d'une trame, alors que la console y passe un temps variable. Le joueur perçoit ce temps de trois façons :

- **ralentissements** : si la trame dure plus d'une image, la suivante n'avance pas le jeu ;
- **chargements** : l'écran reste noir pendant toute la préparation d'un mode ;
- **hasard** : en combat, à la sélection, à l'inscription, au tableau et sur le dernier écran, la boucle principale (`$0E:8215`, `$02:A0BF`,
  `$02:C01A`, `$02:C2C2`, `$02:F2EC`) tire des nombres sans arrêt en attendant l'image suivante, un toutes les 415 impulsions d'horloge environ.
  Dans les autres modes elle ne fait rien. La graine dépend donc de la durée de chaque trame.

Cette durée est **estimée, pas reproduite** : le code C compte les octets qu'il lit et écrit (`accesses`, dans `machine.h`), et des poids
ajustés par moindres carrés sur 55 906 trames mesurées dans Mesen en tirent une durée. Deux jeux de poids : trames ordinaires, ajustées
surtout sur les combats, et préparations. Conséquences :

- en combat, l'écart type est de 3,4 lignes d'écran sur une image de 262, et au moins 9 ralentissements sur 10 tombent sur la même image ;
- hors combat l'estimation est plus grossière ; les ralentissements dus au dialogue avec le processeur sonore (options, tournoi)
  manquent en partie, puisque ce dialogue n'a pas encore lieu ;
- les chargements ont la bonne longueur à 15 % près ;
- la suite du hasard est de même nature que l'originale, mais pas identique : une partie jouée sur le moteur et la même sur la console divergent.

## Comparaison avec Mesen

`PYTHONPATH=tools python3 -m verification.engine` joue 16 parties dans Mesen et dans le moteur, de la mise sous tension à la fin, et compare
chaque ligne de chaque image. Le rythme et la graine du hasard sont alors ceux de Mesen ; tout le reste vient du moteur. Certaines parties
modifient la mémoire pour atteindre la fin, le générique, un K.-O. ou les 18 décors ; la même modification est faite des deux côtés.

| | |
|---|---:|
| Images comparées | 73 810 |
| Identiques, point par point | 73 633 |
| Différentes | 177 |
| Modes vus | 13 sur 13 |

Les 177 différences ont une même origine : le jeu modifie l'affichage pendant que l'écran le montre. La console affiche alors le haut de
l'image avant la modification et le bas après ; le moteur montre tout dans l'état final. Le contrôle le vérifie ligne par ligne, en dessinant
aussi l'image d'avant la trame :

| Images | Où | Lignes différentes |
|---:|---|---|
| 158 | dernier écran, dont la table d'ondulation est réécrite pendant l'affichage | 1 148 montrent l'état d'avant ; 15 ni l'un ni l'autre, une par image |
| 17 | combat en vol, fenêtre d'un faisceau | 1 084, toutes dans l'état d'avant |
| 2 | fin de combat et fin d'un écran d'histoire, qui s'éteignent pendant que l'image s'affiche | 37 et 17, dans un état intermédiaire |

Les 15 lignes isolées sont sans doute celles de la coupure, où la table n'est qu'à moitié réécrite (hypothèse, non vérifiée). Pour le combat,
Mesen donne la preuve : l'écran est éteint (`$2100`) 74 lignes après le début de l'interruption, soit à la ligne 37 de l'image.

Le même contrôle laisse aussi le moteur aller à son rythme, avec les seules manettes : l'introduction entière et le début des combats
passent par les mêmes écrans, dans le même ordre et pour la même durée à 10 % près.

28 fautes ont été glissées une par une dans le rendu et le cœur, pour voir si les tests les remarquent : 24 sont vues, dont 16 par la
comparaison avec Mesen et 3 seulement depuis que des images fabriquées ont été ajoutées pour elles ; les 4 autres ne changent rien à ce que le jeu affiche.

Une image peut être regardée : `PYTHONPATH=tools python3 -m verification.engine sol_0_3 3000` écrit
`reports/engine/sol_0_3/image_3000.png`, qui reste sur votre machine.

Vitesse : 4 200 images en 2,5 secondes sur un cœur de la machine de développement, soit 0,6 milliseconde par image. Rien n'a été mesuré
sur l'appareil visé.
