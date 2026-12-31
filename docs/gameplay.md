# Mécaniques de jeu

Faits établis sur la ROM japonaise. Colonne « Preuve » :

- **E** : vérifié à l'exécution, par un contrôle automatique ou à l'écran ;
- **C** : lu dans le code, sans contrôle séparé ;
- **H** : hypothèse.

Les noms sont des noms de travail. Les contrôles E sont décrits dans [reverse_engineering.md](reverse_engineering.md).

## Personnages

L'octet `+$00` de la structure donne le personnage (E : relevé pour chaque choix de l'écran de sélection).

| 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 |
|---|---|---|---|---|---|---|---|---|---|
| Goku | Vegeta | Gohan | Gotenks | Vegetto | Piccolo | Freezer | Cell | Mr. Buu | Buu |

## Modes de jeu

L'octet `$32` choisit le mode (table `$00:9315`). Les modes 2 et 3 n'existent pas ; 0 (menu d'essai) n'a jamais été observé en jeu normal.

| Mode | Écran vu | Mode | Écran vu |
|---|---|---|---|
| 1 | combat | 9 | réplique du vainqueur |
| 4 | titre, menu, options | `$0A` | scènes de l'histoire |
| 5 | introduction | `$0B` | senzu (continuer ?), GAME OVER |
| 6 | choix des combattants | `$0C` | texte de fin |
| 7 | inscription au tournoi | `$0D` | dernier écran, après le générique |
| 8 | tableau du tournoi | `$0E` | générique |

- `$1A02` : type de partie (0 histoire, 1 versus, 2 tournoi, 3 entraînement, 4 options). `$1B15` non nul :
  démonstration. (E)
- `$1B28` : avancement de l'histoire, augmenté avant chaque combat, de 1 à 15 (voir [Histoire](#histoire)). (E)
- `$37` : étape du combat sur 6 bits ; 4 = combat en cours. Table de 32 routines, 22 observées. (E)

## Structure d'un combattant

En I-RAM : `$3100` pour le joueur 1, `$3200` pour le joueur 2. `$0D:D7DB` passe de l'une à l'autre.

| Décalage | Rôle | Preuve |
|---|---|---|
| `$00` | personnage | E |
| `$03`, `$07` | X et Y à l'écran | E pour X |
| `$0A`, `$0C` | image courante, image précédente | E |
| `$0E`, `$10` | décalage du dessin (le second sert aussi au flottement) | C |
| `$12` | côté regardé (bit 6 = retourné) | C |
| `$1F`-`$21` | X dans le décor : fraction sur 8 bits, puis position sur 16 bits | E |
| `$22`-`$24` | Y dans le décor, même format ; le sol est à 200 | E |
| `$25` | bit 7 attaque active, bit 3 coup reçu, bit 2 coup reçu d'un projectile | E pour le bit 2 |
| `$26` | bit 0 coup bloqué, bit 4 géré par l'ordinateur, bit 5 coup enchaînable | C |
| `$40`, `$46` | état et phase de l'état | E |
| `$41`, `$44` | jeu d'animations, minuterie | C |
| `$4C`-`$4E` | conditions du moment : au sol, en l'air, adversaire à terre, ki inférieur à 81… | C |
| `$52`-`$5C` | niveau, action et compteurs de l'ordinateur | C |
| `$60`, `$62`, `$64` | ki (la vie), maximum, valeur affichée (avance de 1 par trame) | E pour `$60` et `$62` |
| `$66` | jauge de recharge, de 0 à 12 | E |
| `$68` | jauge d'étourdissement, maximum 20, +1 toutes les 16 trames | C (de 8 à 20 observé) |
| `$6A`, `$6B` | bonus d'attaque et de défense | E |
| `$78` | dégât du dernier coup | E |
| `$7C`, `$7E` | vitesses X et Y (8.8) | E pour Y |
| `$86` | gravité, propre au personnage (`$76`, `$78` ou `$7D`) | E |
| `$88`, `$8C` | vitesse et durée du recul ; contre un mur, l'attaquant recule à sa place | C |
| `$90` | ressource graphique chargée | E |
| `$92`, `$93` | état et phase de l'attaquant au dernier coup, ou type du projectile | E |
| `$97` | collisions : bit 7 corps, bit 6 coup, bit 5 garde, bits 4 et 3 pour les projectiles | C |
| `$A0`-`$DF` | 8 rectangles (x1, y1, x2, y2) : 2 corps, 2 attaque, 2 garde, 2 vulnérables ; `$0080` = absent | C |
| `$E8`-`$EF` | boutons tenus et nouveaux, gauche/droite et L/R échangés selon le côté | E pour `$EC` |

Autres octets lus dans le code mais encore mal compris : `$27`, `$28`, `$30`, `$32`, `$35`, `$4A`, `$7A`, `$94`-`$96`,
`$F0`.

## États

À chaque trame, `$0F:8004` saute à l'entrée [personnage][état] de la table `$0F:8075` : 10 × 256 pointeurs, vers
431 routines distinctes. 767 entrées mènent à une routine vide ; 54 routines sont communes aux 10 personnages.
195 routines ont été vues dans les parties tracées, 390 en comptant les combats
de contrôle. Toutes sont reconstruites : [decompilation.md](decompilation.md).

| États | Rôle | Preuve |
|---|---|---|
| `$00`-`$05` | immobile, marche avant, marche arrière, accroupi, se relève, saut | E sauf `$04` |
| `$0C` | recharge (B + Y tenus) | E |
| `$0D`, `$0E`, `$10`, `$12` | garde, puis recul de garde debout, accroupi, en l'air | E sauf `$12` |
| `$13`-`$24` | réactions aux coups | E en partie |
| `$30`, `$34` | tenu par une projection | E pour `$30` |
| `$3C`, `$F8`, `$FA` | début du round | C |
| `$41` | demi-tour | C |
| `$60`, `$71`, `$73`, `$83` | immobile, recharge, garde, demi-tour en vol | E pour `$60` |
| `$90` et plus | attaques ; avec Goku, `$92` = Y, `$9A` = X, `$9B` = A | E |

## Projectiles et effets

Dix places de 16 octets, `$3300` à `$3390`, une sur deux par joueur (bit 4 de l'adresse : joueur 2). Une place contient :

| Décalage | Contenu |
|---|---|
| +0 | bits 0 à 3 famille ; 4 et 5 force ; 6 peut toucher ; 7 présent |
| +1 | numéro dans la famille |
| +2, +3, +4 | image, tuiles, drapeaux (bit 6 : retourné) |
| +6, +9 | position X, position Y |
| +`$0B` | âge en trames |
| +`$0C`, +`$0E` | vitesses X et Y |

La famille est le numéro du personnage à qui l'objet appartient, ou 10 pour ce qui est commun à tous (étincelles, souffles,
rayons). `$0F:B467` donne une table par famille : 190 sortes, 151 routines, dont 114 vues dans les combats de contrôle.

**Deux projectiles qui se heurtent** (`$2A:8C4A`) : le plus fort continue, à force égale les deux disparaissent.

**Un projectile qui touche** (`$2A:8E31`) devient autre chose selon sa sorte : (C, comparé au C reconstruit)

| Suite | Sortes |
|---|---|
| éclate en `$028A`, ou `$178A` et `$188A` pour les rayons larges | la plupart |
| ne touche plus mais continue, avec une étincelle | 16 sortes |
| touche à chaque trame | famille 5, `$05` à `$07` |
| prend la victime dans le rayon, même en garde (état `$37`) | famille 6, `$15` |
| change la victime en boule (état `$4D`, objet `$0483`) | famille 3, `$03` |
| saisit ou tire la victime devant le lanceur | famille 5, `$0B` ; famille 8, `$04` et `$17` |
| aucune suite | les autres |

## Décors et arènes en vol

`$054E` est le décor, de 0 à 17. La table `$00:BA4E` donne `$0552`, non nul pour les décors 3 à 8 et 16 : le combat
s'y passe en vol, sans gravité, avec d'autres états et une autre liste de techniques. (E)

Trois coups, communs aux 10 personnages, projettent l'adversaire dans un autre décor s'il lui reste du ki (dégât 24) :

| Coup | Manipulation (face à droite) | États au sol / en vol |
|---|---|---|
| vers le haut | bas, bas-avant, avant + X | `$9F` / `$C8` |
| vers le côté | avant, arrière, avant + X | `$A0` / `$C9` |
| vers le bas | bas, bas-arrière, arrière + X | `$A1` / `$CA` |

`$0D:E158` choisit le décor d'arrivée selon la direction et le décor actuel. `$DD` désigne l'un de 25 jeux de décors :
0, 5 et 10 ont été vus en versus, 15 à 18 et 20 dans l'histoire, 23 au tournoi. Les 25 jeux sont dans la table `LINKS` de
`decomp/main_cpu/stage_change.c` ; 9, 14 et 16 sont identiques au 4. En démonstration, les passages vers les décors 6 à 8 sont le plus
souvent fermés. Le jeu 0 :

| Décor | Haut | Côté | Bas |
|---|---|---|---|
| 0 | 3 ou 6 (vol) | 12 ou 13 | — |
| 3 (vol) | 9 | 6 | 0 ou 13 |
| 6 (vol) | 9 | 3 | 0 ou 12 |
| 9 | — | 3 ou 6 | — |
| 12 | 3 ou 6 | 0 ou 13 | — |
| 13 | 3 ou 6 | 0 ou 12 | — |

Dans ce jeu, quand il y a deux arrivées, la moitié du décor où se trouve le combattant décide pour le haut et le bas ; pour le côté, c'est le
sens où regarde son adversaire. Les passages 0 → 6, 6 → 3 et 3 → 0 ont été joués dans Mesen ; toute la table a été comparée au code
d'origine (32 000 essais au hasard). Les jeux 5 et 10 ont la même forme avec d'autres numéros (2 → 8 et 8 → 5
joués).

## Règles vérifiées

**Déplacement vertical.** Y += vitesse, puis vitesse += gravité. 20 779 pas, aucun écart. En vol, la vitesse n'est
pas modifiée par la gravité.

**Position à l'écran.** X écran = X décor − caméra. 220 380 cas exacts ; 1 140 où l'état réécrit X juste après ; 114
(0,05 %) inexpliqués, par exemple pour un combattant tenu par l'adversaire.

**Dégâts.** Les 595 pertes de ki observées sont toutes expliquées, à l'unité près : 317 coups, 234 projectiles,
11 projections, 5 coups bloqués et 28 coûts de technique.

```
dégât = valeur du coup + attaque de l'adversaire − défense      (0 si négatif ; $0D:D12E)
```

- Les bonus ne comptent ni en entraînement, ni en démonstration, ni si `$27` bit 2 est mis chez l'attaquant.
- La valeur vient de la table `$3D:8000` pour les coups, de `$3D:9624` pour les projectiles. Pour les projections et les
  techniques scénarisées, elle est écrite dans la routine : 40 le plus souvent, jusqu'à 150.
- Un coup bloqué coûte 1/8 ou 1/16 de cette valeur si les bits 5 ou 6 de sa donnée le demandent, sinon rien.
- Certaines techniques coûtent 5 ou 10 de ki à leur auteur. Le code empêche ce coût de le mettre à 0. (C)

**Recharge.** Tenir B + Y : la jauge `$66` avance toutes les 2 trames ; après 12, elle repart de 0 et le ki gagne 5, sans
dépasser le maximum. 66 entrées en recharge et 51 gains observés, aucun écart.

**Garde.** Reculer suffit, sans autre bouton, si l'adversaire a une attaque enchaînable ou un projectile actif à l'écran, et
s'il n'est pas du côté opposé de l'image. (`$0D:FD7A`)

**Course et saut.** L ou R tenu accélère la marche et le vol. Un double appui donne un bond. En vol, une diagonale vaut les
trois quarts de la vitesse sur chaque axe ; un saut en diagonale, une fois et demie. Vitesses : `$3D:9D9B`, 32 octets par
personnage. (`$0D:F9BD`)

**Ralenti.** À la fin du round (`$30B0` bit 1), une trame sur deux est sautée. (`$0E:821C`)

## Techniques

`$0D:EDF8` parcourt la liste du personnage. Chaque entrée de 8 octets donne les conditions exigées (comparées à
`$4C`-`$4E`), le coût en ki, la manipulation, puis l'état à lancer. (E pour le coût et l'état, C pour le reste)

