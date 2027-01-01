# Mode HD

Le jeu reste celui du mode Classic, sans une instruction de différence ; seul l'affichage change. **12 images de Goku sur 169 sont
redessinées** (garde, pas, accroupi, élan, recul, direct : 000 à 006, 013 à 015, 056 et 074), dans `assets/hd/combattants/goku` ; aucune autre ne l'est encore.

## Ce que l'on voit aujourd'hui

L'image fait 1024 × 896, quatre points sur quatre pour chaque point de la console.

| | Aujourd'hui |
|---|---|
| combattants | le dessin du paquet s'il existe ; sinon l'original agrandi |
| sol en perspective, rayons, halos, fenêtres | calculés à la taille HD : plus de détail que l'original, sans rien inventer |
| décors, effets, textes, interface | agrandis |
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

### Couleurs

Le jeu change les couleurs d'un combattant : second joueur, décor de nuit, éclairs, fondus. Chaque couleur d'un dessin suit donc une des quinze couleurs d'origine, la
plus proche, ou celle que fixe `"couleurs": {"#rrvvbb": n}` dans `dessins.json`. Quand le jeu garde les couleurs d'origine, le dessin est montré tel quel. Sinon il est
éclairci, assombri ou teinté comme elle, et devient noir ou blanc quand elle le devient. `controler` ne peut pas voir une mauvaise liaison : comparer le second joueur, en jeu.

## Le paquet `.hdpack`

Un seul fichier, lu sans copie. Entiers petit-boutistes.

| Place | Contenu |
|---|---|
| 0 | `HDPACK1` et un saut de ligne, puis le nombre d'images sur 4 octets |
| 12 | une entrée de 22 octets par image, dans l'ordre des noms : nom (4), échelle (1), nombre de couleurs (1), largeur, hauteur, ancre x, ancre y (2 chacun), place des couleurs (4), place des lignes (4) |
| ensuite | couleurs : rouge, vert, bleu, couleur d'origine suivie (0 : la plus proche) ; lignes : (points vides, points peints, leurs indices)…, finies par 0, 0 |

Nom d'un combattant : `0x10000000 | personnage << 16 | image`. D'un objet : `HD_OBJECT` dans `machine.h`. Un fichier abîmé est refusé à l'ouverture, et le jeu continue sans lui.

## Comment ça marche

1. `decomp/sa1_cpu/sprites.c` compose l'image comme l'original, et **note** en plus son nom, sa place et ses sprites dans `hd_drawing`, hors de la mémoire du jeu. Sans mode HD, rien n'est noté.
2. Le moteur attend que ces sprites partent vers l'écran, une trame plus tard, et vérifie que ce sont bien eux.
3. `canvas.c` reçoit les mêmes lignes que l'affichage Classic, garde chaque plan à part, remplace les sprites notés par leur dessin et réunit le tout à la taille HD.

Ordre, fenêtres, transparences et fondus suivent donc les règles de la console. Le rendu Classic n'emploie aucun code du mode HD.

## Contrôles

- **Paquet témoin** : toutes les images originales des combattants, passées par le chemin des dessins. Une image sur dix des 22 parties enregistrées, sans lissage, doit
  être identique au mode Classic, point par point : `python3 -m verification.canvas`, `reports/mode_hd.md`. Le témoin reste sur la machine, il contient les images du jeu.
- **16/9** : sur les mêmes images, tant que rien n'a glissé au bord d'un décor, les 256 points du milieu doivent aussi être ceux du mode Classic. Les côtés n'ont pas de
  référence : ils ont été regardés, dans les 18 décors, caméra à gauche, au milieu et à droite.
- `canvas_unit.c`, sans ROM : tous les modes et mélanges tirés au hasard, pentes, fenêtres, sol, place et ordre d'un dessin, paquets abîmés ; côtés du 16/9 comparés à ce que la console montrerait en se tournant.
- `test_drawings.py`, sans ROM : PNG, fautes de dessin, paquet, guides. `test_canvas.py` : un faux dessin suivi du PNG jusqu'à l'écran.

Dans les mélanges à moitié et les fondus, le mode HD garde trois bits de plus que la console : les dégradés sont plus doux, d'un cran au plus.

## Limites

- 12 dessins pour 1 954 images de combattants : pendant une animation, dessins et originaux agrandis se suivent. L'application Android emporte les dessins de `assets/hd` ; la construction de l'APK fabrique le paquet, sans ROM. L'aperçu de la visionneuse ne montre encore ni les copies ni les ombres ajoutées.
- Objets et projectiles sont reconnus, mais leurs couleurs de référence ne sont pas encore reliées ; décors et interface ne peuvent pas encore être remplacés.
- Un dessin remplace une image du jeu : pas encore d'images en plus entre deux.
- Sur ordinateur, une image prend environ 4,5 ms en HD contre 1,1 ms en Classic, pour 16,6 disponibles. Sur la Retroid Pocket 6, la version 0.3 prenait 12,5 ms en HD sur un seul cœur, avec cinq images sautées
  en cinq secondes. Depuis la 0.4, `platform/sdl/crew.c` partage le dessin entre quatre cœurs ; à mesurer de nouveau sur l'appareil.
