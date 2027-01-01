# Décompilation : état des fonctions

Tout le code connu du jeu a son équivalent en C. 1 367 routines des deux processeurs sont au registre et comparées à l'original ; avec celles qu'elles
atteignent, elles couvrent 57 860 des 57 923 instructions trouvées, soit 99,9 %. Les 1 945 instructions du pilote sonore s'y ajoutent. **Ce n'est pas encore un
jeu** : il manque le moteur qui affichera les images, produira le son et donnera le rythme (phase 5). Ce code est équivalent à l'original dans tous nos
contrôles ; [ce que ces contrôles ne prouvent pas](#ce-que-ces-contrôles-ne-prouvent-pas) est listé plus bas.

Le C remplace 98,8 % des instructions exécutées pendant nos parties de contrôle ; le reste est le saut
du vecteur d'interruption (`$00:FF01`) et la boucle où le SA-1 attend ses commandes (`$00:8083`). Les noms
sont des noms de travail, pas des symboles d'origine.

| Partie du jeu | État |
|---|---|
| Boucle du combat, commandes, historique, manipulations | reconstruit |
| Déplacements, vol, saut, garde, caméra | reconstruit |
| Collisions (commande 10 du SA-1), dégâts, réactions, suites d'un projectile qui touche | reconstruit |
| Lecture des animations, sprites du combat, tuiles, barres de ki | reconstruit |
| États des combattants, communs et propres à chaque personnage | reconstruit : 431 routines |
| Projectiles et effets | reconstruit : 151 routines, 190 sortes d'objets |
| Musique, effets, voix : files et envoi au processeur sonore | reconstruit |
| Pilote sonore (SPC700) | reconstruit : 39 routines comparées ; voir [audio.md](audio.md) |
| Décors : chargement, défilement, animation, suites de décors | reconstruit |
| Ordinateur | reconstruit : 39 outils et décisions, 207 actions, 104 étapes |
| Préparation et étapes du combat | reconstruit : 32 étapes |
| Commandes du SA-1 | les 12 qui font un travail ; les 4 autres sont vides |
| Démarrage, changement de mode, interruption d'image | reconstruit |
| Introduction, titre, menu, options, choix des combattants, du décor et des réglages | reconstruit |
| Tournoi, réplique du vainqueur | reconstruit |
| Histoire, « continuer », fins, générique, dernier écran | reconstruit |
| Menu d'essai | reconstruit |

## Méthode

Pour chaque routine : lire le désassemblage, relever appels, mémoires et registres, écrire le C, le comparer, puis
l'inscrire au registre `tools/verification/routines.c`. Celui-ci note l'adresse, le processeur, les registres rendus et
les temporaires que le C ne reproduit pas. Le commentaire en tête de chaque fonction C donne l'adresse et le comportement.

**Correspondance binaire.** Elle est exacte au niveau du désassemblage : réassemblé, il redonne les octets de la ROM
(`scripts/analyze.sh verify`). Elle n'est pas possible pour le C : le code d'origine a tout d'un assembleur écrit à la
main (registres et drapeaux passés d'une routine à l'autre, tailles changées en cours de route, sauts entre routines), et un
compilateur C pour 65C816 ne le redonnerait pas. Nous comparons donc les **effets** : toute la mémoire, les registres
rendus et la suite des écritures dans les registres du matériel.

`hd_check` est une console réduite : les deux processeurs, la mémoire, les multiplications et divisions, sans image, son
ni durée. Elle part de la mise sous tension, ou d'un état relevé en combat. Elle exécute la ROM fournie et sert à cinq contrôles :

| Contrôle | Ce qui est comparé | Résultat |
|---|---|---|
| Console et Mesen | mémoire après chaque trame, 4 combats et 9 sessions de menus, de tournoi et d'histoire joués dans Mesen 2 | 43 500 trames identiques |
| Appels réels | chaque appel d'une routine, original puis C, depuis le même état | 22 717 255 appels, 0 écart |
| Variantes | états relevés ou fabriqués, valeurs au hasard ou visées | 14 996 646 variantes, 0 écart |
| Remplacement | 42 combats et 63 autres sessions entières jouées avec le C à la place de l'original | 297 125 trames identiques |
| Tour des techniques | 175 combats où les manettes font les manipulations de chaque personnage, dont un par suite de décors | 437 500 trames identiques |

Les 42 combats font jouer les 10 personnages, au sol et en vol, par des manettes tirées au hasard ou par l'ordinateur ; dix
commencent avec 25 de ki pour aller jusqu'au KO, et huit sont pris dès leur préparation, avec des suites de décors différentes. Détail par routine : `reports/decompilation.md` et
`reports/decompilation_tour.md`, écrits à chaque passage.

**Menus.** Six sessions relevées dans Mesen partent de la mise sous tension : introduction jusqu'à la démonstration, options, entraînement, combat contre
l'ordinateur, tournoi entre huit ordinateurs jusqu'à l'écran du champion, début de l'histoire. Douze autres parcourent les menus avec des boutons au hasard et s'arrêtent 120 trames après le début du combat. La boucle
d'attente des menus tire des nombres au hasard sans arrêt : la graine est donc relevée dans Mesen à l'entrée de chaque interruption, puis imposée.

**Tournoi et histoire.** Trois autres sessions de Mesen partent du titre avec quelques octets modifiés, pour atteindre « continuer », la fin puis le générique, et le
dernier écran. 31 sessions commencent à la préparation d'un de ces modes : inscription, répliques, scènes avant et après chaque combat gagné ou perdu, essais
restants, génériques court et complet. Sept autres partent d'un combat presque fini et enchaînent : histoire, tournoi, « continuer », répliques, démonstration.

**Variantes visées.** Pour un état ou un objet, le programme lit dans la ROM les valeurs que la routine compare et sa table
d'étapes, puis place le combattant sur ces valeurs et leurs voisines. Une limite décalée d'une trame se voit ainsi, même
dans une technique que nos combats ne déclenchent pas.

### Le contrôle voit-il les erreurs ?

`python3 -m verification.mutate` glisse des fautes au hasard dans une copie du C : une constante changée de 1, un `<` devenu
`<=`. Un premier essai laissait passer 8 fautes sur 23 dans les états des personnages ; les variantes visées ont été étendues
en conséquence. Depuis, sur 114 fautes qui compilent :

| Résultat | Fautes |
|---|---:|
| signalées | 101 |
| sans effet dans le jeu, d'après une relecture une par une | 10 |
| réellement manquées | 3 |

Deux de ces trois tenaient à la hauteur du combattant, que les variantes visent maintenant aussi.

Pour l'ordinateur, 80 fautes de plus : 52 signalées, 23 sans effet (surtout des colonnes de la table des étapes que l'étape en
question n'utilise pas), 5 réellement manquées. Ces cinq portaient sur des durées et des seuils de hasard ; les variantes les visent
depuis, et les cinq fautes sont signalées. Il reste donc sans doute
quelques fautes de cet ordre : une constante ou une limite fausse d'une unité, dans un cas rare.

Pour les décors, le son et les étapes, 80 fautes encore : 74 signalées, 4 sans effet, 2 réellement manquées. L'une était
une remise à zéro oubliée : les variantes ne changeaient que les octets lus par la routine, pas ceux qu'elle écrit sans les lire.
Elles changent maintenant les deux, dans toutes les routines, et les deux fautes sont signalées.

Le tour a aussi trouvé deux erreurs que les 42 combats ne montraient pas : l'original relit parfois un octet laissé par
une tout autre routine, et le C ne l'y laissait pas (voir « Restes de la routine précédente »).

Pour le démarrage, les menus, les rayons et les rotations du SA-1 : 120 fautes, dont 109 signalées, 2 sans effet et 9 réellement manquées. Presque toutes étaient des remises à zéro de
variables déjà nulles dans nos sessions. Les préparations partent maintenant aussi de mémoires remplies au hasard, comme une vraie
console à la mise sous tension, et ces fautes sont signalées.

Pour le tournoi, l'histoire et ce qui la suit : 184 fautes, dont 170 signalées, 11 sans effet et 3 manquées au premier essai. Une session de générique s'arrêtait trop tôt,
aucun champion n'occupait une place impaire de l'écran de sélection, et l'essai des fautes ne jouait pas la fin pour les dialogues. Les sessions ont été complétées et ces trois fautes sont signalées.

Pour le menu d'essai et la commande 9 : 42 fautes, dont 38 signalées, 3 sans effet et 1 hors de portée (la limite `$1680` de la commande 9 : les pas voisins liraient
hors de l'image et sont exclus). Pour le pilote sonore, voir [audio.md](audio.md#le-pilote-reconstruit-en-c).

### Ce que ces contrôles ne prouvent pas

- Une branche jamais exécutée n'est vérifiée que par la lecture : 357 instructions sur 57 860, dans 46 routines. Une partie
  est du code mort (un saut derrière une condition toujours vraie).
- **Tout n'a pas été vu en jeu.** 383 des 431 routines d'état et 115 des 151 routines d'objet ont été jouées dans le tour. Si l'on
  ajoute les autres parties, 27 états et 31 objets ne l'ont été nulle part (une douzaine d'entre eux ne fait rien) : ils sont
  seulement comparés sur des entrées fabriquées. La liste est dans le rapport du tour.
- 102 des 207 actions de l'ordinateur n'ont pas été choisies dans ces parties. Elles ont le même code que les autres ; seule
  change leur suite d'étapes, et chaque étape a été comparée.
- Hors du tour, qui ne compte pas les appels, 51 outils et étapes n'ont été appelés dans aucune partie, dont `sa1_command_07_lzss`, `sa1_command_09_bitmap`, `sa1_command_11_rle`, et les réglages du niveau et de la
  musique avant un combat (`$02:B844`, `$02:B883`) : ils sont comparés sur des entrées fabriquées. Les 18 décors
  ont été joués dans le tour, et toutes les étapes sauf 24, 30 et 33.
- **Le processeur sonore est simulé** : il répond toujours, tout de suite. Le cas où il ne répond plus n'est essayé que pour les voix,
  sur des entrées fabriquées. Ailleurs, l'original attend sans fin.
- **L'original peut manquer de temps.** Quand une trame dure trop, l'interruption suivante la coupe et fait défiler les bandes de
  vitesse et les voix par-dessus. La console n'a pas de durées : ce cas n'est pas vérifié.