- Listes : `$3D:9EEF` + décalage du personnage (`$0D:F5CF`) ; sol +0, air +`$88`, vol +`$C8`.
- Manipulations : `$0D:F2E6`, comparées à un historique des 240 dernières trames de chaque manette (BW-RAM `$6010` et
  `$61F0` pour les boutons tenus, `$63D0` et `$65B0` pour les nouveaux appuis).

## Ordinateur

`$2A:AA26` remplace la manette d'un combattant géré par l'ordinateur : il essaie des comportements dans l'ordre et
garde le premier qui répond. L'ordinateur passe par les mêmes entrées qu'un joueur : il tient et frappe des boutons, et ses
manipulations entrent dans le même historique. Un seul avantage trouvé dans
le code reconstruit : il n'a pas à tenir la direction des manipulations à charger (`$0D:F27C`). Code : `decomp/main_cpu/computer/`. (C)

**Chaque trame**, dans cet ordre :

1. au sol, il martèle A pour se relever ; pendant certaines techniques à charger, il tient A si l'adversaire est loin ou à terre ;
2. projeté en l'air ou juste après une garde, il choisit une riposte ;
3. pendant les scènes où un bouton est demandé, il en choisit un ;
4. sinon, il garde l'action en cours, ou en change : adversaire à portée de prise, projectile qui arrive, délai écoulé.

