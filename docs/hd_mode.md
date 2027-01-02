# Mode HD

Le jeu reste celui du mode Classic : tant que personne ne se transforme ([transformations.md](transformations.md), un ajout que l'on peut couper), seul l'affichage change. **24 images de Goku sur 169 sont
redessinées** (garde, pas, saut, roulade, accroupi, gardes, premiers coups : 000 à 016, 021, 022, 056, 070, 071, 074 et 189), dans `assets/hd/combattants/goku` ; aucune autre ne l'est encore.

## Ce que l'on voit aujourd'hui

L'image fait 1024 × 896, quatre points sur quatre pour chaque point de la console.

| | Aujourd'hui |
|---|---|
| combattants | le dessin du paquet s'il existe ; sinon l'original agrandi |
| sol en perspective, rayons, halos, fenêtres | calculés à la taille HD : plus de détail que l'original, sans rien inventer |
| objets, projectiles, effets ; plans des décors | le dessin du paquet s'il existe ; sinon agrandis. **Aucun n'est encore dessiné** |
| textes, interface | agrandis |
| sprites trop nombreux sur une ligne | tous montrés ; la console en cachait |

L'agrandissement suit les contours (Scale2x appliqué deux fois). **C'est un remplacement provisoire, pas le but** : le cahier des charges demande des images redessinées.
Trois réglages : Classic (par défaut), HD, et HD sans lissage.

## Le 16/9

Réglage à part, éteint par défaut, qui n'agit qu'en mode HD et pendant un combat : 348 points au lieu de 256, **46 de plus de chaque côté**. Rien n'est étiré : avec des points de 8 sur 7, 348 × 224
fait 1,776, et un écran 16/9 fait 1,778. Les menus, les textes et les barres gardent leur taille et leur place, au milieu. Le combat est le même : ce qui
se passe sur les côtés existait déjà, l'original ne le montrait pas.

| Ce que l'on voit sur les côtés | D'où cela vient |
|---|---|
| décors 0 à 2, 9 à 17 | des plans dessinés sur 512 points. La position allant de 0 à 255, l'image large s'arrête à 46 points du bord : au bout du décor, c'est le combat qui s'approche du bord de l'image |
| ciel des décors 16 et 17 | 384 points seulement : il cesse de suivre le décor près des bords |
| décors 3 à 5 | des plans de 256 points, que la console répète |
| mer des décors 6 à 8 | un motif de 512 points, répété ; le ciel, de 512 points, s'arrête à son bord |
| combattants et objets à droite de l'écran | `composite` écarte les sprites qui commencent après 255, mais garde ceux de gauche. Ils sont notés dans `hd_drawing.beyond`, hors de la mémoire du jeu |
| rayons et disques | le jeu les coupe au bord de son écran ; leur vraie étendue est lue dans `I_BEAM_1` et `I_BEAM_2` |
| bandes de vitesse, entre deux décors | le motif, 65 points tous les 128, est continué |

Les mots « READY » et « FIGHT » sont des sprites : ils glissent avec le combat si la caméra est près d'un bord. Un changement de décor commence quand le combattant
sort de l'écran d'origine, et non de l'image large : on le voit donc parfois encore au bord.

## Dessiner un combattant

Il faut sa propre ROM, et avoir extrait ses images (`python3 -m asset_extractor`). Avec `PYTHONPATH=tools` :

```bash
python3 -m sprite_converter gabarits goku 0 1 2    # guides dans reports/gabarits/goku ; sans numéro, toutes les images
# dessiner ; enregistrer sous assets/hd/combattants/goku/000.png, et y copier reports/gabarits/goku/dessins.json
python3 -m sprite_converter controler              # dit ce qui ne va pas, et ce qui reste à dessiner
python3 -m sprite_converter apercu                 # les animations du jeu avec les dessins, à côté de l'original
python3 -m sprite_converter construire             # build/hd.hdpack
build/hyper_dimension --graphismes hd --paquet build/hd.hdpack
```

Un guide montre l'image d'origine pâlie, le sol, l'ancre en orange et les rectangles de collision (bleu : corps, rouge : attaque, jaune : garde, vert :
touchable). **Un guide contient une image du jeu : il ne se publie pas, et un dessin ne doit pas en reprendre les points.**

