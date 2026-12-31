# Rétro-ingénierie : méthode et résultats

## Méthode

Le traceur part des vecteurs et suit le code comme le ferait le processeur, en propageant les constantes et les
drapeaux E/M/X, dont dépend la taille des instructions. Il ne balaie pas la ROM à l'aveugle. Le SA-1 n'a pas de
vecteurs en ROM : son point d'entrée est trouvé en relevant ce que le S-CPU écrit dans `$2203-$2208`.

Chaque instruction porte un niveau de confiance :

| Niveau | Signification |
|---|---|
| tracé | Atteinte depuis un vecteur par des branchements entièrement résolus |
| déduit | Passe par un pointeur en RAM aux écritures connues, une table à fin démontrée ou une annotation justifiée |
| hypothèse | Repose sur une supposition ; aucune instruction du jeu n'est à ce niveau |

La fin d'une table est « démontrée » si la lecture s'arrête exactement sur du code : une cible de la table, ou du code
déjà atteint. Les autres cas exigent une annotation dans `decomp/annotations.json`, avec sa justification.

## Contrôles

1. **Correspondance binaire** : les 57 923 instructions, réassemblées par asar, redonnent les octets de la ROM.
2. **Table d'opcodes** : vérifiée par deux assembleurs indépendants, pour les 256 opcodes et les 4 états M/X.
3. **Vérité terrain** : sur 4 programmes SA-1 libres, toutes les routines prouvées correspondent à des étiquettes du source.
4. **Cohérence** : un seul conflit de largeur et 7 instructions chevauchantes sur l'ensemble du jeu.

Le premier contrôle prouve que le désassemblage est exact, pas que la fonction est comprise.

## Résultats

### Démarrage

`$00:FF11` quitte le mode émulation, `$00:91F3` configure le Super MMC et les protections, écrit les vecteurs du SA-1
(RESET `$8040`, IRQ `$94D0`), puis libère le SA-1 en `$00:929C`. Le jeu démarre dans le mode 5 (`$02:8D98`).

### Dialogue entre les processeurs

Le SA-1 est un exécuteur de commandes. Sa boucle (`$00:8083`) lit un numéro dans `$3020`, saute par une table de
16 entrées (`$00:809A`), puis remet `$3020` à 0. Le S-CPU dispose de quatre routines :

| Routine | Comportement |
|---|---|
| `$00:8000` | attend `$3020 = 0` |
| `$00:800C` | attend, envoie la commande Y, attend la fin |
| `$00:802B` | attend, envoie, n'attend pas la fin |
| `$00:8038` | envoie sans aucune attente |

Commandes envoyées avec une valeur constante dans le code suivi : 2, 3, 4, 5, 10, 13, 14, 15. Le rôle de chacune reste
à établir. Le SA-1 utilise son unité arithmétique (`$2250-$2254`, `$2306-$2307`). Aucun accès direct à son DMA au-delà
de l'initialisation, ni à son lecteur de bits, n'a été relevé.

### Structure du jeu

- **Modes** : `$00:9315` (15 pointeurs longs, indexés par `$32`) donne le code principal, `$00:944E` la routine NMI.
  Les entrées 2 et 3 sont nulles dans les deux tables.
- **Sous-étapes** : `$00:953C` est un `switch` dont la table suit l'appel ; 22 sites, le plus souvent sur `$1A04`.
- **États des combattants** : `$0F:8004` et la table `$0F:8075`, décrits dans [gameplay.md](gameplay.md).
- **Objets et effets** : `$2A:AE91`, 512 pointeurs indexés par l'octet `$54` de l'objet ; la seconde moitié sert si
  `$0552` est non nul.

## Points ouverts

- **Points non résolus** : 7, listés dans `reports/unresolved.json`. Quatre sont des `RTL` dont la pile est inconnue
  dans certains contextes ; `$00:9551` est attendu (c'est le `switch`). Deux concernent `$02:A7C5`, atteinte avec A en 16 bits par
  un chemin que le traceur ne sait pas exclure. Le dernier est le vecteur COP, qui mène à `$43:F810`, hors de la ROM.
- **Anomalie possible du jeu original (hypothèse)** : `$20:A6F2` a la forme d'une routine écrite pour A en 8 bits, mais son
  seul appelant connu (`$20:A677`) l'appelle en 16 bits. À confirmer par une trace d'exécution.
- **Code non atteint** : 87 motifs ressemblant à un `JSL` vers une routine connue subsistent hors du code suivi (dont 40
  dans la banque `$5F`). La plupart sont probablement des données ; à trier.
- **80 % de la ROM** n'est pas encore identifié : graphismes, palettes, animations, sons (phase 3).
- Aucune trace d'exécution n'a encore été faite : tout ce document repose sur l'analyse statique.

## Prochaines analyses

1. Traces dans Mesen (code exécuté, accès mémoire) pour confronter la couverture statique à l'exécution réelle.
2. Rôle des 16 commandes du SA-1 et carte des 66 cases d'I-RAM communes.
3. Structure d'un combattant (`$3100`) : position, vitesse, énergie, état.
4. Chargement des graphismes et du son : partir des transferts DMA et des accès à `$2140-$2143` (`$00:D860` et suivants).
