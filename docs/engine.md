# Moteur du mode Classic

État : phase 5 en cours. Le moteur fait tourner tout le jeu, sans l'émuler : il exécute le code reconstruit en C (`decomp/`),
compilé pour la machine hôte, dessine lui-même les images et calcule le son. Il ne connaît ni fenêtre, ni carte son, ni manette réelle :
c'est le rôle de la plateforme ([desktop.md](desktop.md)).

## Modules

| Fichier | Rôle |
|---|---|
| `engine/core/engine.c` | répond aux registres que le code reconstruit écrit et lit : transferts, mémoire vidéo, manettes, commandes du SA-1 ; enchaîne les images |
| `engine/core/timing.c` | durée estimée du travail d'une trame |
| `engine/graphics/classic/ppu.c` | dessine une image à partir de la mémoire vidéo et des registres ; ne connaît ni le jeu ni le reste du moteur |
| `engine/audio/processor.c` | processeur sonore : fait avancer le pilote reconstruit, avec ses ports, son minuteur et son programme de démarrage |
| `engine/audio/dsp.c` | générateur de son de la console : huit voix, enveloppes, bruit, écho ; ne connaît ni le jeu ni le reste du moteur |
| `tools/verification/engine_check.c`, `engine.py`, `sound.py` | comparaison avec Mesen |

Dépendances : `engine` → `decomp`, jamais l'inverse ; rien dans `engine` ne dépend d'un outil ou d'une plateforme.

Interface, dans `engine.h` : `engine_init` refuse toute autre ROM que la version étudiée (taille et CRC-32), `engine_boot` met sous tension,
`engine_step` joue une image à partir de l'état des deux manettes et la laisse dans `picture`, 256 × 224 mots BGR555, et le son de cette image dans `samples` : `sample_count` échantillons stéréo sur 16 bits, environ 533. Tout l'état tient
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

## Son

Le son a sa propre horloge : 32 040 échantillons par seconde (la valeur de Mesen, proche de ce que donnent les consoles ; 32 000 sur le papier), 32 cycles par échantillon.

**Générateur.** Il fait un échantillon en 32 pas, et lit chaque registre au pas où la puce le lit. La table d'interpolation est calculée par une formule,
pas recopiée. Alimenté par les écritures relevées dans Mesen, il rend le même son, bit pour bit (voir plus bas). Dans ces parties, le jeu ne se sert ni du bruit,
ni de la modulation de hauteur, ni du troisième filtre : seuls des échantillons fabriqués les couvrent (`tests/audio/dsp_unit.c`).

**Processeur.** Le pilote reconstruit avance par étapes, coupées partout où l'original attend un port ([audio.md](audio.md)). Dès que le jeu touche un port, le
processeur sonore est d'abord amené au même instant. Le jeu et la puce s'attendent donc vraiment, comme sur la console : envoi des sons, voix, ordres.

**Ce qui est estimé.** L'instant de chaque écriture du pilote. La durée de ses étapes vient de constantes (`COST_…`, dans `apu.h`) ajustées sur
l'original interprété : sur un tour, 1 à 2 % d'écart. L'instant où le jeu parle à la puce vient de l'estimation ci-dessous.

## Rythme

Le moteur fait d'un coup le travail d'une trame, alors que la console y passe un temps variable. Le joueur perçoit ce temps de trois façons :

- **ralentissements** : si la trame dure plus d'une image, la suivante n'avance pas le jeu ;
- **chargements** : l'écran reste noir pendant toute la préparation d'un mode ;
- **hasard** : en combat, à la sélection, à l'inscription, au tableau et sur le dernier écran, la boucle principale (`$0E:8215`, `$02:A0BF`,
  `$02:C01A`, `$02:C2C2`, `$02:F2EC`) tire des nombres sans arrêt en attendant l'image suivante, un toutes les 415 impulsions d'horloge environ.
  Dans les autres modes elle ne fait rien. La graine dépend donc de la durée de chaque trame.

Cette durée est **estimée, pas reproduite** : le code C compte les octets qu'il lit et écrit (`accesses`, dans `machine.h`), et des poids
ajustés par moindres carrés sur des trames mesurées dans Mesen en tirent une durée. Deux jeux de poids : trames ordinaires, ajustées
surtout sur les combats, et préparations. Les envois à la puce sonore, qui sont des boucles serrées, se comptent à part. Conséquences :

- en combat, 94 % des ralentissements tombent sur la même image que dans Mesen ;
- les attentes de la puce sonore sont retrouvées : aux options, 70 ralentissements sur 70 ; au tournoi, 98 sur 121 ;
- hors combat l'estimation est plus grossière : aux menus, 4 ralentissements sur 9 ;
- les chargements ont la bonne longueur à 15 % près, ou à 4 images près pour les plus courts ;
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

### Son

`PYTHONPATH=tools python3 -m verification.sound` reprend les 16 mêmes parties et fait deux comparaisons. `verification.sound sol_0_3` écrit
`reports/engine/sol_0_3/son.wav`, le son du moteur, qui reste sur votre machine.

| | |
|---|---:|
| **Générateur seul**, avec les écritures de Mesen : échantillons comparés | 39 298 390 (20 minutes) |
| Différents | 0 |
| **Chaîne entière**, le moteur seul : notes jouées dans Mesen | 21 802 |
| Retrouvées, même voix et même échantillon, à 0,15 s près | 21 426, soit 98,3 % |
| Dont hauteur et volumes identiques | 20 768, soit 95,3 % |

Les autres notes sont absentes, en trop, ou décalées de plus de 0,15 s : elles n'ont pas été départagées une par une. Le décalage habituel est de 10 à 80 ms selon
la partie. Partie la moins bonne : le tournoi, 89 %. Sa musique traverse les chargements et prend un retard
qui s'accumule ; après deux minutes, il dépasse 0,15 s. À l'écran d'écoute des musiques, les 579 notes sont toutes identiques.

Le son final du moteur n'est donc pas identique à celui de Mesen échantillon par échantillon : presque toutes les notes y sont, à un instant légèrement différent. Rien n'a été comparé à une console.

21 fautes glissées dans le générateur et le processeur : 19 sont vues. Les deux autres : un débordement de l'interpolation que le jeu ne provoque jamais, et la
phase du minuteur, moins de 0,2 ms.

Vitesse : 4 200 images avec leur son en 4,4 secondes sur un cœur de la machine de développement, soit 1 milliseconde par image. Rien n'a été mesuré
sur l'appareil visé.