Règles d'un dessin :

- PNG de 8 bits par composante ; un point est plein ou vide, jamais à demi transparent ; 255 couleurs au plus ;
- échelle libre de 1 à 16 points HD pour un point d'origine, la même pour tout un personnage. À 4, un point du dessin est un point de l'écran ;
- taille libre : le dessin peut dépasser l'original. `ancres` dit où est le point d'ancrage dans le PNG ; celle du guide convient si l'on dessine par-dessus ;
- les rectangles de collision ne bougent pas : ils sont au jeu, pas au dessin ;
- plusieurs images du jeu se suivent dans une animation : l'aperçu montre si elles vont ensemble.

### Ombre au sol

Elle ne se dessine pas. `"ombres": {"NNN": [gauche, haut, droite, bas]}` dans `dessins.json`, en points HD depuis l'ancre, demande un ovale uni derrière le
dessin. L'étendue vient de la mesure des ombres d'origine ; l'ovale remplace leur contour irrégulier. Une image absente de cette liste n'a pas d'ombre.

### Copies

Le jeu a des images jumelles ou presque, avec et sans ombre par exemple. `"copies": {"075": "074"}` montre le dessin 074 pour l'image 075, avec l'ombre de celle-ci, tant que `075.png` n'existe pas.

### Dissolutions

Quand un combattant disparaît, apparaît ou file trop vite, le jeu montre des images où deux copies de la même pose s'entrelacent en damier, ou dont il manque des
points. Elles ne se dessinent pas : `"dissolutions": {"044": {"dessin": "045", "copies": [[0, -4, 100, 100], [0, 8, 100, 100]]}}` calcule l'image 044 à partir du
dessin 045. Une copie est `[décalage x, décalage y, largeur, hauteur]`, en points HD puis en centièmes depuis l'ancre. `"points": 57` garde 57 points sur 100. Le
damier est fait de carrés d'un demi-point d'origine. Un vrai dessin `044.png` passe devant, et une transformation recolorée en profite aussi.

Pour Goku, mesuré sur les images d'origine :

| Image | Dessin de départ | Effet | Part des points d'origine expliquée |
|---|---|---|---|
| 044, 039 | 045, 040 | deux copies, 1 point plus haut et 2 points plus bas | 96 %, 90 % |
| 043, 038 | 045, 040 | deux copies tassées vers les pieds, 57 points sur 100 | 44 %, 41 % : approché |
| 123 | 000 | deux copies élargies, l'une vers la droite, l'autre vers la gauche | 55 % : approché |
| 124 | 125 | une copie juste, une élargie vers la gauche | 86 % |
| 126 | 127 | une seule copie, à 92 sur 90 centièmes ; le damier du pied et de l'ombre n'est pas repris | 86 % |

Les pourcentages viennent des deux copies qui expliquent le mieux chaque image d'origine ; les valeurs retenues en sont proches, calées aussi sur sa largeur et sa hauteur.

### Objets déjà dans le dessin

Le jeu pose parfois un morceau du combattant à part : les cheveux noirs de Goku, sur les images 040 à 042, 048 à 052 et 159 à 162, sont des objets. Un dessin se fait
entier, avec eux. `"objets_inclus": [5, 7, 8, 9]` nomme ces suites d'objets : elles ne se montrent pas quand l'image du combattant est un dessin, et restent sur une image d'origine.

### Couleurs

Le jeu change les couleurs d'un combattant : second joueur, décor de nuit, éclairs, fondus. Chaque couleur d'un dessin suit donc une des quinze couleurs d'origine, la
plus proche, ou celle que fixe `"couleurs": {"#rrvvbb": n}` dans `dessins.json`. Quand le jeu garde les couleurs d'origine, le dessin est montré tel quel. Sinon il est
éclairci, assombri ou teinté comme elle, et devient noir ou blanc quand elle le devient. `controler` ne peut pas voir une mauvaise liaison : comparer le second joueur, en jeu.