- Une variante impossible dans le jeu est écartée (image ou sorte d'objet inexistante, par exemple). Ces conditions sont
  écrites dans `routines.c`, fonctions `domain_…` ; une condition trop large cacherait un écart.
- **Cône et rotation simple du SA-1.** La sorte 6 des rayons et la commande 12 n'ont été vues dans aucune partie : elles ne sont comparées que sur
  des entrées fabriquées.
- Les durées ne sont pas reproduites. Le jeu réel prend parfois du retard sur une trame ; la console jamais.
- La graine du hasard, `$62`, dépend de ces durées (voir [gameplay.md](gameplay.md#hasard)) : elle est imposée à chaque
  trame, comme les manettes.
- Aucun registre du matériel n'est interprété : la suite des écritures est comparée, pas l'image ni le son.

### Ce qui n'est pas contrôlé

Le C n'appelle plus l'original, ni pour le S-CPU, ni pour le SA-1, ni pour le processeur sonore. 63 instructions, sur les 57 923 connues des deux
premiers, ne sont comparées par aucun contrôle :

| Adresse | Nature | Pourquoi |
|---|---|---|
| `$00:FF01` à `$00:FF11`, `$00:FFF0` | sauts des vecteurs d'interruption | sans équivalent en C : la boucle du moteur appellera directement l'interruption d'image |
| `$00:91F0` | boucle sans fin, vecteur d'une interruption que la console n'utilise pas | arrêt volontaire |
| `$00:94AD` à `$00:94F3` | interruption IRQ du S-CPU | jamais autorisée par le jeu |
| `$00:94D0`, `$00:94F3` | interruption IRQ du SA-1 | même remarque |
| `$00:80BF`, `$00:8865`, `$00:8AFE` | commandes 0, 6 et 8 du SA-1 | vides |

Le moteur natif (phase 5) n'aura besoin d'aucune d'elles.

**Changement de compte.** Jusqu'au jalon précédent, une instruction ne comptait que si sa routine était elle-même au registre. Une routine que l'original
exécute pendant la comparaison d'une autre (par un appel, un saut ou une table) est tout autant comparée : elle est désormais comptée avec celle qui l'atteint.
C'est ce qui fait passer le total de 92 % à 99,9 %, avec le menu d'essai et la commande 9, qui sont, eux, du code nouveau.

### Menu d'essai (mode 0)

`decomp/main_cpu/menus/test_menu.c`. Resté dans la ROM, il n'est ouvert par aucun menu du jeu. Il choisit décor, combattants, mode, ressource, palette, musique et
bruitage, et affiche les ressources une à une. Il est comparé sur quatre sessions qui partent directement de ce mode.

- Ses lignes pour les modes 2 et 3 font planter l'original : ces modes n'existent plus, et la table mène en `$00:0000`. Le C ne fait rien ; cas exclu.
- Sa page 2 est vide : y chercher une ligne tourne sans fin, dans l'original comme dans le C. Cas exclu.
- Ses deux réglages à deux valeurs (`$0693`, `$0694`) ne sont lus nulle part ailleurs.

### Commande 9 du SA-1

`decomp/sa1_cpu/zoom.c`. Elle dessine jusqu'à quatre images de 64 × 32 points, agrandies ou réduites, dans la BW-RAM vue comme une image. Rien ne l'appelle : c'est un reste d'une
version antérieure. Les images qu'elle lirait en banque `$07` n'y sont plus, et la zone qu'elle remplit sert maintenant aux historiques des manettes. Sa première
ligne part un point trop à gauche ; le C reproduit ce défaut. Elle n'est comparée que sur des entrées fabriquées.

### Pilote sonore

Un autre programme, pour un autre processeur, avec son propre contrôle : voir [audio.md](audio.md#le-pilote-reconstruit-en-c).

## Particularités de l'original, conservées

Vérifiées par la comparaison ; les corriger changerait le jeu.

- **Ordinateur : deux décisions jamais prises.** `$2A:AD89` rend toujours « décision prise », donc `$2A:ADD3` et `$2A:AE03`, essayées
  après elle, ne servent jamais. Les deux lignes de table qu'elles liraient non plus.
- **Ordinateur : étape à l'envers.** `$2A:E34B` semble faite pour tenir « bas » 90 trames, mais sa comparaison est inversée : l'étape passe aussitôt.
- **Ordinateur : liste mal lue.** `$2A:BF97` lit par groupes de trois octets une liste écrite par paires état et durée : la durée
  n'est jamais respectée et les états suivants sont manqués.
- **Ordinateur : cas prévus, jamais possibles.** `$2A:E3AC` garde accroupi, et debout seulement contre un genre d'action
  qu'aucun état ne porte. `$2A:ACCD` compare à 12 un tirage déjà limité à 8.
- **Ordinateur : retenue au lieu d'une comparaison.** `$2A:B2AF` masque l'état puis teste la retenue, qui vient d'une routine
  précédente ; elle vaut toujours 0 à cet endroit. Le C suppose cette valeur.
- **Le joueur 2 a un avantage.** Après un coup du joueur 1, le SA-1 ne regarde plus ses projectiles pour cette trame ; après un
  coup du joueur 2, un saut différent fait que les siens sont regardés aussi (`$2A:811E`).
- **Double appui.** `$0D:FE5D` remonte l'historique sans fixer `$1C`, qui dit à qui il est. Pour le joueur 2, la recherche
  peut passer dans celui du joueur 1.
- **Bruit de coup unique.** `$0D:D189` calcule une place dans une table de bruits, puis lit toujours la première case.
- **Riposte pendant l'arrêt sur image.** `$0D:DDC8` cherche des boutons avec un masque dont l'octet haut (`$03`) vient d'une
  routine précédente. S'il trouve, il rend X modifié ; ses appelants le rechargent.
- **État `$D3` du personnage 5.** `$20:E56F` prend Y pour l'adresse de l'adversaire sans l'avoir fixé. Y contient la
  position de lecture de l'animation : le code peut modifier deux octets de la page directe.
- **Corps qui se repoussent.** Un saut manque dans `$2A:8A66` : dans un des deux sens, le cas 1 continue
  dans le cas 2.
- **Plus de place d'objet.** Quand deux projectiles se heurtent (`$2A:8C4A`), l'étincelle est écrite après la dernière place,
  en `$33B0`, si les cinq places du joueur 2 sont prises.
- **Rayon du joueur 1.** `$0F:F1BC` et `$0F:F1F3` règlent toujours le rayon du joueur 1, même si le joueur 2 les appelle ;
  `$0F:C3C9` règle toujours celui du joueur 2.
- **Places du joueur 2.** Après certains projectiles du personnage 8 (sortes `$12` et `$13`), l'éclat est toujours cherché
  parmi les places du joueur 2 ; la prise par la sorte `$04` cherche au même endroit la tête de rayon à enlever.
- **Places non vérifiées.** Plusieurs techniques créent un objet sans regarder s'il reste une place (`$20:D7B8`, `$20:8F8D`,
  `$0F:D400`, `$10:D5BB`) : elles écrivent alors après la dernière, ou laissent un mot sur la pile.
- **Tailles confondues.** `$20:A6F2` exécute en 16 bits du code prévu pour 8 ; `$0F:DA46` ne copie que les octets bas ; dans la
  boule de `$2A:9080`, un effacement sur 16 bits emporte aussi l'octet +$26 du lanceur.
- **Restes de la routine précédente.** `$20:DFBF` lit `$01` sans l'avoir fixé : c'est l'octet haut laissé par `$0F:8037`. L'état `$D3` du
  personnage 5 donne à l'adversaire une vitesse verticale lue en `$08`, sans l'avoir écrite. Elle dépend donc du décor : dans les
  décors 6 à 8, `$00:C04D` y a laissé 0 ; ailleurs, le mot vient du dernier graphisme chargé. `$0F:CDA7` se sert d'un Y ancien. **Écarts connus** : si un coup
  touche un combattant dans l'état `$53`, ou le personnage 5 dans l'état `$BA` ou `$D3`, sans changer cet état, l'original y prend un Y laissé
  par le calcul du coup, et le C celui de l'animation. Il faudrait un objet sans réaction prévue ; nous ne l'avons pas vu en jeu. Pour `$0F:CDA7`, le C prend le propriétaire de l'objet. L'original ne diffère que contre le personnage 3, cas exclu de la comparaison.
- **Vitesses inégales.** Quelques techniques avancent de 1,875 point vers un côté et de 2 vers l'autre.
- **Fenêtres des rayons.** `$2A:A333` efface les tables par une copie qui se recouvre ; elle déborde sur deux octets, en `$6916` et `$6A97`.
- **Étapes vides.** La table des étapes contient 25, 26 et 27, qui mèneraient en `$0E:0000`. Aucune écriture directe de ces numéros dans la ROM (`lda #n`, `sta $37`).
- **Rayons : boucles sans fin possibles.** Quand le haut d'un rayon est au-dessus de l'écran, les sortes 1 et 3 (`$2A:A539` revient en
  `$2A:A4D4`) et la sorte 6 (`$2A:A9D1` revient en `$2A:A963`) recommencent sans fin. Le jeu place toujours ces rayons plus bas. **Écart voulu** : le C, lui,
  dessine la partie visible ; ce cas est exclu de la comparaison.
- **Table trop courte.** `$2A:901B`, suites d'un projectile qui touche, n'a que cinq entrées pour les sept sortes de la famille 2. Les sortes 5 et 6 sauteraient au
  hasard si elles touchaient ; le C ne fait rien. Cas exclu de la comparaison.
- **Réglage du ki.** La limite basse est 17 pour le joueur 1 et 16 pour le joueur 2 (`$02:B6F7`). De 10 en 10 depuis 400, tous deux s'arrêtent à 10.
- **Essai des voix.** `$02:859B` lance une voix sans fixer X, qui garde le reste de l'affichage du logo. Le C passe cette valeur, `$80`.
- **Un octet de trop.** `$00:98AE` efface les palettes et l'octet qui suit, en `$0300`.
- **Diviseur sur deux octets.** Les fondus (`$02:896F`) écrivent 16 en `$4206` sur 16 bits et mettent donc aussi `$4207` à zéro.
- **Variables inutiles.** `$1A23` et `$1A25` sont écrites par l'écran de sélection et ne sont lues nulle part.
- **Tournoi : trait arrêté trop tôt.** Vers une demi-finale, l'animation du trait s'arrête au cran 60, mais le tableau redessiné utilise l'image 59.
- **Tournoi : Freezer.** Vainqueur d'un combat tiré au hasard, il dit la voix `$2A`, d'un autre rang que celles des neuf autres.
- **Histoire : combat 2 jamais joué.** La scène d'avant le combat 3 augmente le compteur une fois de trop (`$02:DDC9`). Les tables gardent ce combat, et sa défaite
  mènerait à une scène sans code (`$02:0000`).
- **Histoire : textes jamais tout à fait noirs.** `$02:E5D2` réutilise deux fondus ; les couleurs du texte restent un cran au-dessus du noir.
- **Histoire : voix.** La préparation des scènes charge les voix de Goku pour les deux combattants, quels qu'ils soient.
- **« Continuer » : curseur.** Sa place dépend en partie de `$02` et `$03`, laissés par une routine précédente.
- **Fin : boules dessinées deux fois.** Chaque trame dessine deux fois les mêmes sprites. La préparation (`$02:EFD7`) fait aussi un tour de boucle de trop et
  écrit en `$00:8000`, dans la ROM, ce qui est sans effet.
- **Dernier écran : aucune sortie.** Son étape 9 mènerait au titre, mais l'étape 8 n'y passe jamais : il faut éteindre la console.
- **Dernier écran : étoiles.** Huit suites de places de départ étaient prévues (`$02:FE24`) ; leurs huit pointeurs sont identiques, donc une seule sert.
- **Réaction commune.** `$0F:E81F` met toujours aussi le joueur 2 dans l'état `$FA`.

## Fonctions reconstruites

Table écrite par `PYTHONPATH=tools python3 -m verification.decomp table`, à partir du registre et des commentaires du C.

<!-- registre -->
| Adresse | Processeur | Fonction | Fichier |
|---|---|---|---|
| `$00:98C4` | S-CPU | `music_samples_load` | `decomp/audio/sound.c` |
| `$00:98EB` | S-CPU | `fighter_sounds_load` | `decomp/audio/sound.c` |
| `$00:D85D` | S-CPU | `sound_reset` | `decomp/audio/sound.c` |
| `$00:D879` | S-CPU | `sound_effect_send` | `decomp/audio/sound.c` |
| `$00:D8AF` | S-CPU | `sound_command_send` | `decomp/audio/sound.c` |
| `$00:D8DF` | S-CPU | `sound_command_wait` | `decomp/audio/sound.c` |
| `$00:D914` | S-CPU | `sound_upload` | `decomp/audio/sound.c` |
| `$00:D980` | S-CPU | `sound_upload_at` | `decomp/audio/sound.c` |
| `$00:DA00` | S-CPU | `voice_stop` | `decomp/audio/sound.c` |
| `$00:DA04` | S-CPU | `voice_refill` | `decomp/audio/sound.c` |
| `$00:DA1D` | S-CPU | `voice_step` | `decomp/audio/sound.c` |
| `$00:DA52` | S-CPU | `voice_send` | `decomp/audio/sound.c` |
| `$00:DDA2` | S-CPU | `sound_restart` | `decomp/audio/sound.c` |
| `$00:DDAA` | S-CPU | `sound_queues_clear` | `decomp/audio/sound.c` |
| `$00:DDC3` | S-CPU | `sound_queue_flush` | `decomp/audio/sound.c` |
| `$00:DE0A` | S-CPU | `music_load` | `decomp/audio/sound.c` |
| `$00:DE13` | S-CPU | `sound_bank_load` | `decomp/audio/sound.c` |
| `$00:DE31` | S-CPU | `sound_effect_queue` | `decomp/audio/sound.c` |
| `$00:DE5A` | S-CPU | `music_play` | `decomp/audio/sound.c` |
| `$00:DE6F` | S-CPU | `music_queue` | `decomp/audio/sound.c` |
| `$00:DE9F` | S-CPU | `voice_play` | `decomp/audio/sound.c` |
| `$00:DF40` | S-CPU | `music_fade` | `decomp/audio/sound.c` |
| `$0D:D82E` | S-CPU | `fighter_sound` | `decomp/audio/sound.c` |
| `$00:995B` | S-CPU | `multiply_8x16` | `decomp/data/entries.c` |
| `$00:B265` | S-CPU | `resource_entry` | `decomp/data/entries.c` |
| `$00:B2AB` | S-CPU | `resource_load` | `decomp/data/entries.c` |
| `$00:B2D6` | S-CPU | `palette_entry` | `decomp/data/entries.c` |
| `$00:B2F9` | S-CPU | `palette_load_entry` | `decomp/data/entries.c` |
| `$00:B2FC` | S-CPU | `palette_load` | `decomp/data/entries.c` |
| `$0D:D7E5` | S-CPU | `move_data_find` | `decomp/data/entries.c` |
| `$0D:D905` | S-CPU | `object_free_slot` | `decomp/data/objects.c` |
| `$0D:D905` | SA-1 | `object_free_slot` | `decomp/data/objects.c` |
| `$0D:D932` | SA-1 | `object_effect_slot` | `decomp/data/objects.c` |
| `$0D:DE6C` | S-CPU | `object_dust` | `decomp/data/objects.c` |
| `$0D:EB45` | S-CPU | `object_spawn_on_screen` | `decomp/data/objects.c` |
| `$0F:B4ED` | S-CPU | `object_destroy` | `decomp/data/objects.c` |
| `$0F:B4ED` | SA-1 | `object_destroy` | `decomp/data/objects.c` |
| `$0F:B613` | S-CPU | `object_owner` | `decomp/data/objects.c` |
| `$0F:B613` | SA-1 | `object_owner` | `decomp/data/objects.c` |
| `$00:8A68` | SA-1 | `sa1_command_07_lzss` | `decomp/graphics/compression.c` |
| `$00:8E01` | SA-1 | `sa1_command_11_rle` | `decomp/graphics/compression.c` |
| `$00:8E5A` | SA-1 | `sa1_command_13_lz16` | `decomp/graphics/compression.c` |
| `$00:D7C8` | S-CPU | `lzss_decode` | `decomp/graphics/compression.c` |
| `$00:959C` | S-CPU | `display_reset` | `decomp/graphics/display.c` |
| `$00:9619` | S-CPU | `display_registers_send` | `decomp/graphics/display.c` |
| `$00:967C` | S-CPU | `nmi_enable` | `decomp/graphics/display.c` |
| `$00:969B` | S-CPU | `wait_vblank` | `decomp/graphics/display.c` |
| `$00:96A6` | S-CPU | `nmi_disable` | `decomp/graphics/display.c` |
| `$00:96E8` | S-CPU | `display_off` | `decomp/graphics/display.c` |
| `$00:96F4` | S-CPU | `scroll_reset` | `decomp/graphics/display.c` |
| `$00:96FC` | S-CPU | `scroll_send` | `decomp/graphics/display.c` |
| `$00:98AE` | S-CPU | `palettes_clear` | `decomp/graphics/display.c` |
| `$00:9E20` | S-CPU | `sprite_draw` | `decomp/graphics/display.c` |
| `$00:9EE4` | S-CPU | `sprites_finish` | `decomp/graphics/display.c` |
| `$00:A21C` | S-CPU | `vram_queue_flush` | `decomp/graphics/display.c` |
| `$00:A30E` | S-CPU | `upload_buffer_send` | `decomp/graphics/display.c` |
| `$00:A35A` | S-CPU | `vram_upload_7e8000` | `decomp/graphics/display.c` |
| `$00:A39D` | S-CPU | `map_upload` | `decomp/graphics/display.c` |
| `$00:A3D0` | S-CPU | `windows_open_left` | `decomp/graphics/display.c` |
| `$00:A40A` | S-CPU | `windows_open_right` | `decomp/graphics/display.c` |
| `$02:FEFE` | S-CPU | `sprite_draw_top` | `decomp/graphics/display.c` |
| `$0D:DF40` | S-CPU | `palette_save` | `decomp/graphics/display.c` |
| `$0D:DF64` | S-CPU | `palette_fade_step` | `decomp/graphics/display.c` |
| `$01:8369` | S-CPU | `fighter_graphics_update` | `decomp/graphics/graphics.c` |
| `$01:8382` | S-CPU | `fighter_graphics_load` | `decomp/graphics/graphics.c` |
| `$01:8418` | S-CPU | `fighter_extra_restore` | `decomp/graphics/graphics.c` |
| `$01:84B3` | S-CPU | `fighter_extra_graphics_load` | `decomp/graphics/graphics.c` |
| `$01:84EF` | S-CPU | `fighter_extra_palette_load` | `decomp/graphics/graphics.c` |
| `$0D:E041` | S-CPU | `fighter_palette_flash` | `decomp/graphics/graphics.c` |
| `$00:C430` | S-CPU | `hud_load` | `decomp/graphics/hud.c` |
| `$00:C4A5` | S-CPU | `hud_names` | `decomp/graphics/hud.c` |
| `$00:C4B5` | S-CPU | `hud_name` | `decomp/graphics/hud.c` |
| `$00:C57D` | S-CPU | `hud_ki_update` | `decomp/graphics/hud.c` |
| `$00:C5CE` | S-CPU | `hud_ki_colors` | `decomp/graphics/hud.c` |
| `$00:C5FC` | S-CPU | `hud_ki_number` | `decomp/graphics/hud.c` |
| `$00:C62D` | S-CPU | `hud_ki_bar` | `decomp/graphics/hud.c` |
| `$00:C6DE` | S-CPU | `hud_ki_color` | `decomp/graphics/hud.c` |
| `$00:C71C` | S-CPU | `hud_recharge_update` | `decomp/graphics/hud.c` |
| `$00:C731` | S-CPU | `hud_recharge_number` | `decomp/graphics/hud.c` |
| `$02:88BF` | S-CPU | `palettes_keep` | `decomp/graphics/palettes.c` |
| `$02:890C` | S-CPU | `palettes_fade_in` | `decomp/graphics/palettes.c` |
| `$02:8940` | S-CPU | `palettes_fade_out` | `decomp/graphics/palettes.c` |
| `$02:896F` | S-CPU | `palettes_scale` | `decomp/graphics/palettes.c` |
| `$02:93B4` | S-CPU | `palette_scripts_step` | `decomp/graphics/palettes.c` |
| `$00:9EEE` | S-CPU | `floor_tiles_unpack` | `decomp/graphics/stage.c` |
| `$00:9F46` | S-CPU | `floor_interleave` | `decomp/graphics/stage.c` |
| `$00:9F7B` | S-CPU | `floor_map_unpack` | `decomp/graphics/stage.c` |
| `$00:B667` | S-CPU | `stage_set` | `decomp/graphics/stage.c` |
| `$00:B683` | S-CPU | `stage_load` | `decomp/graphics/stage.c` |
| `$00:BBC4` | S-CPU | `stage_entry` | `decomp/graphics/stage.c` |
| `$00:C15F` | S-CPU | `stage_animate` | `decomp/graphics/stage.c` |
| `$00:9A3C` | S-CPU | `decimal_split` | `decomp/graphics/text_map.c` |
| `$00:9A4F` | S-CPU | `decimal_split` | `decomp/graphics/text_map.c` |
| `$00:B341` | S-CPU | `map_clear` | `decomp/graphics/text_map.c` |
| `$00:B367` | S-CPU | `text_draw` | `decomp/graphics/text_map.c` |
| `$00:B3B1` | S-CPU | `text_draw_line` | `decomp/graphics/text_map.c` |
| `$00:B3D8` | S-CPU | `tile16_write` | `decomp/graphics/text_map.c` |
| `$02:886F` | S-CPU | `line_color` | `decomp/graphics/text_map.c` |
| `$02:8898` | S-CPU | `line_color` | `decomp/graphics/text_map.c` |
| `$02:B12A` | S-CPU | `map_block_copy` | `decomp/graphics/text_map.c` |
| `$02:B38B` | S-CPU | `map_block_add` | `decomp/graphics/text_map.c` |
| `$02:B3B4` | S-CPU | `map_block_add` | `decomp/graphics/text_map.c` |
| `$02:B657` | S-CPU | `digits_draw` | `decomp/graphics/text_map.c` |
| `$02:B8C1` | S-CPU | `tile16_place` | `decomp/graphics/text_map.c` |
| `$00:9342` | S-CPU | `frame_interrupt` | `decomp/interrupts/frame.c` |
| `$00:96B2` | S-CPU | `pads_read` | `decomp/interrupts/frame.c` |
| `$01:8597` | S-CPU | `fighter_animate` | `decomp/main_cpu/animation.c` |
| `$01:85FD` | S-CPU | `animation_step` | `decomp/main_cpu/animation.c` |
| `$20:E56F` | S-CPU | `piccolo_state_d3` | `decomp/main_cpu/animation.c` |
| `$00:A002` | S-CPU | `rotation_set` | `decomp/main_cpu/camera.c` |
| `$00:BC8C` | S-CPU | `background_scroll_unbounded` | `decomp/main_cpu/camera.c` |
| `$00:BC94` | S-CPU | `background_scroll` | `decomp/main_cpu/camera.c` |
| `$00:BEF1` | S-CPU | `background_loop` | `decomp/main_cpu/camera.c` |
| `$00:BF6D` | S-CPU | `camera_publish` | `decomp/main_cpu/camera.c` |
| `$10:D0FF` | S-CPU | `buu_state_0a` | `decomp/main_cpu/characters/buu.c` |
| `$10:D155` | S-CPU | `buu_state_0c` | `decomp/main_cpu/characters/buu.c` |
| `$10:D1C1` | S-CPU | `buu_state_3e` | `decomp/main_cpu/characters/buu.c` |
| `$10:D1D9` | S-CPU | `buu_state_90` | `decomp/main_cpu/characters/buu.c` |
| `$10:D1EF` | S-CPU | `buu_state_92` | `decomp/main_cpu/characters/buu.c` |
| `$10:D236` | S-CPU | `buu_state_93` | `decomp/main_cpu/characters/buu.c` |
| `$10:D291` | S-CPU | `buu_state_94` | `decomp/main_cpu/characters/buu.c` |
| `$10:D2A9` | S-CPU | `buu_state_97` | `decomp/main_cpu/characters/buu.c` |
| `$10:D2D1` | S-CPU | `buu_state_b5` | `decomp/main_cpu/characters/buu.c` |
| `$10:D307` | S-CPU | `buu_state_9d` | `decomp/main_cpu/characters/buu.c` |
| `$10:D411` | S-CPU | `buu_state_a8` | `decomp/main_cpu/characters/buu.c` |
| `$10:D46C` | S-CPU | `buu_state_a9` | `decomp/main_cpu/characters/buu.c` |
| `$10:D5B7` | S-CPU | `buu_state_af` | `decomp/main_cpu/characters/buu.c` |
| `$10:D5BB` | S-CPU | `buu_state_b0` | `decomp/main_cpu/characters/buu.c` |
| `$10:D6A5` | S-CPU | `buu_state_b4` | `decomp/main_cpu/characters/buu.c` |
| `$10:D845` | S-CPU | `buu_state_b2` | `decomp/main_cpu/characters/buu.c` |
| `$10:D8B5` | S-CPU | `buu_state_b3` | `decomp/main_cpu/characters/buu.c` |
| `$10:D8EB` | S-CPU | `buu_state_b6` | `decomp/main_cpu/characters/buu.c` |
| `$10:D9A1` | S-CPU | `buu_state_b7` | `decomp/main_cpu/characters/buu.c` |
| `$10:DA49` | S-CPU | `buu_state_b8` | `decomp/main_cpu/characters/buu.c` |
| `$10:DD92` | S-CPU | `buu_state_c0` | `decomp/main_cpu/characters/buu.c` |
| `$10:DDD9` | S-CPU | `buu_state_c1` | `decomp/main_cpu/characters/buu.c` |
| `$10:DE14` | S-CPU | `buu_state_c2` | `decomp/main_cpu/characters/buu.c` |
| `$10:DE3E` | S-CPU | `buu_state_c3` | `decomp/main_cpu/characters/buu.c` |
| `$10:DE68` | S-CPU | `buu_state_c4` | `decomp/main_cpu/characters/buu.c` |
| `$10:DEA3` | S-CPU | `buu_state_c8` | `decomp/main_cpu/characters/buu.c` |
| `$10:DECD` | S-CPU | `buu_state_c4` | `decomp/main_cpu/characters/buu.c` |
| `$10:DF08` | S-CPU | `buu_state_ca` | `decomp/main_cpu/characters/buu.c` |
| `$10:DF32` | S-CPU | `buu_state_d0` | `decomp/main_cpu/characters/buu.c` |
| `$10:DF85` | S-CPU | `buu_state_d1` | `decomp/main_cpu/characters/buu.c` |
| `$10:DF9F` | S-CPU | `buu_state_f4` | `decomp/main_cpu/characters/buu.c` |
| `$10:DFE9` | S-CPU | `buu_state_f6` | `decomp/main_cpu/characters/buu.c` |
| `$10:C10E` | S-CPU | `cell_state_0a` | `decomp/main_cpu/characters/cell.c` |
| `$10:C162` | S-CPU | `cell_state_0c` | `decomp/main_cpu/characters/cell.c` |
| `$10:C1D6` | S-CPU | `cell_state_3c` | `decomp/main_cpu/characters/cell.c` |
| `$10:C28D` | S-CPU | `cell_state_3e` | `decomp/main_cpu/characters/cell.c` |
| `$10:C308` | S-CPU | `cell_state_82` | `decomp/main_cpu/characters/cell.c` |
| `$10:C316` | S-CPU | `cell_state_9d` | `decomp/main_cpu/characters/cell.c` |
| `$10:C48A` | S-CPU | `cell_state_9a` | `decomp/main_cpu/characters/cell.c` |
| `$10:C4E5` | S-CPU | `cell_state_a2` | `decomp/main_cpu/characters/cell.c` |
| `$10:C57B` | S-CPU | `cell_state_a4` | `decomp/main_cpu/characters/cell.c` |
| `$10:C5C1` | S-CPU | `cell_state_a5` | `decomp/main_cpu/characters/cell.c` |
| `$10:C60E` | S-CPU | `cell_state_a6` | `decomp/main_cpu/characters/cell.c` |
| `$10:C763` | S-CPU | `cell_state_a8` | `decomp/main_cpu/characters/cell.c` |
| `$10:C7B8` | S-CPU | `cell_state_a9` | `decomp/main_cpu/characters/cell.c` |
| `$10:C811` | S-CPU | `cell_state_aa` | `decomp/main_cpu/characters/cell.c` |
| `$10:C8FA` | S-CPU | `cell_state_ab` | `decomp/main_cpu/characters/cell.c` |
| `$10:C929` | S-CPU | `cell_state_ac` | `decomp/main_cpu/characters/cell.c` |
| `$10:CB1A` | S-CPU | `cell_state_ad` | `decomp/main_cpu/characters/cell.c` |
| `$10:CDC5` | S-CPU | `cell_state_c0` | `decomp/main_cpu/characters/cell.c` |
| `$10:CDF7` | S-CPU | `cell_state_c0` | `decomp/main_cpu/characters/cell.c` |
| `$10:CE29` | S-CPU | `cell_state_c2` | `decomp/main_cpu/characters/cell.c` |
| `$10:CE4C` | S-CPU | `cell_state_c3` | `decomp/main_cpu/characters/cell.c` |
| `$10:CE6F` | S-CPU | `cell_state_c8` | `decomp/main_cpu/characters/cell.c` |
| `$10:CEE4` | S-CPU | `cell_state_ca` | `decomp/main_cpu/characters/cell.c` |
| `$10:CF59` | S-CPU | `cell_state_d1` | `decomp/main_cpu/characters/cell.c` |
| `$10:D027` | S-CPU | `cell_state_d2` | `decomp/main_cpu/characters/cell.c` |
| `$20:8447` | S-CPU | `goku_state_aa` | `decomp/main_cpu/characters/cell.c` |
| `$10:ADAD` | S-CPU | `freezer_state_0a` | `decomp/main_cpu/characters/freezer.c` |
| `$10:AE35` | S-CPU | `freezer_state_61` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B057` | S-CPU | `freezer_state_23` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B06C` | S-CPU | `freezer_state_3c` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B0EE` | S-CPU | `freezer_state_3e` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B0FC` | S-CPU | `freezer_state_82` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B15A` | S-CPU | `freezer_state_93` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B1B0` | S-CPU | `freezer_state_95` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B22C` | S-CPU | `freezer_state_9b` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B241` | S-CPU | `freezer_state_9d` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B25B` | S-CPU | `freezer_state_9e` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B4A3` | S-CPU | `freezer_state_9f` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B51B` | S-CPU | `freezer_state_a0` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B599` | S-CPU | `freezer_state_a1` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B61D` | S-CPU | `freezer_state_a4` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B6C5` | S-CPU | `freezer_state_a5` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B733` | S-CPU | `freezer_state_a6` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B767` | S-CPU | `freezer_state_a7` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B788` | S-CPU | `freezer_state_a8` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B7E4` | S-CPU | `freezer_state_aa` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B978` | S-CPU | `freezer_state_ab` | `decomp/main_cpu/characters/freezer.c` |
| `$10:B9D4` | S-CPU | `freezer_state_ac` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BA2B` | S-CPU | `freezer_state_ad` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BAB2` | S-CPU | `freezer_state_ae` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BB55` | S-CPU | `freezer_state_af` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BC9C` | S-CPU | `freezer_state_c0` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BCCA` | S-CPU | `freezer_state_c1` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BD05` | S-CPU | `freezer_state_c2` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BD35` | S-CPU | `freezer_state_c3` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BD5F` | S-CPU | `freezer_state_c8` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BD89` | S-CPU | `freezer_state_c9` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BDC4` | S-CPU | `freezer_state_ca` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BE43` | S-CPU | `freezer_state_cc` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BE73` | S-CPU | `freezer_state_cd` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BEEC` | S-CPU | `freezer_state_ce` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BF48` | S-CPU | `freezer_state_d0` | `decomp/main_cpu/characters/freezer.c` |
| `$10:BFBA` | S-CPU | `freezer_state_d3` | `decomp/main_cpu/characters/freezer.c` |
| `$10:C036` | S-CPU | `freezer_state_d4` | `decomp/main_cpu/characters/freezer.c` |
| `$20:A478` | S-CPU | `gohan_state_3c` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A4E3` | S-CPU | `gohan_state_aa` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A5B3` | S-CPU | `gohan_state_69` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A60B` | S-CPU | `gohan_state_82` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A619` | S-CPU | `gohan_state_9d` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A73E` | S-CPU | `gohan_state_a4` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A742` | S-CPU | `gohan_state_cc` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A7A4` | S-CPU | `gohan_state_a5` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A7E4` | S-CPU | `gohan_state_a6` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A877` | S-CPU | `gohan_state_a7` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A8D9` | S-CPU | `gohan_state_a8` | `decomp/main_cpu/characters/gohan.c` |
| `$20:A9C0` | S-CPU | `gohan_state_a9` | `decomp/main_cpu/characters/gohan.c` |
| `$20:AF4A` | S-CPU | `gohan_state_ac` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B065` | S-CPU | `gohan_state_c1` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B095` | S-CPU | `gohan_state_c2` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B0BA` | S-CPU | `gohan_state_c3` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B0DF` | S-CPU | `gohan_state_c9` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B10F` | S-CPU | `gohan_state_ca` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B144` | S-CPU | `gohan_state_a2` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B174` | S-CPU | `gohan_state_ce` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B1E3` | S-CPU | `gohan_state_d0` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B280` | S-CPU | `gohan_state_d1` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B2CE` | S-CPU | `gohan_state_d6` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B315` | S-CPU | `gohan_state_d4` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B357` | S-CPU | `gohan_state_a1` | `decomp/main_cpu/characters/gohan.c` |
| `$20:B38C` | S-CPU | `gohan_state_ae` | `decomp/main_cpu/characters/gohan.c` |
| `$20:8058` | S-CPU | `goku_state_3c` | `decomp/main_cpu/characters/goku.c` |
| `$20:8097` | S-CPU | `goku_state_3f` | `decomp/main_cpu/characters/goku.c` |
| `$20:80D6` | S-CPU | `goku_state_3e` | `decomp/main_cpu/characters/goku.c` |
| `$20:8116` | S-CPU | `goku_state_ab` | `decomp/main_cpu/characters/goku.c` |
| `$20:813C` | S-CPU | `goku_state_d4` | `decomp/main_cpu/characters/goku.c` |
| `$20:81E3` | S-CPU | `goku_state_9d` | `decomp/main_cpu/characters/goku.c` |
| `$20:8358` | S-CPU | `goku_state_a0` | `decomp/main_cpu/characters/goku.c` |
| `$20:83BB` | S-CPU | `goku_state_a8` | `decomp/main_cpu/characters/goku.c` |
| `$20:8530` | S-CPU | `goku_state_9c` | `decomp/main_cpu/characters/goku.c` |
| `$20:8560` | S-CPU | `goku_state_9e` | `decomp/main_cpu/characters/goku.c` |
| `$20:8590` | S-CPU | `goku_state_a2` | `decomp/main_cpu/characters/goku.c` |
| `$20:85E2` | S-CPU | `goku_state_a4` | `decomp/main_cpu/characters/goku.c` |
| `$20:8663` | S-CPU | `goku_state_a5` | `decomp/main_cpu/characters/goku.c` |
| `$20:86CF` | S-CPU | `goku_state_a6` | `decomp/main_cpu/characters/goku.c` |
| `$20:8727` | S-CPU | `goku_state_a7` | `decomp/main_cpu/characters/goku.c` |
| `$20:8771` | S-CPU | `goku_state_ac` | `decomp/main_cpu/characters/goku.c` |
| `$20:87BC` | S-CPU | `goku_state_b1` | `decomp/main_cpu/characters/goku.c` |
| `$20:87FF` | S-CPU | `goku_state_c8` | `decomp/main_cpu/characters/goku.c` |
| `$20:882A` | S-CPU | `goku_state_c9` | `decomp/main_cpu/characters/goku.c` |
| `$20:885C` | S-CPU | `goku_state_ca` | `decomp/main_cpu/characters/goku.c` |
| `$20:888E` | S-CPU | `goku_state_ce` | `decomp/main_cpu/characters/goku.c` |
| `$20:88EB` | S-CPU | `goku_state_d0` | `decomp/main_cpu/characters/goku.c` |
| `$20:8943` | S-CPU | `goku_state_d1` | `decomp/main_cpu/characters/goku.c` |
| `$20:8988` | S-CPU | `goku_state_ad` | `decomp/main_cpu/characters/goku.c` |
| `$20:8A29` | S-CPU | `goku_state_ae` | `decomp/main_cpu/characters/goku.c` |
| `$20:90A6` | S-CPU | `goku_state_c1` | `decomp/main_cpu/characters/goku.c` |
| `$20:90D8` | S-CPU | `goku_state_c2` | `decomp/main_cpu/characters/goku.c` |
| `$20:9114` | S-CPU | `goku_state_c3` | `decomp/main_cpu/characters/goku.c` |
| `$20:B738` | S-CPU | `gotenks_state_3c` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:B803` | S-CPU | `gotenks_state_3e` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:B93C` | S-CPU | `gotenks_state_82` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:B94A` | S-CPU | `gotenks_state_3f` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BA00` | S-CPU | `gotenks_state_93` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BA52` | S-CPU | `gotenks_state_94` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BA6A` | S-CPU | `gotenks_state_95` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BAD6` | S-CPU | `gotenks_state_a1` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BB09` | S-CPU | `gotenks_state_a5` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BB8B` | S-CPU | `gotenks_state_a7` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BC5E` | S-CPU | `gotenks_state_a8` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BD1A` | S-CPU | `gotenks_state_a9` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BD26` | S-CPU | `gotenks_state_aa` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BE10` | S-CPU | `gotenks_state_ac` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BE38` | S-CPU | `gotenks_state_ad` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BE96` | S-CPU | `gotenks_state_ae` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:BEBE` | S-CPU | `gotenks_state_b6` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C155` | S-CPU | `gotenks_state_af` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C1F9` | S-CPU | `gotenks_state_b0` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C278` | S-CPU | `gotenks_state_a9` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C28E` | S-CPU | `gotenks_state_b3` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C2DF` | S-CPU | `gotenks_state_b4` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C3AC` | S-CPU | `gotenks_state_c0` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C3DA` | S-CPU | `gotenks_state_c1` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C408` | S-CPU | `gotenks_state_c2` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C42F` | S-CPU | `gotenks_state_c3` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C484` | S-CPU | `gotenks_state_ce` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C499` | S-CPU | `gotenks_state_d0` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C4AE` | S-CPU | `gotenks_state_d1` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C522` | S-CPU | `gotenks_state_d4` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C5AB` | S-CPU | `gotenks_state_d8` | `decomp/main_cpu/characters/gotenks.c` |
| `$20:C5ED` | S-CPU | `gotenks_state_da` | `decomp/main_cpu/characters/gotenks.c` |
| `$0F:E8C7` | S-CPU | `mr_buu_state_0c` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:E913` | S-CPU | `mr_buu_state_19` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:E965` | S-CPU | `mr_buu_state_1b` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:E9E7` | S-CPU | `mr_buu_state_1c` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EABC` | S-CPU | `mr_buu_state_3e` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EAC8` | S-CPU | `mr_buu_state_82` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EBE8` | S-CPU | `mr_buu_state_94` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EBFC` | S-CPU | `mr_buu_state_95` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EC60` | S-CPU | `mr_buu_state_9d` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EE42` | S-CPU | `mr_buu_state_9e` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EEBB` | S-CPU | `mr_buu_state_a1` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EF31` | S-CPU | `mr_buu_state_a4` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:EF88` | S-CPU | `mr_buu_state_b1` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F2B3` | S-CPU | `mr_buu_state_a6` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F336` | S-CPU | `mr_buu_state_a8` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F3E8` | S-CPU | `mr_buu_state_aa` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F498` | S-CPU | `mr_buu_state_ac` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F4DF` | S-CPU | `mr_buu_state_ad` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F589` | S-CPU | `mr_buu_state_c0` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F5B7` | S-CPU | `mr_buu_state_c1` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F5F2` | S-CPU | `mr_buu_state_c2` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F654` | S-CPU | `mr_buu_state_c4` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F68F` | S-CPU | `mr_buu_state_ca` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F6D0` | S-CPU | `mr_buu_state_d3` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F75D` | S-CPU | `mr_buu_state_ae` | `decomp/main_cpu/characters/mr_buu.c` |
| `$0F:F827` | S-CPU | `mr_buu_state_af` | `decomp/main_cpu/characters/mr_buu.c` |
| `$20:D9C5` | S-CPU | `piccolo_state_3c` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DA17` | S-CPU | `piccolo_state_3e` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DA35` | S-CPU | `piccolo_state_82` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DA5B` | S-CPU | `piccolo_state_93` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DA73` | S-CPU | `piccolo_state_9d` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DC1B` | S-CPU | `piccolo_state_9e` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DC60` | S-CPU | `piccolo_state_a1` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DC93` | S-CPU | `piccolo_state_a2` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:DCEC` | S-CPU | `piccolo_state_a4` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E06E` | S-CPU | `piccolo_state_a5` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E0B0` | S-CPU | `piccolo_state_a8` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E0C7` | S-CPU | `piccolo_state_ab` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E0F2` | S-CPU | `piccolo_state_ac` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E11D` | S-CPU | `piccolo_state_ad` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E169` | S-CPU | `piccolo_state_ae` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E1AB` | S-CPU | `piccolo_state_b1` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E1C2` | S-CPU | `piccolo_state_b4` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E1ED` | S-CPU | `piccolo_state_b5` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E218` | S-CPU | `piccolo_state_b6` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E264` | S-CPU | `piccolo_state_b7` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E2A7` | S-CPU | `piccolo_state_b8` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E3F3` | S-CPU | `piccolo_state_bc` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E4C6` | S-CPU | `piccolo_state_b9` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E4EB` | S-CPU | `piccolo_state_ba` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E5DB` | S-CPU | `piccolo_state_d6` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E605` | S-CPU | `piccolo_state_be` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E6D6` | S-CPU | `piccolo_state_bf` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E9A6` | S-CPU | `piccolo_state_c0` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:E9D8` | S-CPU | `piccolo_state_c1` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:EA0A` | S-CPU | `piccolo_state_c2` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:EA41` | S-CPU | `piccolo_state_c3` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:EA88` | S-CPU | `piccolo_state_cd` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:EAB2` | S-CPU | `piccolo_state_d0` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:EAC9` | S-CPU | `piccolo_state_d8` | `decomp/main_cpu/characters/piccolo.c` |
| `$20:EB76` | S-CPU | `piccolo_state_d9` | `decomp/main_cpu/characters/piccolo.c` |
| `$0F:E897` | S-CPU | `piccolo_mr_buu_state_0a` | `decomp/main_cpu/characters/shared.c` |
| `$0F:EAB0` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$0F:EC56` | S-CPU | `shared_state_b2` | `decomp/main_cpu/characters/shared.c` |
| `$0F:EF7E` | S-CPU | `shared_state_b2` | `decomp/main_cpu/characters/shared.c` |
| `$0F:F48C` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$0F:F62A` | S-CPU | `vegeta_mr_buu_state_c3` | `decomp/main_cpu/characters/shared.c` |
| `$0F:F751` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$10:ADF5` | S-CPU | `freezer_cell_state_6b` | `decomp/main_cpu/characters/shared.c` |
| `$10:AE5F` | S-CPU | `gotenks_vegetto_freezer_state_0c` | `decomp/main_cpu/characters/shared.c` |
| `$10:AF0A` | S-CPU | `gohan_freezer_state_1b` | `decomp/main_cpu/characters/shared.c` |
| `$10:B10A` | S-CPU | `gotenks_freezer_state_92` | `decomp/main_cpu/characters/shared.c` |
| `$10:B611` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$10:C4B2` | S-CPU | `goku_cell_state_9f` | `decomp/main_cpu/characters/shared.c` |
| `$10:D1CF` | S-CPU | `goku_buu_state_82` | `decomp/main_cpu/characters/shared.c` |
| `$10:D69B` | S-CPU | `shared_state_b2` | `decomp/main_cpu/characters/shared.c` |
| `$20:8004` | S-CPU | `goku_vegeta_cell_state_0a` | `decomp/main_cpu/characters/shared.c` |
| `$20:810A` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:8182` | S-CPU | `shared_state_0c` | `decomp/main_cpu/characters/shared.c` |
| `$20:81D9` | S-CPU | `goku_buu_state_82` | `decomp/main_cpu/characters/shared.c` |
| `$20:8325` | S-CPU | `goku_cell_state_9f` | `decomp/main_cpu/characters/shared.c` |
| `$20:8388` | S-CPU | `goku_vegeta_state_a1` | `decomp/main_cpu/characters/shared.c` |
| `$20:9074` | S-CPU | `goku_gohan_vegetto_state_c0` | `decomp/main_cpu/characters/shared.c` |
| `$20:9162` | S-CPU | `goku_vegeta_cell_state_0a` | `decomp/main_cpu/characters/shared.c` |
| `$20:9706` | S-CPU | `goku_vegeta_state_a1` | `decomp/main_cpu/characters/shared.c` |
| `$20:99D7` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:9B5A` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:A020` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:A100` | S-CPU | `vegeta_mr_buu_state_c3` | `decomp/main_cpu/characters/shared.c` |
| `$20:A39D` | S-CPU | `shared_state_0c` | `decomp/main_cpu/characters/shared.c` |
| `$20:A3F4` | S-CPU | `gohan_freezer_state_1b` | `decomp/main_cpu/characters/shared.c` |
| `$20:B033` | S-CPU | `goku_gohan_vegetto_state_c0` | `decomp/main_cpu/characters/shared.c` |
| `$20:B2FD` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:B309` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:B33F` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:B34B` | S-CPU | `gohan_vegetto_state_94` | `decomp/main_cpu/characters/shared.c` |
| `$20:B68B` | S-CPU | `gohan_gotenks_state_0a` | `decomp/main_cpu/characters/shared.c` |
| `$20:B6E1` | S-CPU | `gotenks_vegetto_freezer_state_0c` | `decomp/main_cpu/characters/shared.c` |
| `$20:B9AE` | S-CPU | `gotenks_freezer_state_92` | `decomp/main_cpu/characters/shared.c` |
| `$20:BB7F` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:BD5A` | S-CPU | `gohan_gotenks_state_9e` | `decomp/main_cpu/characters/shared.c` |
| `$20:C284` | S-CPU | `shared_state_b2` | `decomp/main_cpu/characters/shared.c` |
| `$20:C36E` | S-CPU | `gotenks_vegetto_state_b5` | `decomp/main_cpu/characters/shared.c` |
| `$20:C456` | S-CPU | `gohan_gotenks_state_c4` | `decomp/main_cpu/characters/shared.c` |
| `$20:C504` | S-CPU | `gotenks_vegetto_state_d2` | `decomp/main_cpu/characters/shared.c` |
| `$20:C5A1` | S-CPU | `shared_state_b2` | `decomp/main_cpu/characters/shared.c` |
| `$20:CB49` | S-CPU | `shared_state_b2` | `decomp/main_cpu/characters/shared.c` |
| `$20:CE13` | S-CPU | `goku_gohan_vegetto_state_c0` | `decomp/main_cpu/characters/shared.c` |
| `$20:D102` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:D10E` | S-CPU | `gohan_vegetto_state_94` | `decomp/main_cpu/characters/shared.c` |
| `$20:D817` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:D93E` | S-CPU | `piccolo_mr_buu_state_0a` | `decomp/main_cpu/characters/shared.c` |
| `$20:D96E` | S-CPU | `shared_state_0c` | `decomp/main_cpu/characters/shared.c` |
| `$20:E3E7` | S-CPU | `shared_state_a9` | `decomp/main_cpu/characters/shared.c` |
| `$20:9139` | S-CPU | `vegeta_state_03` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:91B6` | S-CPU | `vegeta_state_0c` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:920D` | S-CPU | `vegeta_state_3c` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9257` | S-CPU | `vegeta_state_3e` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9272` | S-CPU | `vegeta_state_82` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9280` | S-CPU | `vegeta_state_93` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:92C9` | S-CPU | `vegeta_state_95` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:92DF` | S-CPU | `vegeta_state_9c` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9385` | S-CPU | `vegeta_state_9d` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:95B1` | S-CPU | `vegeta_state_9e` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:967F` | S-CPU | `vegeta_state_9f` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9739` | S-CPU | `vegeta_state_a2` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:97C7` | S-CPU | `vegeta_state_a4` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9885` | S-CPU | `vegeta_state_a5` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:993A` | S-CPU | `vegeta_state_a6` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9978` | S-CPU | `vegeta_state_a7` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:99E3` | S-CPU | `vegeta_state_a9` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9A09` | S-CPU | `vegeta_state_ab` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9A43` | S-CPU | `vegeta_state_ac` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9AFA` | S-CPU | `vegeta_state_b5` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9B3B` | S-CPU | `vegeta_state_ad` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9B66` | S-CPU | `vegeta_state_ae` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9D29` | S-CPU | `vegeta_state_af` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:9DB6` | S-CPU | `vegeta_state_b2` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A02C` | S-CPU | `vegeta_state_b1` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A076` | S-CPU | `vegeta_state_c0` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A0A9` | S-CPU | `vegeta_state_c1` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A0D6` | S-CPU | `vegeta_state_c2` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A12A` | S-CPU | `vegeta_state_c4` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A15D` | S-CPU | `vegeta_state_c8` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A190` | S-CPU | `vegeta_state_c9` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A1C3` | S-CPU | `vegeta_state_cb` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A200` | S-CPU | `vegeta_state_cc` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A2BE` | S-CPU | `vegeta_state_cd` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A31F` | S-CPU | `vegeta_state_d2` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A334` | S-CPU | `vegeta_state_ad` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:A353` | S-CPU | `vegeta_state_d6` | `decomp/main_cpu/characters/vegeta.c` |
| `$20:C637` | S-CPU | `vegetto_state_0a` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C687` | S-CPU | `vegetto_state_0c` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C6E0` | S-CPU | `vegetto_state_95` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C758` | S-CPU | `vegetto_state_aa` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C806` | S-CPU | `vegetto_state_a7` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C85C` | S-CPU | `vegetto_state_cf` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C8A2` | S-CPU | `vegetto_state_a4` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C909` | S-CPU | `vegetto_state_cc` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C95A` | S-CPU | `vegetto_state_93` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C98A` | S-CPU | `vegetto_state_a5` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C98E` | S-CPU | `vegetto_state_cd` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:C9EA` | S-CPU | `vegetto_state_a6` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CB53` | S-CPU | `vegetto_state_ce` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CC0D` | S-CPU | `vegetto_state_a8` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CC68` | S-CPU | `vegetto_state_a9` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CCFC` | S-CPU | `vegetto_state_d0` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CD51` | S-CPU | `vegetto_state_d1` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CDE1` | S-CPU | `vegetto_state_c1` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CE45` | S-CPU | `vegetto_state_c2` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CE6A` | S-CPU | `vegetto_state_c3` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CEA1` | S-CPU | `vegetto_state_cb` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:CED3` | S-CPU | `vegetto_state_9d` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D0BE` | S-CPU | `vegetto_state_af` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D11A` | S-CPU | `vegetto_state_d4` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D172` | S-CPU | `vegetto_state_d5` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D202` | S-CPU | `vegetto_state_b0` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D28E` | S-CPU | `vegetto_state_b1` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D823` | S-CPU | `vegetto_state_ae` | `decomp/main_cpu/characters/vegetto.c` |
| `$20:D90C` | S-CPU | `vegetto_state_3c` | `decomp/main_cpu/characters/vegetto.c` |
| `$0D:DCC2` | S-CPU | `fighter_late_charge` | `decomp/main_cpu/commands.c` |
| `$0D:DCDF` | S-CPU | `fighter_late_command` | `decomp/main_cpu/commands.c` |
| `$0D:DD39` | S-CPU | `fighter_freeze_step` | `decomp/main_cpu/commands.c` |
| `$0D:ED07` | S-CPU | `fighters_input` | `decomp/main_cpu/commands.c` |
| `$0D:EDB2` | S-CPU | `input_history_push_1` | `decomp/main_cpu/commands.c` |
| `$0D:EDD5` | S-CPU | `input_history_push_2` | `decomp/main_cpu/commands.c` |
| `$0D:EDF8` | S-CPU | `command_match` | `decomp/main_cpu/commands.c` |
| `$0D:EF8D` | S-CPU | `command_blocked_by_object` | `decomp/main_cpu/commands.c` |
| `$0D:F085` | S-CPU | `command_follow_up` | `decomp/main_cpu/commands.c` |
| `$0D:F2CC` | S-CPU | `input_history_back` | `decomp/main_cpu/commands.c` |
| `$0D:F588` | S-CPU | `command_list_select` | `decomp/main_cpu/commands.c` |
| `$0D:F5E3` | S-CPU | `fighter_input_pad` | `decomp/main_cpu/commands.c` |
| `$0D:F983` | S-CPU | `fighter_try_charge` | `decomp/main_cpu/commands.c` |
| `$0D:FE5D` | S-CPU | `fighter_tapped_twice` | `decomp/main_cpu/commands.c` |
| `$0D:FEC8` | S-CPU | `fighter_try_attack` | `decomp/main_cpu/commands.c` |
| `$2A:AE3C` | S-CPU | `ai_action_run` | `decomp/main_cpu/computer/actions.c` |
| `$2A:BB8A` | S-CPU | `ai_action_set` | `decomp/main_cpu/computer/actions.c` |
| `$2A:BBB0` | S-CPU | `ai_hold_ahead` | `decomp/main_cpu/computer/actions.c` |
| `$2A:BBC4` | S-CPU | `ai_play_sequence` | `decomp/main_cpu/computer/actions.c` |
| `$2A:BEFC` | S-CPU | `ai_hold_toward` | `decomp/main_cpu/computer/actions.c` |
| `$2A:BF4B` | S-CPU | `ai_next_step_if_frozen` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C00E` | S-CPU | `ai_next_step` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C07A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C09F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C0C6` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C0ED` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C114` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C13B` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C162` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C189` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C1B0` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C1D7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C1FE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C225` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C24C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C273` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C29A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C2C1` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C2E8` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C30F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C336` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C35D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C384` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C3AB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C3D2` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C3F9` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C420` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C447` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C46E` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C495` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C4BC` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C4E3` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C50A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C531` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C558` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C57F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C5A6` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C5CF` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C5F8` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C621` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C64A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C673` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C69C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C6C5` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C6EE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C717` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C740` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C769` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C792` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C7BB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C7E4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C80D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C836` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C85F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C888` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C8AF` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C8D6` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C901` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C92C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C95B` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C98A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C9B5` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:C9E4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CA0F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CA36` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CA61` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CA8C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CABB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CAE2` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CB09` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CB30` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CB61` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CB92` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CBBB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CBE4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CC0B` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CC32` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CC59` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CC80` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CCA7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CCCE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CCF5` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CD1C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CD43` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CD6A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CD91` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CDB8` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CDDF` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CE06` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CE2D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CE54` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CE85` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CEBA` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CEEB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CF1A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CF45` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CF76` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CFA3` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CFCE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:CFFD` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D02C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D05D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D096` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D0C7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D0F8` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D127` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D152` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D181` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D1B2` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D1E3` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D210` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D241` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D272` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D2A7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D2D8` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D307` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D332` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D35D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D388` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D3B3` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D3E0` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D40D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D43E` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D469` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D49E` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D4D7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D508` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D533` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D564` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D595` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D5C6` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D5F7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D628` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D661` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D692` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D6C7` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D6F4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D71F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D754` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D78D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D7BC` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D7F1` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D822` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D855` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D886` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D8B1` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D8E6` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D911` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D946` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D973` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D99E` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D9C9` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:D9F4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DA1F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DA50` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DA7B` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DAAE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DADF` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DB14` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DB49` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DB7E` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DBB1` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DBD8` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DC09` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DC3A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DC6F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DC9A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DCCF` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DCFE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DD35` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DD62` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DD8D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DDB4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DDDB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DE02` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DE2D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DE54` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DE7B` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DEA2` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DEC9` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DEF0` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DF17` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DF3E` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DF65` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DF8C` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DFB3` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:DFDA` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E001` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E028` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E04F` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E076` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E09D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E0C4` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E0EB` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E112` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E139` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E160` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E187` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E1AE` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E1D5` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E1FC` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E223` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E24A` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E271` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E298` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E2BF` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E2E6` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E30D` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:E338` | S-CPU | `ai_action` | `decomp/main_cpu/computer/actions.c` |
| `$2A:AA26` | S-CPU | `ai_update` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AA95` | S-CPU | `ai_hurry_up` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AAC7` | S-CPU | `ai_hit_when_down` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AB59` | S-CPU | `ai_knocked_up` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AB7F` | S-CPU | `ai_after_guard` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:ABE3` | S-CPU | `ai_blow_exchange` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AC19` | S-CPU | `ai_scene_buttons` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AC5B` | S-CPU | `ai_piccolo_scene` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AC75` | S-CPU | `ai_answer_object` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:ACCD` | S-CPU | `ai_answer_close` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AD89` | S-CPU | `ai_choose_often` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:ADD3` | S-CPU | `ai_choose_idle` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:AE03` | S-CPU | `ai_choose_rarely` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B2AF` | S-CPU | `ai_keep_action` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B38F` | S-CPU | `ai_ignores_opponent` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B405` | S-CPU | `ai_choose` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B47E` | S-CPU | `ai_choose_after_guard` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B4E1` | S-CPU | `ai_choose_against_object` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B546` | S-CPU | `ai_choose_calm` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B597` | S-CPU | `ai_choose_bored` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B5E8` | S-CPU | `ai_choose_knocked_up` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B62D` | S-CPU | `ai_distance` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B65F` | S-CPU | `ai_object_distance` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B691` | S-CPU | `ai_much_ki` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B6A5` | S-CPU | `ai_opponent_doing` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:B9A5` | S-CPU | `ai_position` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:BA17` | S-CPU | `ai_object_position` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:BA89` | S-CPU | `ai_object_sort` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:BF1A` | S-CPU | `ai_dares` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:BF5F` | S-CPU | `ai_object_coming` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:BF8D` | S-CPU | `ai_opponent_long_attack` | `decomp/main_cpu/computer/decisions.c` |
| `$2A:BF97` | S-CPU | `ai_long_attack` | `decomp/main_cpu/computer/decisions.c` |
| `$0D:CF33` | S-CPU | `fighter_guard_result` | `decomp/main_cpu/damage.c` |
| `$0D:D05E` | S-CPU | `fighter_hit_result` | `decomp/main_cpu/damage.c` |
| `$0D:D10C` | S-CPU | `fighter_knocked_out` | `decomp/main_cpu/damage.c` |
| `$0D:D12E` | S-CPU | `damage_apply_modifiers` | `decomp/main_cpu/damage.c` |
| `$0D:D189` | S-CPU | `hit_by_fighter` | `decomp/main_cpu/damage.c` |
| `$0D:D1DA` | S-CPU | `hit_by_object` | `decomp/main_cpu/damage.c` |
| `$0D:D708` | S-CPU | `fighter_set_reaction` | `decomp/main_cpu/damage.c` |
| `$0D:D7BA` | S-CPU | `fighter_crouched` | `decomp/main_cpu/damage.c` |
| `$0D:D98A` | S-CPU | `direction_between` | `decomp/main_cpu/damage.c` |
| `$0D:DB49` | S-CPU | `direction_vector` | `decomp/main_cpu/damage.c` |
| `$0F:B321` | S-CPU | `fighter_scripted_damage` | `decomp/main_cpu/damage.c` |
| `$01:850C` | S-CPU | `fighters_draw` | `decomp/main_cpu/fight.c` |
| `$0D:C4E5` | S-CPU | `fight_quit_check` | `decomp/main_cpu/fight.c` |
| `$0D:CEC5` | S-CPU | `fight_end_check` | `decomp/main_cpu/fight.c` |
| `$0E:821C` | S-CPU | `fight_frame` | `decomp/main_cpu/fight.c` |
| `$0E:836B` | S-CPU | `fight_step_dispatch` | `decomp/main_cpu/fight.c` |
| `$0F:B445` | S-CPU | `objects_update` | `decomp/main_cpu/fight.c` |
| `$01:8004` | S-CPU | `fighter_init` | `decomp/main_cpu/fight_start.c` |
| `$01:8112` | S-CPU | `fighter_stats_init` | `decomp/main_cpu/fight_start.c` |
| `$01:8280` | S-CPU | `objects_clear` | `decomp/main_cpu/fight_start.c` |
| `$01:82A3` | S-CPU | `fighters_palettes_load` | `decomp/main_cpu/fight_start.c` |
| `$01:89FB` | S-CPU | `shared_palette_load` | `decomp/main_cpu/fight_start.c` |
| `$0D:E0BF` | S-CPU | `circuit_start` | `decomp/main_cpu/fight_start.c` |
| `$0D:ECC9` | S-CPU | `inputs_clear` | `decomp/main_cpu/fight_start.c` |
| `$0E:8004` | S-CPU | `fight_start` | `decomp/main_cpu/fight_start.c` |
| `$0E:83D1` | S-CPU | `step_first_open` | `decomp/main_cpu/fight_steps.c` |
| `$0E:83E4` | S-CPU | `step_stage_open` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8408` | S-CPU | `step_first_send` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8411` | S-CPU | `step_stage_send` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8451` | S-CPU | `step_curtain_close` | `decomp/main_cpu/fight_steps.c` |
| `$0E:84AB` | S-CPU | `step_curtain_open` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8568` | S-CPU | `step_blackout` | `decomp/main_cpu/fight_steps.c` |
| `$0E:85B0` | S-CPU | `step_reveal` | `decomp/main_cpu/fight_steps.c` |
| `$0E:85E6` | S-CPU | `step_play` | `decomp/main_cpu/fight_steps.c` |
| `$0E:860D` | S-CPU | `step_side_leave` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8625` | S-CPU | `step_side_fly` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8636` | S-CPU | `step_side_arrive` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8643` | S-CPU | `step_height_leave` | `decomp/main_cpu/fight_steps.c` |
| `$0E:865B` | S-CPU | `step_height_arrive` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8668` | S-CPU | `step_height_end` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8675` | S-CPU | `step_dim_start` | `decomp/main_cpu/fight_steps.c` |
| `$0E:868A` | S-CPU | `step_dim` | `decomp/main_cpu/fight_steps.c` |
| `$0E:86AD` | S-CPU | `step_dim_hold` | `decomp/main_cpu/fight_steps.c` |
| `$0E:86B8` | S-CPU | `step_brighten` | `decomp/main_cpu/fight_steps.c` |
| `$0E:86BB` | S-CPU | `step_return` | `decomp/main_cpu/fight_steps.c` |
| `$0E:86C0` | S-CPU | `step_flash` | `decomp/main_cpu/fight_steps.c` |
| `$0E:86F0` | S-CPU | `step_flash_end` | `decomp/main_cpu/fight_steps.c` |
| `$0E:871B` | S-CPU | `step_beams_reset` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8729` | S-CPU | `step_scene_dim_start` | `decomp/main_cpu/fight_steps.c` |
| `$0E:874B` | S-CPU | `step_scene_dim` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8774` | S-CPU | `step_scene_hold` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8787` | S-CPU | `step_scene_brighten` | `decomp/main_cpu/fight_steps.c` |
| `$0E:878A` | S-CPU | `step_scene_return` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8797` | S-CPU | `step_scene_flash` | `decomp/main_cpu/fight_steps.c` |
| `$0E:87CE` | S-CPU | `step_scene_restore` | `decomp/main_cpu/fight_steps.c` |
| `$0E:87FA` | S-CPU | `step_scene_white` | `decomp/main_cpu/fight_steps.c` |
| `$0E:8825` | S-CPU | `step_scene_white_save` | `decomp/main_cpu/fight_steps.c` |
| `$01:8316` | S-CPU | `fighter_palette_load` | `decomp/main_cpu/fighter.c` |
| `$01:8518` | S-CPU | `fighter_set_state` | `decomp/main_cpu/fighter.c` |
| `$01:8518` | SA-1 | `sa1_fighter_set_state` | `decomp/main_cpu/fighter.c` |
| `$0D:C455` | S-CPU | `fighter_turn_check` | `decomp/main_cpu/fighter.c` |
| `$0D:D78A` | S-CPU | `stun_gauge_recover` | `decomp/main_cpu/fighter.c` |
| `$0D:D7A0` | S-CPU | `fighter_stop` | `decomp/main_cpu/fighter.c` |
| `$0D:D7B1` | S-CPU | `fighter_stop_speed` | `decomp/main_cpu/fighter.c` |
| `$0D:D7DB` | S-CPU | `fighter_opponent` | `decomp/main_cpu/fighter.c` |
| `$0D:D8A2` | S-CPU | `fighter_attack_start` | `decomp/main_cpu/fighter.c` |
| `$0D:D8D5` | S-CPU | `fighter_draw_behind` | `decomp/main_cpu/fighter.c` |
| `$0D:D8E9` | S-CPU | `fighter_attack_end` | `decomp/main_cpu/fighter.c` |
| `$0D:D8FA` | S-CPU | `fighter_guard_clear` | `decomp/main_cpu/fighter.c` |
| `$0D:DC8B` | S-CPU | `fighter_can_chain` | `decomp/main_cpu/fighter.c` |
| `$0D:DCFB` | S-CPU | `fighter_counter_check` | `decomp/main_cpu/fighter.c` |
| `$0D:E0A1` | S-CPU | `fighter_beam_end` | `decomp/main_cpu/fighter.c` |
| `$0D:EA5D` | S-CPU | `fight_step_scripted` | `decomp/main_cpu/fighter.c` |
| `$0D:EA72` | S-CPU | `fighters_ki_check` | `decomp/main_cpu/fighter.c` |
| `$0D:EA89` | S-CPU | `ko_check` | `decomp/main_cpu/fighter.c` |
| `$2A:BB9B` | S-CPU | `fighter_combo_reset` | `decomp/main_cpu/fighter.c` |
| `$02:E665` | S-CPU | `continue_setup` | `decomp/main_cpu/menus/continue.c` |
| `$02:E801` | S-CPU | `continue_frame` | `decomp/main_cpu/menus/continue.c` |
| `$02:EB0A` | S-CPU | `continue_draw` | `decomp/main_cpu/menus/continue.c` |
| `$02:8A46` | S-CPU | `dialogue_page_clear` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:8AAD` | S-CPU | `dialogue_glyph_draw` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EACC` | S-CPU | `line_map_send` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EAE6` | S-CPU | `dialogue_page_send` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EB90` | S-CPU | `dialogue_tiles_draw` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EBCD` | S-CPU | `dialogue_font_load` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EBF4` | S-CPU | `dialogue_box_draw` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EC43` | S-CPU | `dialogue_step` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EC59` | S-CPU | `dialogue_advance` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:ECBE` | S-CPU | `dialogue_arrow_draw` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:ED05` | S-CPU | `dialogue_write_all` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:ED39` | S-CPU | `dialogue_play` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:ED8D` | S-CPU | `dialogue_code` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EDAE` | S-CPU | `dialogue_code_apply` | `decomp/main_cpu/menus/dialogue.c` |
| `$02:EF42` | S-CPU | `ending_setup` | `decomp/main_cpu/menus/ending.c` |
| `$02:F08C` | S-CPU | `ending_frame` | `decomp/main_cpu/menus/ending.c` |
| `$02:F18B` | S-CPU | `epilogue_setup` | `decomp/main_cpu/menus/ending.c` |
| `$02:F2F3` | S-CPU | `epilogue_frame` | `decomp/main_cpu/menus/ending.c` |
| `$02:F48F` | S-CPU | `epilogue_wave` | `decomp/main_cpu/menus/ending.c` |
| `$02:F4C4` | S-CPU | `epilogue_stars_move` | `decomp/main_cpu/menus/ending.c` |
| `$02:F5E1` | S-CPU | `epilogue_draw` | `decomp/main_cpu/menus/ending.c` |
| `$02:F762` | S-CPU | `credits_setup` | `decomp/main_cpu/menus/ending.c` |
| `$02:F90B` | S-CPU | `credits_frame` | `decomp/main_cpu/menus/ending.c` |
| `$02:FCAB` | S-CPU | `credits_draw` | `decomp/main_cpu/menus/ending.c` |
| `$02:FCE1` | S-CPU | `balls_return` | `decomp/main_cpu/menus/ending.c` |
| `$02:FD18` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:FD35` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:FD52` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:FD6F` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:FD8C` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:FDA9` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:FDC6` | S-CPU | `ball_return_step` | `decomp/main_cpu/menus/ending.c` |
| `$02:8D98` | S-CPU | `intro_setup` | `decomp/main_cpu/menus/intro.c` |
| `$02:8EC3` | S-CPU | `intro_frame` | `decomp/main_cpu/menus/intro.c` |
| `$02:9150` | S-CPU | `intro_wind_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:921F` | S-CPU | `intro_disc_start` | `decomp/main_cpu/menus/intro.c` |
| `$02:9554` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:9590` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:95E0` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:9630` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:9680` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:96D0` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:9720` | S-CPU | `intro_ball_step` | `decomp/main_cpu/menus/intro.c` |
| `$02:87D4` | S-CPU | `light_up` | `decomp/main_cpu/menus/menu.c` |
| `$02:87F7` | S-CPU | `light_down` | `decomp/main_cpu/menus/menu.c` |
| `$02:881A` | S-CPU | `light_raise` | `decomp/main_cpu/menus/menu.c` |
| `$02:8833` | S-CPU | `light_lower` | `decomp/main_cpu/menus/menu.c` |
| `$02:884A` | S-CPU | `step_wait` | `decomp/main_cpu/menus/menu.c` |
| `$02:89ED` | S-CPU | `mosaic_shrink` | `decomp/main_cpu/menus/menu.c` |
| `$02:8A19` | S-CPU | `mosaic_grow` | `decomp/main_cpu/menus/menu.c` |
| `$02:BA1D` | S-CPU | `backdrop_start` | `decomp/main_cpu/menus/menu.c` |
| `$02:84E1` | S-CPU | `options_change` | `decomp/main_cpu/menus/options.c` |
| `$02:851B` | S-CPU | `option_sound` | `decomp/main_cpu/menus/options.c` |
| `$02:853E` | S-CPU | `option_stage_color` | `decomp/main_cpu/menus/options.c` |
| `$02:856D` | S-CPU | `option_rush_battle` | `decomp/main_cpu/menus/options.c` |
| `$02:8584` | S-CPU | `option_knock_away` | `decomp/main_cpu/menus/options.c` |
| `$02:859B` | S-CPU | `option_effect` | `decomp/main_cpu/menus/options.c` |
| `$02:862C` | S-CPU | `option_music` | `decomp/main_cpu/menus/options.c` |
| `$02:869D` | S-CPU | `options_draw` | `decomp/main_cpu/menus/options.c` |
| `$02:8783` | S-CPU | `options_line_show` | `decomp/main_cpu/menus/options.c` |
| `$02:A503` | S-CPU | `quote_setup` | `decomp/main_cpu/menus/quote.c` |
| `$02:A634` | S-CPU | `quote_frame` | `decomp/main_cpu/menus/quote.c` |
| `$02:B8DC` | S-CPU | `results_draw` | `decomp/main_cpu/menus/quote.c` |
| `$02:9D56` | S-CPU | `select_setup` | `decomp/main_cpu/menus/select.c` |
| `$02:A0C6` | S-CPU | `select_frame` | `decomp/main_cpu/menus/select.c` |
| `$02:A7C5` | S-CPU | `presentation_step` | `decomp/main_cpu/menus/select.c` |
| `$02:A844` | S-CPU | `stage_choose` | `decomp/main_cpu/menus/select.c` |
| `$02:A8F4` | S-CPU | `choices_apply` | `decomp/main_cpu/menus/select.c` |
| `$02:A9EF` | S-CPU | `select_time_step` | `decomp/main_cpu/menus/select.c` |
| `$02:AA21` | S-CPU | `cursor_step` | `decomp/main_cpu/menus/select.c` |
| `$02:ABFE` | S-CPU | `cursor_step` | `decomp/main_cpu/menus/select.c` |
| `$02:ADE0` | S-CPU | `hourglass_sand_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:AE20` | S-CPU | `cursors_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:AE3C` | S-CPU | `cursor_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:AED3` | S-CPU | `cursor_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:B002` | S-CPU | `hourglass_step` | `decomp/main_cpu/menus/select.c` |
| `$02:B084` | S-CPU | `portrait_name_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:B0D7` | S-CPU | `portrait_name_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:B164` | S-CPU | `portrait_tiles_send` | `decomp/main_cpu/menus/select.c` |
| `$02:B195` | S-CPU | `portrait_tiles_send` | `decomp/main_cpu/menus/select.c` |
| `$02:B1C6` | S-CPU | `portraits_update` | `decomp/main_cpu/menus/select.c` |
| `$02:B1F5` | S-CPU | `portrait_palette_load` | `decomp/main_cpu/menus/select.c` |
| `$02:B224` | S-CPU | `portrait_palette_load` | `decomp/main_cpu/menus/select.c` |
| `$02:B253` | S-CPU | `portraits_clear` | `decomp/main_cpu/menus/select.c` |
| `$02:B2CA` | S-CPU | `spotlight_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:B328` | S-CPU | `spotlight_draw` | `decomp/main_cpu/menus/select.c` |
| `$02:B421` | S-CPU | `stage_cursor_show` | `decomp/main_cpu/menus/select.c` |
| `$02:B493` | S-CPU | `stage_cursor_show` | `decomp/main_cpu/menus/select.c` |
| `$00:9734` | S-CPU | `button_repeats` | `decomp/main_cpu/menus/settings.c` |
| `$00:975C` | S-CPU | `button_repeats` | `decomp/main_cpu/menus/settings.c` |
| `$02:B517` | S-CPU | `settings_page_draw` | `decomp/main_cpu/menus/settings.c` |
| `$02:B567` | S-CPU | `settings_send` | `decomp/main_cpu/menus/settings.c` |
| `$02:B585` | S-CPU | `settings_draw` | `decomp/main_cpu/menus/settings.c` |
| `$02:B61D` | S-CPU | `settings_line_show` | `decomp/main_cpu/menus/settings.c` |
| `$02:B6B8` | S-CPU | `settings_change` | `decomp/main_cpu/menus/settings.c` |
| `$02:B6F7` | S-CPU | `setting_ki` | `decomp/main_cpu/menus/settings.c` |
| `$02:B76A` | S-CPU | `setting_attack` | `decomp/main_cpu/menus/settings.c` |
| `$02:B7D7` | S-CPU | `setting_defense` | `decomp/main_cpu/menus/settings.c` |
| `$02:B844` | S-CPU | `setting_level` | `decomp/main_cpu/menus/settings.c` |
| `$02:B883` | S-CPU | `setting_music` | `decomp/main_cpu/menus/settings.c` |
| `$02:D720` | S-CPU | `story_setup` | `decomp/main_cpu/menus/story.c` |
| `$02:DA73` | S-CPU | `story_frame` | `decomp/main_cpu/menus/story.c` |
| `$02:E42E` | S-CPU | `story_continue_wait` | `decomp/main_cpu/menus/story.c` |
| `$02:E4B2` | S-CPU | `story_portrait_keep` | `decomp/main_cpu/menus/story.c` |
| `$02:E4BF` | S-CPU | `story_portrait_keep` | `decomp/main_cpu/menus/story.c` |
| `$00:9784` | S-CPU | `direction_repeats` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:97BA` | S-CPU | `direction_repeats` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:97F0` | S-CPU | `direction_repeats` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:9826` | S-CPU | `direction_repeats` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:B288` | S-CPU | `resource_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:B451` | S-CPU | `hex_byte_draw` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:B468` | S-CPU | `hex_digit_draw` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:B58E` | S-CPU | `label_draw` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CB4C` | S-CPU | `test_setup` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CC57` | S-CPU | `test_frame` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CC9C` | S-CPU | `test_line_run` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CD06` | S-CPU | `test_stage_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CDB5` | S-CPU | `test_fighters_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CDEE` | S-CPU | `test_mode_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CE02` | S-CPU | `test_switch_1_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CE5E` | S-CPU | `test_resource_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:CFED` | S-CPU | `test_palette_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D0B8` | S-CPU | `test_switch_2_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D185` | S-CPU | `test_music_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D1FC` | S-CPU | `test_sound_show` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D25C` | S-CPU | `line_next` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D26E` | S-CPU | `line_find` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D27B` | S-CPU | `line_previous` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D386` | S-CPU | `line_light` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D3B2` | S-CPU | `line_light` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D3F2` | S-CPU | `test_page_values` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D456` | S-CPU | `test_tiles_map` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D6C2` | S-CPU | `switch_choose` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D6F9` | S-CPU | `value_choose` | `decomp/main_cpu/menus/test_menu.c` |
| `$00:D74C` | S-CPU | `test_stage_scroll` | `decomp/main_cpu/menus/test_menu.c` |
| `$02:8004` | S-CPU | `title_setup` | `decomp/main_cpu/menus/title.c` |
| `$02:8191` | S-CPU | `title_frame` | `decomp/main_cpu/menus/title.c` |
| `$02:8715` | S-CPU | `menu_line_show` | `decomp/main_cpu/menus/title.c` |
| `$02:874A` | S-CPU | `sides_line_show` | `decomp/main_cpu/menus/title.c` |
| `$02:87BC` | S-CPU | `menu_lines_send` | `decomp/main_cpu/menus/title.c` |
| `$02:8A5C` | S-CPU | `menu_text_draw` | `decomp/main_cpu/menus/title.c` |
| `$02:8AFB` | S-CPU | `title_logo_draw` | `decomp/main_cpu/menus/title.c` |
| `$02:BE74` | S-CPU | `entry_setup` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C021` | S-CPU | `entry_frame` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C08E` | S-CPU | `table_setup` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C2C9` | S-CPU | `table_frame` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C2F6` | S-CPU | `match_prepare` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C87D` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C8BC` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C8FB` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C93A` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C979` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C9B8` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:C9F7` | S-CPU | `match_line_at` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CA1F` | S-CPU | `match_line_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CA74` | S-CPU | `match_line_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CACC` | S-CPU | `match_line_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CB21` | S-CPU | `match_line_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CB76` | S-CPU | `match_line_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CBD2` | S-CPU | `match_line_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CC2E` | S-CPU | `match_lines_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CE5F` | S-CPU | `entrant_frame_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CE88` | S-CPU | `entrant_name_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CECF` | S-CPU | `entrants_map_send` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CEE9` | S-CPU | `entrant_face_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:CF2B` | S-CPU | `match_wait` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D000` | S-CPU | `entrant_tiles_send` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D039` | S-CPU | `entrant_palette_load` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D07F` | S-CPU | `entrant_cursor_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D101` | S-CPU | `entrant_step` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D254` | S-CPU | `match_text_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D323` | S-CPU | `number_place` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D354` | S-CPU | `entrants_labels_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D3D5` | S-CPU | `entrant_label_draw` | `decomp/main_cpu/menus/tournament.c` |
| `$02:D40E` | S-CPU | `portraits_load` | `decomp/main_cpu/menus/tournament.c` |
| `$00:8040` | SA-1 | `sa1_reset` | `decomp/main_cpu/modes.c` |
| `$00:91F3` | S-CPU | `game_boot` | `decomp/main_cpu/modes.c` |
| `$00:92B7` | S-CPU | `mode_start` | `decomp/main_cpu/modes.c` |
| `$00:9430` | S-CPU | `mode_frame` | `decomp/main_cpu/modes.c` |
| `$00:CAF2` | S-CPU | `game_variables_init` | `decomp/main_cpu/modes.c` |
| `$0D:C3BD` | S-CPU | `fighter_hover` | `decomp/main_cpu/movement.c` |
| `$0D:C40A` | S-CPU | `fighter_hover_step` | `decomp/main_cpu/movement.c` |
| `$0D:C430` | S-CPU | `fighter_hover_slow` | `decomp/main_cpu/movement.c` |
| `$0D:C4A1` | S-CPU | `fighters_distance` | `decomp/main_cpu/movement.c` |
| `$0D:C542` | S-CPU | `fighters_move` | `decomp/main_cpu/movement.c` |
| `$0D:C61B` | S-CPU | `fighters_move_x` | `decomp/main_cpu/movement.c` |
| `$0D:CA01` | S-CPU | `state_ignores_wall` | `decomp/main_cpu/movement.c` |
| `$0D:CA55` | S-CPU | `fighters_move_y` | `decomp/main_cpu/movement.c` |
| `$0D:CAD4` | S-CPU | `fighter_move_y` | `decomp/main_cpu/movement.c` |
| `$0D:CB47` | S-CPU | `fighter_landed` | `decomp/main_cpu/movement.c` |
| `$0D:CB79` | S-CPU | `fighter_landed_in_flight` | `decomp/main_cpu/movement.c` |
| `$0D:CB96` | S-CPU | `fighters_fly_y` | `decomp/main_cpu/movement.c` |
| `$0F:B7BE` | S-CPU | `object_0_02` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B803` | S-CPU | `object_0_04` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B828` | S-CPU | `object_0_05` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B862` | S-CPU | `object_0_06` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B8CD` | S-CPU | `object_0_07` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B8F2` | S-CPU | `object_0_08` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B92E` | S-CPU | `object_0_09` | `decomp/main_cpu/objects/family_0.c` |
| `$0F:B9BC` | S-CPU | `object_1_02` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BA49` | S-CPU | `object_1_03` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BAB6` | S-CPU | `object_1_04` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BAEF` | S-CPU | `object_1_06` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BB4D` | S-CPU | `object_1_07` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BBF1` | S-CPU | `object_1_08` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BC4C` | S-CPU | `object_1_09` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BCAB` | S-CPU | `object_1_0a` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BDE5` | S-CPU | `object_1_0b` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BDFD` | S-CPU | `object_1_0c` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BE1D` | S-CPU | `object_1_0d` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BE95` | S-CPU | `object_1_0e` | `decomp/main_cpu/objects/family_1.c` |
| `$0F:BF07` | S-CPU | `object_2_02` | `decomp/main_cpu/objects/family_2.c` |
| `$0F:BF44` | S-CPU | `object_2_03` | `decomp/main_cpu/objects/family_2.c` |
| `$0F:BFA4` | S-CPU | `object_2_05` | `decomp/main_cpu/objects/family_2.c` |
| `$0F:BFE7` | S-CPU | `object_2_06` | `decomp/main_cpu/objects/family_2.c` |
| `$0F:C05C` | S-CPU | `object_3_01` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C080` | S-CPU | `object_3_02` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C0E3` | S-CPU | `object_3_0b` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C13E` | S-CPU | `object_3_04` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C2FC` | S-CPU | `object_3_03` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C328` | S-CPU | `object_3_06` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C3C9` | S-CPU | `object_3_07` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C3ED` | S-CPU | `object_3_08` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C40F` | S-CPU | `object_3_0a` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C431` | S-CPU | `object_3_0c` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C454` | S-CPU | `object_3_0e` | `decomp/main_cpu/objects/family_3.c` |
| `$0F:C4E3` | S-CPU | `object_4_02` | `decomp/main_cpu/objects/family_4.c` |
| `$0F:C521` | S-CPU | `object_4_03` | `decomp/main_cpu/objects/family_4.c` |
| `$0F:C548` | S-CPU | `object_4_04` | `decomp/main_cpu/objects/family_4.c` |
| `$0F:C5AD` | S-CPU | `object_4_05` | `decomp/main_cpu/objects/family_4.c` |
| `$0F:CA0D` | S-CPU | `object_5_01` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CAA1` | S-CPU | `object_5_03` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CACA` | S-CPU | `object_5_05` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CAF4` | S-CPU | `object_5_06` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CB22` | S-CPU | `object_5_07` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CB68` | S-CPU | `object_5_09` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CC1A` | S-CPU | `object_5_0a` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CC83` | S-CPU | `object_5_0c` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:CEE8` | S-CPU | `object_5_0b` | `decomp/main_cpu/objects/family_5.c` |
| `$0F:D006` | S-CPU | `object_6_01` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D009` | S-CPU | `object_6_02` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D023` | S-CPU | `object_6_05` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D05B` | S-CPU | `object_6_06` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D0C4` | S-CPU | `object_6_07` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D0E2` | S-CPU | `object_6_08` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D189` | S-CPU | `object_6_09` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D1BE` | S-CPU | `object_6_0a` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D1F3` | S-CPU | `object_6_0b` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D236` | S-CPU | `object_6_0d` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D274` | S-CPU | `object_6_0e` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D2F1` | S-CPU | `object_6_0f` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D349` | S-CPU | `object_6_10` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D399` | S-CPU | `object_6_11` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D3CE` | S-CPU | `object_6_12` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D400` | S-CPU | `object_6_13` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D495` | S-CPU | `object_6_14` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:D4DA` | S-CPU | `object_6_15` | `decomp/main_cpu/objects/family_6.c` |
| `$0F:C5F7` | S-CPU | `object_7_01` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C5FA` | S-CPU | `object_7_03` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C6FD` | S-CPU | `object_7_04` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C785` | S-CPU | `object_7_05` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C7AA` | S-CPU | `object_7_02` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C7DF` | S-CPU | `object_7_06` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C840` | S-CPU | `object_7_07` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C8A1` | S-CPU | `object_7_08` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C907` | S-CPU | `object_7_09` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:C9BE` | S-CPU | `object_7_0a` | `decomp/main_cpu/objects/family_7.c` |
| `$0F:D55A` | S-CPU | `object_8_01` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D55D` | S-CPU | `object_8_04` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D5D5` | S-CPU | `object_8_16` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D60E` | S-CPU | `object_8_02` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D651` | S-CPU | `object_8_03` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D67F` | S-CPU | `object_8_06` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D6E6` | S-CPU | `object_8_0a` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D739` | S-CPU | `object_8_0b` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D774` | S-CPU | `object_8_05` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D7C0` | S-CPU | `object_8_08` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D7FF` | S-CPU | `object_8_09` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D83E` | S-CPU | `object_8_0c` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D87E` | S-CPU | `object_8_0f` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D88F` | S-CPU | `object_8_10` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D898` | S-CPU | `object_8_11` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D8BE` | S-CPU | `object_8_12` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D93D` | S-CPU | `object_8_14` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:D962` | S-CPU | `object_8_15` | `decomp/main_cpu/objects/family_8.c` |
| `$0F:DA46` | S-CPU | `object_9_00` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DA85` | S-CPU | `object_9_01` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DB60` | S-CPU | `object_9_02` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DBB8` | S-CPU | `object_9_06` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DC08` | S-CPU | `object_9_0d` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DC2D` | S-CPU | `object_9_0b` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DC65` | S-CPU | `object_9_0c` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DC87` | S-CPU | `object_9_09` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DCAC` | S-CPU | `object_9_08` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DD07` | S-CPU | `object_9_0e` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DD54` | S-CPU | `object_9_0f` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DDA2` | S-CPU | `object_9_10` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DDEF` | S-CPU | `object_9_11` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DE3A` | S-CPU | `object_9_12` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DE86` | S-CPU | `object_9_13` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DED2` | S-CPU | `object_9_14` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DF1D` | S-CPU | `object_9_15` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DF5E` | S-CPU | `object_9_16` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:DFD8` | S-CPU | `object_9_17` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:E02D` | S-CPU | `object_9_18` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:E082` | S-CPU | `object_9_19` | `decomp/main_cpu/objects/family_9.c` |
| `$0F:E13B` | S-CPU | `object_a_00` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E162` | S-CPU | `object_a_01` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E198` | S-CPU | `object_a_17` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E234` | S-CPU | `object_a_18` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E278` | S-CPU | `object_a_02` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E2B0` | S-CPU | `object_a_20` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E302` | S-CPU | `object_a_21` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E330` | S-CPU | `object_a_22` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E3C5` | S-CPU | `object_a_23` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E47D` | S-CPU | `object_a_03` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E494` | S-CPU | `object_a_10` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E4A5` | S-CPU | `object_a_11` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E4B6` | S-CPU | `object_a_11` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E4C7` | S-CPU | `object_a_0f` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E520` | S-CPU | `object_a_06` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E559` | S-CPU | `object_a_0d` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E580` | S-CPU | `object_a_13` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E591` | S-CPU | `object_a_13` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E5A2` | S-CPU | `object_a_15` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E613` | S-CPU | `object_a_16` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E752` | S-CPU | `object_a_19` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E78A` | S-CPU | `object_a_1c` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E7B1` | S-CPU | `object_a_1d` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E7C9` | S-CPU | `object_a_1e` | `decomp/main_cpu/objects/family_a.c` |
| `$0F:E857` | S-CPU | `object_a_1f` | `decomp/main_cpu/objects/family_a.c` |
| `$00:9720` | S-CPU | `random_step` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B5F5` | S-CPU | `object_owner_left` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B628` | S-CPU | `object_target` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B63D` | S-CPU | `object_beam_stretch` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B6B2` | S-CPU | `object_beam_follow` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B6F9` | S-CPU | `object_beam_stretch_from` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B7B3` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B99E` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:B9A9` | S-CPU | `object_palette_smoke` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BA7F` | S-CPU | `object_palette_cycle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BDA9` | S-CPU | `object_head_present` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BDF4` | S-CPU | `object_image_from_frame` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BE0C` | S-CPU | `object_cycle_image` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BE2C` | S-CPU | `object_cycle_image` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BE3D` | S-CPU | `object_palette_blink` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BEFC` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:BF6D` | S-CPU | `object_palette_cycle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:C2E2` | S-CPU | `object_sound` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:C4E0` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:C6B2` | S-CPU | `object_palette_alternate` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:C6C7` | S-CPU | `object_keep_on_screen` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:C96D` | S-CPU | `object_waver` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CA6A` | S-CPU | `object_palette_cycle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CAE3` | S-CPU | `object_alternate_12` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CB0D` | S-CPU | `object_cycle_3` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CB3B` | S-CPU | `object_cycle_4` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CBE4` | S-CPU | `object_fall` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CE7B` | S-CPU | `object_blink` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:CE9A` | S-CPU | `object_target_place` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:D22B` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:D7BD` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:DFA3` | S-CPU | `object_follow_begin` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:DFB6` | S-CPU | `object_follow_end` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E38B` | S-CPU | `object_place_beside` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E41B` | S-CPU | `object_place_around` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E4DE` | S-CPU | `object_flicker_move` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E4EB` | S-CPU | `object_move` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E547` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E54A` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E54D` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E550` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E553` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E556` | S-CPU | `object_idle` | `decomp/main_cpu/objects/object_tools.c` |
| `$0F:E81F` | S-CPU | `fighter_enter_duel_end` | `decomp/main_cpu/objects/object_tools.c` |
| `$0D:EBB8` | S-CPU | `fighter_down` | `decomp/main_cpu/reactions.c` |
| `$0D:EC12` | S-CPU | `fighter_bounce` | `decomp/main_cpu/reactions.c` |
| `$0D:EC5F` | S-CPU | `fighter_friction` | `decomp/main_cpu/reactions.c` |
| `$0F:9E75` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A020` | S-CPU | `fighter_charge` | `decomp/main_cpu/reactions.c` |
| `$0F:A072` | S-CPU | `fighter_charge_palette` | `decomp/main_cpu/reactions.c` |
| `$0F:A081` | S-CPU | `state_guarding` | `decomp/main_cpu/reactions.c` |
| `$0F:A099` | S-CPU | `state_guarding_crouched` | `decomp/main_cpu/reactions.c` |
| `$0F:A0B1` | S-CPU | `state_guard_start` | `decomp/main_cpu/reactions.c` |
| `$0F:A0E4` | S-CPU | `state_guard_crouched_start` | `decomp/main_cpu/reactions.c` |
| `$0F:A10D` | S-CPU | `state_rest_crouched` | `decomp/main_cpu/reactions.c` |
| `$0F:A12E` | S-CPU | `state_jump_start` | `decomp/main_cpu/reactions.c` |
| `$0F:A14C` | S-CPU | `state_hit` | `decomp/main_cpu/reactions.c` |
| `$0F:A16E` | S-CPU | `state_hit_crouched` | `decomp/main_cpu/reactions.c` |
| `$0F:A190` | S-CPU | `state_knocked_back` | `decomp/main_cpu/reactions.c` |
| `$0F:A1E0` | S-CPU | `state_falling` | `decomp/main_cpu/reactions.c` |
| `$0F:A203` | S-CPU | `state_thrown_spinning` | `decomp/main_cpu/reactions.c` |
| `$0F:A217` | S-CPU | `state_thrown` | `decomp/main_cpu/reactions.c` |
| `$0F:A297` | S-CPU | `state_knocked_down` | `decomp/main_cpu/reactions.c` |
| `$0F:A35E` | S-CPU | `state_getting_up` | `decomp/main_cpu/reactions.c` |
| `$0F:A3BE` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A3C0` | S-CPU | `state_blinking` | `decomp/main_cpu/reactions.c` |
| `$0F:A3CF` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A3D1` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A3D3` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A451` | S-CPU | `state_landing` | `decomp/main_cpu/reactions.c` |
| `$0F:A47B` | S-CPU | `state_stunned_flying` | `decomp/main_cpu/reactions.c` |
| `$0F:A47F` | S-CPU | `state_stunned` | `decomp/main_cpu/reactions.c` |
| `$0F:A499` | S-CPU | `state_turning` | `decomp/main_cpu/reactions.c` |
| `$0F:A4B5` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A67D` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:A954` | S-CPU | `state_acting` | `decomp/main_cpu/reactions.c` |
| `$0F:A966` | S-CPU | `state_sinking_dead` | `decomp/main_cpu/reactions.c` |
| `$0F:A9A4` | S-CPU | `state_sinking` | `decomp/main_cpu/reactions.c` |
| `$0F:AA21` | S-CPU | `state_hit_flying` | `decomp/main_cpu/reactions.c` |
| `$0F:AA54` | S-CPU | `state_ending` | `decomp/main_cpu/reactions.c` |
| `$0F:AA60` | S-CPU | `state_ending_crouched` | `decomp/main_cpu/reactions.c` |
| `$0F:AA6C` | S-CPU | `state_ending` | `decomp/main_cpu/reactions.c` |
| `$0F:AA78` | S-CPU | `state_ending` | `decomp/main_cpu/reactions.c` |
| `$0F:AB13` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:AFEF` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$0F:B21C` | S-CPU | `state_idle` | `decomp/main_cpu/reactions.c` |
| `$10:AEB6` | S-CPU | `state_knocked_back_6` | `decomp/main_cpu/reactions.c` |
| `$10:AF8E` | S-CPU | `state_knocked_down_6` | `decomp/main_cpu/reactions.c` |
| `$20:BABA` | S-CPU | `state_ending_jump` | `decomp/main_cpu/reactions.c` |
| `$20:BDF8` | S-CPU | `state_ending` | `decomp/main_cpu/reactions.c` |
| `$20:BE04` | S-CPU | `state_ending` | `decomp/main_cpu/reactions.c` |
| `$0D:EBCC` | S-CPU | `ko_fade` | `decomp/main_cpu/scenes.c` |
| `$0F:9E77` | S-CPU | `state_beam_follow` | `decomp/main_cpu/scenes.c` |
| `$0F:A3D5` | S-CPU | `state_released` | `decomp/main_cpu/scenes.c` |
| `$0F:A4B7` | S-CPU | `state_dive` | `decomp/main_cpu/scenes.c` |
| `$0F:A560` | S-CPU | `state_dive_end` | `decomp/main_cpu/scenes.c` |
| `$0F:A5A8` | S-CPU | `state_carried` | `decomp/main_cpu/scenes.c` |
| `$0F:A64B` | S-CPU | `state_shaken` | `decomp/main_cpu/scenes.c` |
| `$0F:A67F` | S-CPU | `state_absorbed` | `decomp/main_cpu/scenes.c` |
| `$0F:AA84` | S-CPU | `state_duel_attacker` | `decomp/main_cpu/scenes.c` |
| `$0F:AB15` | S-CPU | `state_duel_move_up` | `decomp/main_cpu/scenes.c` |
| `$0F:AB2D` | S-CPU | `state_duel_move_down` | `decomp/main_cpu/scenes.c` |
| `$0F:AB60` | S-CPU | `state_duel_defender` | `decomp/main_cpu/scenes.c` |
| `$0F:ABEF` | S-CPU | `state_duel_deflect` | `decomp/main_cpu/scenes.c` |
| `$0F:ACB1` | S-CPU | `state_duel_struck` | `decomp/main_cpu/scenes.c` |
| `$0F:ADA4` | S-CPU | `state_duel_blasted` | `decomp/main_cpu/scenes.c` |
| `$0F:AE14` | S-CPU | `state_duel_dodge` | `decomp/main_cpu/scenes.c` |
| `$0F:AE9D` | S-CPU | `state_duel_start` | `decomp/main_cpu/scenes.c` |
| `$0F:AF01` | S-CPU | `state_duel_over` | `decomp/main_cpu/scenes.c` |
| `$0F:AF3D` | S-CPU | `state_duel_approach` | `decomp/main_cpu/scenes.c` |
| `$0F:AFF1` | S-CPU | `state_clash` | `decomp/main_cpu/scenes.c` |
| `$0F:B21E` | S-CPU | `state_reload` | `decomp/main_cpu/scenes.c` |
| `$0F:B263` | S-CPU | `state_round_over` | `decomp/main_cpu/scenes.c` |
| `$0F:B31B` | S-CPU | `state_victory` | `decomp/main_cpu/scenes.c` |
| `$0D:F652` | S-CPU | `fighter_situation` | `decomp/main_cpu/situation.c` |
| `$01:88FC` | S-CPU | `speed_lines_start` | `decomp/main_cpu/stage_change.c` |
| `$01:8962` | S-CPU | `speed_lines_step` | `decomp/main_cpu/stage_change.c` |
| `$01:8A0E` | S-CPU | `change_side_leave` | `decomp/main_cpu/stage_change.c` |
| `$01:8B2E` | S-CPU | `fighters_replace` | `decomp/main_cpu/stage_change.c` |
| `$01:8BB3` | S-CPU | `change_side_fly` | `decomp/main_cpu/stage_change.c` |
| `$01:8C4A` | S-CPU | `change_side_arrive` | `decomp/main_cpu/stage_change.c` |
| `$01:8CA4` | S-CPU | `change_height_leave` | `decomp/main_cpu/stage_change.c` |
| `$01:8D17` | S-CPU | `change_height_arrive` | `decomp/main_cpu/stage_change.c` |
| `$01:8DC1` | S-CPU | `change_height_end` | `decomp/main_cpu/stage_change.c` |
| `$01:8E6D` | S-CPU | `speed_lines_table` | `decomp/main_cpu/stage_change.c` |
| `$0D:E158` | S-CPU | `stage_next` | `decomp/main_cpu/stage_change.c` |
| `$2A:A299` | S-CPU | `beam_windows_start` | `decomp/main_cpu/stage_change.c` |
| `$2A:A333` | S-CPU | `beam_windows_clear` | `decomp/main_cpu/stage_change.c` |
| `$0D:EC98` | S-CPU | `fighter_palette_cycle` | `decomp/main_cpu/states.c` |
| `$0F:8004` | S-CPU | `fighter_run_state` | `decomp/main_cpu/states.c` |
| `$0F:9E94` | S-CPU | `state_standing` | `decomp/main_cpu/states.c` |
| `$0F:9EB1` | S-CPU | `state_try_attack` | `decomp/main_cpu/states.c` |
| `$0F:9EC6` | S-CPU | `state_walking` | `decomp/main_cpu/states.c` |
| `$0F:9F35` | S-CPU | `state_crouching` | `decomp/main_cpu/states.c` |
| `$0F:9F4E` | S-CPU | `state_rising` | `decomp/main_cpu/states.c` |
| `$0F:9F60` | S-CPU | `state_jumping` | `decomp/main_cpu/states.c` |
| `$0F:9FA3` | S-CPU | `state_rest` | `decomp/main_cpu/states.c` |
| `$0F:9FB8` | S-CPU | `state_land` | `decomp/main_cpu/states.c` |
| `$01:89DE` | S-CPU | `fighter_body_palette_load` | `decomp/main_cpu/techniques.c` |
| `$0D:DE9A` | S-CPU | `fighter_hold_opponent` | `decomp/main_cpu/techniques.c` |
| `$0D:EBE0` | S-CPU | `object_of_kind` | `decomp/main_cpu/techniques.c` |
| `$0D:EC38` | S-CPU | `beam_place` | `decomp/main_cpu/techniques.c` |
| `$0F:B16D` | S-CPU | `fighter_jump_attack_count` | `decomp/main_cpu/techniques.c` |
| `$0F:B3DA` | S-CPU | `fighter_carry_opponent` | `decomp/main_cpu/techniques.c` |
| `$0F:F1BC` | S-CPU | `screen_beam_start` | `decomp/main_cpu/techniques.c` |
| `$0F:F1F3` | S-CPU | `screen_beam_grow` | `decomp/main_cpu/techniques.c` |
| `$0F:F241` | S-CPU | `screen_sparks` | `decomp/main_cpu/techniques.c` |
| `$0F:F542` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$0F:F7F2` | S-CPU | `object_of_kinds` | `decomp/main_cpu/techniques.c` |
| `$0F:F884` | S-CPU | `object_of_kinds` | `decomp/main_cpu/techniques.c` |
| `$10:B67E` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$10:BA00` | S-CPU | `object_of_kind` | `decomp/main_cpu/techniques.c` |
| `$10:BEB8` | S-CPU | `object_shield` | `decomp/main_cpu/techniques.c` |
| `$10:C0BE` | S-CPU | `fighter_technique_palette` | `decomp/main_cpu/techniques.c` |
| `$10:C0CA` | S-CPU | `fighter_hit_palette_end` | `decomp/main_cpu/techniques.c` |
| `$10:C0DF` | S-CPU | `fighter_hit_palette_end` | `decomp/main_cpu/techniques.c` |
| `$10:C0FD` | S-CPU | `fighter_ignore_hit` | `decomp/main_cpu/techniques.c` |
| `$10:C534` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$10:CD44` | S-CPU | `beam_widen` | `decomp/main_cpu/techniques.c` |
| `$10:CD7C` | S-CPU | `beam_grow` | `decomp/main_cpu/techniques.c` |
| `$10:CD9E` | S-CPU | `beam_shrink` | `decomp/main_cpu/techniques.c` |
| `$10:CDB5` | S-CPU | `beam_narrow` | `decomp/main_cpu/techniques.c` |
| `$10:D95A` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:8400` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:8C5F` | S-CPU | `fighter_pose_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:9780` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:A386` | S-CPU | `fighter_technique_graphics` | `decomp/main_cpu/techniques.c` |
| `$20:A56C` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:A6F2` | S-CPU | `fighter_pose_opponent_first` | `decomp/main_cpu/techniques.c` |
| `$20:AA53` | S-CPU | `fighter_pose_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:C123` | S-CPU | `object_of_kind` | `decomp/main_cpu/techniques.c` |
| `$20:C1B2` | S-CPU | `fighter_leap_to_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:CADA` | S-CPU | `fighter_pose_opponent` | `decomp/main_cpu/techniques.c` |
| `$20:D1AC` | S-CPU | `object_of_kind_or_end` | `decomp/main_cpu/techniques.c` |
| `$20:D1D7` | S-CPU | `object_of_kind_or_end` | `decomp/main_cpu/techniques.c` |
| `$20:E03C` | S-CPU | `object_of_kind` | `decomp/main_cpu/techniques.c` |
| `$20:E77F` | S-CPU | `fighter_pose_opponent` | `decomp/main_cpu/techniques.c` |
| `$0D:C4C1` | S-CPU | `fighter_speed` | `decomp/main_cpu/walk.c` |
| `$0D:F9BD` | S-CPU | `fighter_try_walk` | `decomp/main_cpu/walk.c` |
| `$0D:FD7A` | S-CPU | `fighter_try_guard` | `decomp/main_cpu/walk.c` |
| `$00:8EF4` | SA-1 | `sa1_command_14_beams` | `decomp/sa1_cpu/beams.c` |
| `$2A:A36D` | SA-1 | `sa1_beam_windows` | `decomp/sa1_cpu/beams.c` |
| `$2A:A3EF` | SA-1 | `sa1_beam_flare` | `decomp/sa1_cpu/beams.c` |
| `$2A:A58F` | SA-1 | `sa1_beam_disc` | `decomp/sa1_cpu/beams.c` |
| `$2A:A78D` | SA-1 | `sa1_beam_band` | `decomp/sa1_cpu/beams.c` |
| `$2A:A859` | SA-1 | `sa1_beam_cone` | `decomp/sa1_cpu/beams.c` |
| `$00:8DCC` | SA-1 | `sa1_command_10_collisions` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8004` | SA-1 | `sa1_fighter_boxes` | `decomp/sa1_cpu/collisions.c` |
| `$2A:80ED` | SA-1 | `sa1_bodies_touch` | `decomp/sa1_cpu/collisions.c` |
| `$2A:811E` | SA-1 | `sa1_hits_check` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8353` | SA-1 | `sa1_guards_check` | `decomp/sa1_cpu/collisions.c` |
| `$2A:84B4` | SA-1 | `sa1_guard_covers` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8537` | SA-1 | `sa1_blows_clash` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8703` | SA-1 | `sa1_reflectors_check` | `decomp/sa1_cpu/collisions.c` |
| `$2A:87DE` | SA-1 | `sa1_boxes_world_1` | `decomp/sa1_cpu/collisions.c` |
| `$2A:886A` | SA-1 | `sa1_boxes_world_2` | `decomp/sa1_cpu/collisions.c` |
| `$2A:88F6` | SA-1 | `sa1_boxes_world_object` | `decomp/sa1_cpu/collisions.c` |
| `$2A:89D0` | SA-1 | `sa1_boxes_overlap` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8A66` | SA-1 | `sa1_bodies_separate` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8B92` | SA-1 | `sa1_fighter_protected` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8BFE` | SA-1 | `sa1_hit_record` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8C2F` | SA-1 | `sa1_object_hit_record` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8C4A` | SA-1 | `sa1_objects_clash` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8D03` | SA-1 | `sa1_guard_record` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8D22` | SA-1 | `sa1_object_guard_record` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8D45` | SA-1 | `sa1_spawn_hit_effect` | `decomp/sa1_cpu/collisions.c` |
| `$2A:8DE2` | SA-1 | `sa1_spawn_guard_effect` | `decomp/sa1_cpu/collisions.c` |
| `$00:85B1` | SA-1 | `sa1_command_04_matrix` | `decomp/sa1_cpu/matrix.c` |
| `$00:8758` | SA-1 | `sa1_command_12_matrix_single` | `decomp/sa1_cpu/matrix.c` |
| `$2A:8E31` | SA-1 | `sa1_object_consequence` | `decomp/sa1_cpu/object_hits.c` |
| `$00:80C4` | SA-1 | `sa1_command_02_hide_sprites` | `decomp/sa1_cpu/sprites.c` |
| `$00:80E1` | SA-1 | `sa1_command_05_sprite` | `decomp/sa1_cpu/sprites.c` |
| `$00:80E8` | SA-1 | `sa1_command_03_draw_fight` | `decomp/sa1_cpu/sprites.c` |
| `$00:8157` | SA-1 | `sa1_fighter_draw` | `decomp/sa1_cpu/sprites.c` |
| `$00:8212` | SA-1 | `sa1_fighter_shadow` | `decomp/sa1_cpu/sprites.c` |
| `$00:843F` | SA-1 | `sa1_object_draw` | `decomp/sa1_cpu/sprites.c` |
| `$00:84C2` | SA-1 | `sa1_sprite_composite` | `decomp/sa1_cpu/sprites.c` |
| `$00:8EFB` | SA-1 | `sa1_command_15_sprite_top` | `decomp/sa1_cpu/sprites.c` |
| `$00:8F02` | SA-1 | `sa1_sprite_composite_top` | `decomp/sa1_cpu/sprites.c` |
| `$00:8B03` | SA-1 | `sa1_command_09_bitmap` | `decomp/sa1_cpu/zoom.c` |
<!-- fin -->
