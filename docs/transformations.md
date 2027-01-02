# Transformations

Un ajout de ce projet : **rien de ceci n'existe dans le jeu d'origine**. Seulement en mode HD, et réglable : `transformations = non` sur ordinateur, menu de la
partie sur Android. Le mode Classic n'en sait rien.

Une seule pour l'instant : **Goku en Super Saiyan Blue**. Super Saiyan 3 le remplacera quand tous les dessins HD de Goku seront faits.

## Règles

| | |
|---|---|
| Commande | L et R tenus ensemble une demi-seconde, sans rien d'autre, immobile au sol ou en vol ; la même pour revenir. Dans le jeu d'origine, L et R ensemble à l'arrêt ne font rien |
| Animation | celle de la recharge du jeu : aura dorée, puis l'aura et les cheveux deviennent bleus sur la même image ; l'inverse pour revenir. Elle dure environ une seconde, peut être interrompue par un coup, et ne rend pas de ki |
| Force | +10 d'attaque, +5 de défense, ajoutés aux bonus du jeu (`$6A`, `$6B`) |
| Coût | 5 points de ki par seconde, sans jamais descendre sous 80 |
| Fin | par la commande, à 80 de ki, ou au combat suivant |
| Ordinateur | ne se transforme pas |
| Entraînement | le jeu y ignore les bonus d'attaque et de défense, donc ceux-ci aussi ; démonstration : pas de transformation |

Le coût se compte en trames jouées : quand le jeu ralentit, comme sur la console, le coût ralentit avec lui. Mesuré : 4,2 points par seconde dans un combat où 14 % des trames sont en
retard, autant avec que sans transformation.

## Ajouter une transformation

Un dossier de `mods/characters/`, sans toucher au code. Une transformation au plus par combattant.

| `forme.json` | |
|---|---|
| `nom`, `personnage` | texte ; `goku`, `gohan`… comme dans `assets/hd/combattants` |
| `attaque`, `defense` | 0 à 100 |
| `trames_a_tenir` | 60 pour une seconde |
| `ki_par_seconde` | 0 pour rien |
| `ki_minimum` | au moins 1 : une transformation ne met jamais K.-O. |
| `aura` | facultatif, même forme que `dessins`. Couleurs de plus à changer quand une aura entoure le personnage. La première ne doit être qu'à l'aura : c'est elle qui dit qu'un dessin en a une |
| `dessins` | facultatif. Autres couleurs pour la chevelure des dessins HD : `{"#ancienne": ["#nouvelle", n]}`, n étant la couleur du jeu qu'elle suit (1 à 15) quand le décor change la lumière |
| `originaux` | facultatif. Même chose pour les images du jeu pas encore redessinées : `cheveux`, une couleur que seuls les cheveux ont ; `peau`, une que seule la peau a ; `teintes`, cinq au plus ; `sommet`, les images où tout ce qui dépasse une hauteur est aux cheveux |

Un champ faux, absent ou inconnu est nommé, et le paquet n'est pas écrit.

## Dessiner

Rien n'est à dessiner pour changer seulement la couleur des cheveux : les dessins normaux sont recolorés à la construction du paquet. Une autre coiffure, comme celle du Super Saiyan 3, demande ses
propres dessins :

```bash
python3 -m sprite_converter gabarits goku_blue     # le nom du dossier ; dans reports/gabarits/goku_blue
```

- `bases/` : les dessins HD déjà faits du combattant, dans un cadre agrandi de 36 points (144 pixels) pour de longs cheveux. C'est la base à modifier.
- `guides/` : l'original pâli au même cadre, avec les rectangles du jeu. Contient des images du jeu : à ne pas publier.
- `dessins.json` : ancres, couleurs, ombres et copies. Avec des couleurs nouvelles, compléter `couleurs`.

Enregistrer sous `mods/characters/<dossier>/NNN.png`, à côté de `dessins.json` ; les règles sont celles de [hd_mode.md](hd_mode.md#dessiner-un-combattant). Une image absente est
remplacée par le dessin normal recoloré, puis par l'original teint. Les rectangles de touche ne changent pas : ce sont ceux du jeu.

## Comment ça marche

`engine/characters/forms.c` agit entre deux trames, sur la mémoire du jeu ; le code reconstruit n'est pas modifié. Juste avant une trame, il ajoute les bonus ; juste après, il remet ceux du jeu, sauf si
le jeu vient de les écrire. Entre deux trames, la mémoire du jeu ne contient donc rien d'étranger, à part le ki dépensé. Ses accès ne comptent pas dans la durée des trames.

Pendant la commande, `forms_pad` donne au jeu Y et B à la place de L et R : il joue lui-même sa recharge, avec son aura, ses sons et ses règles. La jauge de recharge est remise en place à chaque trame.

Cheveux, aura et peau partagent des couleurs dans les images du jeu. `hair_tint`, dans `canvas.c`, donne un point aux cheveux si, de proche en proche, il touche la couleur propre aux cheveux avant celle de
la peau. Sur les dessins HD, `recolor`, dans `forms.py`, change le plus grand ensemble de points aux couleurs des cheveux, et les longues mèches qu'un bras en sépare. Les teintes suivent la lumière du décor comme les autres couleurs.

## Contrôles

- `forms_unit.c`, sans ROM : commande, cas où elle est refusée, coût, fin, bonus remis à chaque trame, combat suivant, mode Classic.
- `test_forms.py`, avec la ROM : trois parties enregistrées de 6 000 images, avec le paquet mais sans la commande, identiques à celles du mode Classic ; puis le même combat avec et sans transformation : chaque coup
  enlève exactement 10 points de plus, et le ki baisse au rythme prévu.
- `canvas_unit.c` et `test_drawings.py`, sans ROM : cheveux teints et peau gardée, pour chaque joueur, en 4/3 et en 16/9 ; dessin transformé, `forme.json` faux, guides.
- À l'œil, une fois : les 173 images de Goku teintes, l'animation au sol et dans deux arènes en vol, imposées pour l'essai.

Pas essayé : sur un appareil réel, et l'équilibre des forces en vraie partie.