## Dessiner un objet, un projectile ou un effet

Comme un combattant : même règles de PNG, d'ancre, de copies et de couleurs. Un fichier s'appelle `SS_II.png` : la suite, puis l'image dans cette suite.

```bash
python3 -m sprite_converter gabarits objets/goku 1 2     # suites 1 et 2 ; sans numéro, toutes
python3 -m sprite_converter gabarits objets/communs      # étincelles, poussière, éclats : à tous les combattants
# enregistrer sous assets/hd/objets/goku/01_00.png, avec son dessins.json
```

`"palettes": {"01": 280}`, rempli par le gabarit, dit quelle palette du jeu emploie chaque suite : c'est à elle que les couleurs du dessin sont comparées.
Les grands rayons n'ont pas d'image : le jeu les fait en éclaircissant une zone de l'écran. Le mode HD les calcule déjà à sa taille ; seuls leurs bouts sont des objets.

## Dessiner un décor

Un décor a deux plans, dessinés entiers : `plan1` devant, `plan2` derrière ; au-dessus de la mer, `plan1` est le ciel et `sol` la mer, vue en perspective.

```bash
python3 -m sprite_converter gabarits decors/00           # guides dans reports/gabarits/decors/00 : plan1.png, plan2.png et couleurs.txt
# enregistrer sous assets/hd/decors/00/plan1.png et plan2.png, avec son dessins.json
```

| Plan | Taille à l'échelle 4 |
|---|---|
| décors 0 à 2 et 9 à 17, `plan1` et `plan2` ; ciel des décors 6 à 8 | 2048 × 1024 |
| décors 3 à 5 | 1024 × 1024 |
| `sol` des décors 6 à 8 | 2048 × 2048 |

- Le guide n'est pas pâli : là où `plan1` est vide, on voit `plan2`. Un dessin doit garder ce vide, et peut en changer le contour.
- Échelle de 1 à 4, 255 couleurs par plan, mêmes règles de PNG. Un plan peut être remplacé sans l'autre.
- Le bord droit continue sur le bord gauche : la console répète ses plans, surtout le ciel et la mer. Les deux bords doivent se raccorder.
- Le jeu décide, case par case de 8 points d'origine, si un plan passe devant les combattants. Le dessin garde ces cases : un objet du premier plan reste à sa place.
- `"aussi": [1, 2]` : les décors 1 et 2 sont le décor 0 sous une autre lumière. Ils montrent le même dessin, aux couleurs du soir ou de la nuit, tant qu'ils n'ont pas le leur.
  Le premier plan du décor 5 diffère un peu de ceux des décors 3 et 4.
- Les lueurs et éclairs des décors 12 à 17 sont des couleurs que le jeu fait tourner. Une couleur du dessin n'y participe que si `"couleurs": {"#rrvvbb": n}` la lie à l'une de celles
  que `guides/couleurs.txt` dit « animée ». Sinon elle reste fixe.

## Le paquet `.hdpack`

Un seul fichier, lu sans copie. Entiers petit-boutistes.

| Place | Contenu |
|---|---|
| 0 | `HDPACK3` et un saut de ligne, puis le nombre d'images et le nombre de transformations, sur 4 octets chacun |
| 16 | 36 octets par transformation : personnage, attaque, défense, un octet vide, trames à tenir, trames par point de ki, ki minimum (2 chacun), couleur propre aux cheveux, à la peau, cinq teintes (couleur du jeu, puis rouge, vert, bleu), images et hauteur du sommet (3), un octet vide |
| ensuite | une entrée de 24 octets par image, dans l'ordre des noms : nom (4), échelle (1), nombre de couleurs (1), largeur, hauteur, ancre x, ancre y, palette d'origine (2 chacun), place des couleurs (4), place des lignes (4) |
| ensuite | couleurs : rouge, vert, bleu, couleur d'origine suivie (0 : la plus proche) ; lignes : (points vides, points peints, leurs indices)…, finies par 0, 0 |

