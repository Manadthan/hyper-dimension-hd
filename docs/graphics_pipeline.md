# Pipeline graphique

Non commencé (phases 3 et 6). Points de départ relevés dans le code :

- La NMI transfère 544 octets vers l'OAM depuis `$33C0` : la liste des sprites est préparée en I-RAM.
- `$00:A21C` lance les transferts demandés par les bits de `$8A` : palette (bits 7 et 6), puis des blocs vers la VRAM (bits 0 à 4).
- Quand la banque source de ces blocs est une constante, c'est la WRAM (`$7E` ou `$7F`) dans 13 sites sur 15. Les graphismes
  semblent donc préparés en RAM avant l'envoi (hypothèse) ; leur format en ROM reste à identifier.

Les ressources HD ne seront conçues qu'une fois connus le format des animations, les points d'ancrage et les hitboxes.