**Choix d'une action.** Une table par personnage (`$2A:B291`, vers `$0A:C7C7` et suivantes, 1 120 octets chacune). La ligne dépend de
la distance (4 valeurs au sol, 8 places en vol), de ce que fait l'adversaire (16 genres, tables `$2A:B719` et `$2A:B761`) et du
ki, au-dessus de 80 ou non. Chaque ligne contient 4 actions, départagées par le hasard.

**Action.** Une action est une suite d'étapes : attendre, avancer, reculer donc garder, sauter, frapper un bouton après un délai,
jouer une manipulation (66 suites, `$2A:BC2E`). Un changement d'état du combattant fait passer à l'étape suivante. `$2A:AE91` contient
256 actions au sol et 256 en vol, jouées par 207 routines ; 206 sont le même fragment de code suivi d'une liste d'étapes.

**Niveau** (`$52`, de 0 à 3 ; au-delà, comme 3) :

| Réglage | 0 | 1 | 2 | 3 |
|---|---:|---:|---:|---:|
| Trames entre deux choix d'action | 19 | 11 | 9 | 5 |
| Trames avant de réagir à un projectile | 19 | 13 | 7 | 1 |
| Saisit une occasion de riposte après une garde | jamais | 4/16 | 8/16 | 14/16 |
| Réagit à un adversaire à portée de prise, par trame | 2/16 | 4/16 | 6/16 | 8/16 |
| Appuie sur A pour se relever, une trame sur | 16 | 8 | 4 | 2 |

