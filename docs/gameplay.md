# Mécaniques de jeu

Seuls figurent ici des faits lus dans le code de la ROM japonaise.

## Machine à états des combattants

Chaque combattant a une structure en I-RAM : `$3100` pour le premier, `$3200` pour le second. À chaque mise à jour,
`$0F:8004` lit deux octets et saute vers la routine correspondante :

| Décalage | Rôle |
|---|---|
| `$00` | Identifiant du personnage, index dans une table de 10 entrées (`$0F:8061`) |
| `$40` | Numéro d'état, de 0 à 255 |

La table `$0F:8075` contient 10 × 256 pointeurs longs, vers 431 routines distinctes dans les banques `$0F`, `$10` et `$20` :

- 767 entrées mènent à une routine vide (`$0F:9E75`) ; chaque personnage utilise donc de 172 à 195 états ;
- 54 routines sont communes aux 10 personnages ; 26 à 43 sont propres à chacun.

Le jeu prévoit donc 10 emplacements de personnages. Le lien entre identifiant et personnage n'est pas établi.

`$0F:8004` décrémente aussi, s'ils ne sont pas nuls, l'octet `$32` et le mot `$35` de la structure : ce sont des
compteurs de durée, dont le rôle est inconnu.

## À établir

Déplacements, gravité, hitboxes, dégâts, énergie, IA, modes de jeu et leurs noms. Le mode 0 parcourt une grille de
7 × 16 entrées (`$00:D2A6`) avec un curseur en `$0685` ; hypothèse : un menu de test absent du jeu normal.
