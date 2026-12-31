# Ressources extraites

`python3 -m asset_extractor` lit votre ROM et écrit dans `assets/classic/`, que Git ignore. **Ces fichiers sont la
propriété des ayants droit : ne les publiez pas.** L'extraction prend quelques secondes et refuse toute autre version.

`assets/classic/visionneuse.html` s'ouvre dans un navigateur, sans serveur ni connexion : animations avec leurs
rectangles de collision, objets, décors, écrans, textes, sons.

## Règles

- Les PNG sont indexés, sans lissage ni changement d'échelle. L'indice d'un pixel est celui de la console : numéro de
  palette × 16 + couleur. La couleur 0 d'une palette est transparente.
- Un numéro d'image, d'état, de palette ou de son est toujours celui du jeu.
- Une image est réduite à ses pixels visibles ; `ancre` est la position du combattant dans cette image. Les rectangles et
  les décalages partent de l'ancre, jamais des bords du fichier : un dessin HD d'une autre taille garde les mêmes
  collisions.

## Dossiers

| Dossier | Contenu |
|---|---|
| `combattants/<nom>/` | `images/NNN.png`, `ombres/`, deux portraits, `combattant.json` |
| `objets/` | projectiles et effets : `GG/SS_II.png` (genre, suite, image), `objets.json` |
| `decors/` | 18 décors : `plan1` devant, `plan2` derrière, `sol` pour le mode 7 |
| `ecrans/` | `planches/` : tuiles brutes ; `plans/` : écrans recomposés. `observe: false` : jamais vu pendant les essais |
| `textes/` | 122 messages en images et en numéros de glyphes, table des citations de victoire |
| `audio/` | échantillons, 46 voix, 111 effets, 20 musiques (`.spc` et partition), pilote désassemblé |
| `palettes.json` | les 400 palettes |

## `combattant.json`

- `images` : `numero`, `fichier`, `taille`, `ancre`, `ombre`, `ressource`, et `rectangles` sous la forme
  `[rôle, gauche, haut, droite, bas]`, personnage tourné vers la droite, Y vers le bas.
- `palettes.par_decor` : palette du joueur 1 pour chaque décor ; la suivante sert au joueur 2 si les couleurs sont
  identiques.
- `animations` : une liste de commandes pour chacun des 256 états.

| `type` | Champs | Effet |
|---|---|---|
| `image` | `duree` (trames), `image` | seule commande qui dure ; `null` garde l'image précédente |
| `attente` | `signal`, `image` | montre l'image jusqu'à un signal donné par le code du coup |
| `decalage` | `x`, `y` | déplace le dessin, pas les rectangles |
| `retournement` | `valeur` | `$40` horizontal, `$80` vertical |
| `objet` | `genre`, `suite`, `image`, `x`, `y`, `vitesse`, `octets` | crée un projectile ou un effet |
| `rayon` | `genre`, `x`, `y`, `a`, `b` | prépare un rayon |
| `son`, `voix` | `numero` | joue un effet sonore ou une voix |
| `images_adversaire` | `par_adversaire` | projection : pour chaque victime possible, son image à chaque commande `image` du script ; `null` la laisse inchangée |
| `drapeaux` | `valeur` | recopié dans le champ `$96` du combattant |
| `fin` | `boucle` | recommence, ou garde la dernière image |

`ordre` est le rang d'un son ou d'un objet : il ne se déclenche qu'une fois par passage. La visionneuse montre une `attente`
pendant 12 trames, faute de connaître le signal, et ne simule ni déplacement ni objets.

## Aperçu HD

`assets/classic/apercu_hd.html` montre vos ressources extraites dans une scène de 398 × 224 pixels d'origine, affichée en
×4 : rendu Classic (256 × 224) à gauche du curseur, HD à droite. C'est un banc d'essai pour les dessins, pas le moteur du jeu.

Pour essayer un dessin HD, déposez-le sous le nom de l'image d'origine, personnage tourné vers la droite :

```
assets/hd/combattants/<nom>/images/NNN.png
assets/hd/combattants/<nom>/ancres.json      facultatif : {"NNN.png": [x, y]}, en pixels du dessin HD
```

Puis lancez `PYTHONPATH=tools python3 -m animation_editor` et rechargez la page. Sans ancre indiquée, le dessin doit
mesurer exactement 4 fois l'original ; sinon la commande l'écarte, dit pourquoi et rend le code 1. Les rectangles restent
ceux du jeu. Git ignore `assets/hd/`.

Choix propres à l'aperçu, non relevés dans le jeu : échelle ×4, largeur 398, défilement du plan 2 à la moitié du plan 1, forme,
couleurs et point de départ des rayons, lumière et particules. Absents : décors 6 à 8 (sol en mode 7), objets, sons, et
palette de rechange du joueur 2.
