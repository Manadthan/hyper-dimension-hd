# Carte mémoire

La carte complète de la ROM est générée localement dans `reports/memory_map.md`. Ce document décrit le matériel et
ce qui a été établi à la main.

## Cartouche

Lu dans l'en-tête et recoupé avec le comportement du code :

- 24 Mbit (3 145 728 octets), en-tête interne à l'offset `0x7FB0`, mode `$23` (SA-1).
- Puces `$34` : ROM, SA-1 et 8 Kio de RAM **sans pile**. La cartouche ne peut donc rien conserver à l'arrêt :
  les sauvegardes du futur portage seront un ajout, pas une reconstruction.
- Le S-CPU écrit `$80 $81 $82 $83` dans `$2220-$2223` : le mapping obtenu est identique à celui de la mise sous
  tension, et linéaire. Il n'y a pas de changement de banque ROM en cours de jeu dans le code suivi.
- Les 8 Mbit manquants au-delà de 24 Mbit (`$F0-$FF`) sont un miroir de `$E0-$EF`.

## Espace d'adressage

| Adresses | Banques | S-CPU | SA-1 |
|---|---|---|---|
| `$0000-$07FF` | `$00-3F`, `$80-BF` | WRAM | I-RAM |
| `$0800-$1FFF` | idem | WRAM | rien |
| `$2100-$21FF`, `$4000-$43FF` | idem | registres PPU, APU, CPU, DMA | rien |
| `$2200-$23FF` | idem | registres SA-1 | registres SA-1 |
| `$3000-$37FF` | idem | I-RAM | I-RAM |
| `$6000-$7FFF` | idem | fenêtre BW-RAM (`$2224`) | fenêtre BW-RAM (`$2225`) |
| `$8000-$FFFF` | idem | ROM | ROM |
| `$0000-$FFFF` | `$40-4F` | BW-RAM | BW-RAM |
| `$0000-$FFFF` | `$60-6F` | rien | BW-RAM en mode bitmap |
| `$0000-$FFFF` | `$7E-7F` | WRAM | rien |
| `$0000-$FFFF` | `$C0-FF` | ROM linéaire | ROM linéaire |

Sources recoupées : ares (`sfc/coprocessor/sa1`), snes9x (`Map_SA1LoROMMap`), asar (`sa1rom`) et
[wiki.superfamicom.org](https://wiki.superfamicom.org/sa-1-registers). Désaccord relevé : pour les protections d'I-RAM
(`$2229`, `$222A`), ares autorise l'écriture quand le bit vaut 1, le wiki dit l'inverse. Le jeu écrit `$FF` dans les
deux puis utilise l'I-RAM depuis les deux CPU, ce qui appuie l'interprétation d'ares.

## Zones de RAM identifiées

| Adresse | Rôle | Preuve |
|---|---|---|
| `$3020` (I-RAM) | Boîte aux lettres S-CPU → SA-1 | `$00:8000`, `$00:800C`, `$00:802B`, `$00:8083` |
| `$3100`, `$3200` (I-RAM) | Structures des deux combattants | `$02:A7CB`, `$02:A7DD` |
| `$32` (WRAM) | Mode de jeu courant | `$00:92F5` |
| `$36` (WRAM) | Mode utilisé par la NMI | `$00:9430` |
| `$1A04` (WRAM) | Sous-étape du mode, sélecteur de la plupart des tables en ligne | appels à `$00:953C` |
| `$1A55` (WRAM), `$3040` (I-RAM) | Pointeurs des routines d'IRQ du S-CPU et du SA-1 | `$00:94C2`, `$00:94E5` |