Une exception : si l'adversaire est à terre ou recharge son ki, un nouveau choix n'a lieu que toutes les 65 trames, à tous les niveaux.

## Tournoi

Huit places, sept combats : quatre quarts de finale, deux demi-finales, la finale. Code : `decomp/main_cpu/menus/tournament.c`. (E)

- L'ordinateur joue au niveau 1 en quart de finale, 2 en demi-finale, 3 en finale (`$02:C2F6`).
- Entre deux ordinateurs, le combat n'est pas joué : le vainqueur est tiré au hasard.
- Select, avant un combat, échange les manettes des deux adversaires.
- À l'inscription, Start confie toutes les places à l'ordinateur.

**Réplique du vainqueur** (mode 9) : une par couple (vainqueur, vaincu), table `$02:BDFA`. (E)

## Histoire

Quatorze combats, numérotés de 1 à 15 : le 2 n'existe que dans les tables. L'ordinateur y joue toujours au niveau 2 (`$02:D720`). Adversaires, table `$02:DA22`. (E)

| Combat | Joueur | Ordinateur | Après une défaite |
|---:|---|---|---|
| 1 | Piccolo | Freezer | l'histoire continue, autre scène |
| 3 | Goku | Freezer | « continuer ? » |
| 4 | Vegeta | Cell | l'histoire continue, autre scène |
| 5 | Goku | Cell | « continuer ? » |
| 6 | Goku | Vegeta | l'histoire continue, autre scène |
| 7 | Vegeta | Mr. Buu | l'histoire continue, autre scène |
| 8, 9 | Goku | Mr. Buu, puis Buu | « continuer ? » |
| 10, 11 | Vegeta, puis Mr. Buu | Buu | l'histoire continue, même scène |
| 12 | Goku | Buu | « continuer ? » |
| 13 | Gohan | Gotenks | « continuer ? », ou fin 0 s'il ne reste aucun essai |
| 14 | Goku | Gohan | « continuer ? », ou fin 1 s'il en reste un |
| 15 | Gohan | Vegetto | « continuer ? », ou fin 2 s'il en reste deux |

Le compteur saute de 1 à 3, car la scène d'avant le combat 3 l'augmente aussi (`$02:DDC9`). Après une défaite au combat 2, la table des
scènes mènerait en `$02:0000`, où il n'y a pas de code. (E)

Il y a trois essais. **Les trois derniers combats dépendent de ceux qui restent** : une victoire au 13e ne mène au 14e qu'avec au moins
deux essais, sinon c'est la fin 1 ; une victoire au 14e ne mène au 15e qu'avec les trois, sinon c'est la fin 2. Gagner le 15e donne la fin 3. (E)

Le numéro de la fin est en `$1B24`. Il ne change que le nombre d'images montrées à la fin du générique ; seule la fin 3 les montre toutes. (E)

## Hasard

`$00:9720` calcule `$62 = 5 × $62 + 17` sur 16 bits, en boucle tant que le jeu attend la trame suivante. **La suite
obtenue dépend du nombre exact de cycles restants à chaque trame.** Un moteur natif ne la reproduira pas à l'identique
sans compter ces cycles. Pour comparer le code C, la valeur relevée ou tirée au sort est imposée à chaque trame ; pour le
moteur, le choix reste à faire en phase 5.

## À établir

Rôle précis de chaque état et de chaque technique, signification des drapeaux restants, réglages du menu qui donnent son
niveau à l'ordinateur.