Nom d'un combattant : `0x10000000 | personnage << 16 | image`. D'un objet : `HD_OBJECT` dans `machine.h`. D'un plan de décor : `HD_STAGE` dans `pack.h`. D'une suite d'objets déjà dessinée : `HD_INCLUDED`, sans image. D'un combattant transformé : le même, plus `0x01000000`. Un paquet des versions 1 et 2 est à construire de nouveau. Un fichier abîmé est refusé à l'ouverture, et le jeu continue sans lui.

## Comment ça marche

1. `decomp/sa1_cpu/sprites.c` compose l'image comme l'original, et **note** en plus son nom, sa place et ses sprites dans `hd_drawing`, hors de la mémoire du jeu. Sans mode HD, rien n'est noté.
2. Le moteur attend que ces sprites partent vers l'écran, une trame plus tard, et vérifie que ce sont bien eux.
3. `canvas.c` reçoit les mêmes lignes que l'affichage Classic, garde chaque plan à part, remplace les sprites notés par leur dessin, les plans du décor par les leurs, et réunit le tout à la taille HD.

Ordre, fenêtres, transparences et fondus suivent donc les règles de la console. Le rendu Classic n'emploie aucun code du mode HD.

## Contrôles

- **Paquet témoin** : toutes les images originales des combattants, des objets et des 36 plans de décor, passées par le chemin des dessins. Une image sur dix des 22 parties enregistrées, sans lissage, doit
  être identique au mode Classic, point par point : `python3 -m verification.canvas`, `reports/mode_hd.md`. Le témoin reste sur la machine, il contient les images du jeu.
- **16/9** : sur les mêmes images, tant que rien n'a glissé au bord d'un décor, les 256 points du milieu doivent aussi être ceux du mode Classic. Les côtés n'ont pas de
  référence : ils ont été regardés, dans les 18 décors, caméra à gauche, au milieu et à droite.
- **Les 18 décors**, forcés l'un après l'autre (essai fait une fois, hors de la suite de tests) : 92 images chacun, avec et sans le paquet témoin, en 4/3 et en 16/9. Identiques, sauf le cas de la mer décrit dans les limites.
- `canvas_unit.c`, sans ROM : tous les modes et mélanges tirés au hasard, pentes, fenêtres, sol, place et ordre d'un dessin, paquets abîmés ; côtés du 16/9 comparés à ce que la console montrerait en se tournant.
- `test_drawings.py`, sans ROM : PNG, fautes de dessin, paquet, guides. `test_canvas.py` : un faux dessin suivi du PNG jusqu'à l'écran.

Dans les mélanges à moitié et les fondus, le mode HD garde trois bits de plus que la console : les dégradés sont plus doux, d'un cran au plus.

## Limites

- 48 dessins pour 1 954 images de combattants : pendant une animation, dessins et originaux agrandis se suivent. L'application Android emporte les dessins de `assets/hd` ; la construction de l'APK fabrique le paquet, sans ROM. L'aperçu de la visionneuse ne montre encore ni les copies ni les ombres ajoutées.
- L'interface, les menus et les ombres au sol d'un combattant non dessiné ne peuvent pas encore être remplacés. L'aperçu de la visionneuse ne montre que les combattants.
- Décors 6 à 8 en 4/3 : si la caméra dépassait la carte de la mer, l'original montrerait des points parasites ; un dessin y montre la mer. Vu en forçant le décor, jamais dans une partie enregistrée.
- Un dessin remplace une image du jeu : pas encore d'images en plus entre deux.
- Sur ordinateur, une image prend environ 4,5 ms en HD contre 1,1 ms en Classic, pour 16,6 disponibles. Sur la Retroid Pocket 6, la version 0.3 prenait 12,5 ms en HD sur un seul cœur, avec cinq images sautées
  en cinq secondes. Depuis la 0.4, `platform/sdl/crew.c` partage le dessin entre quatre cœurs ; à mesurer de nouveau sur l'appareil.
