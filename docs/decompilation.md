# Décompilation : état des fonctions

**La décompilation n'est pas terminée.** 141 routines sont écrites en C et vérifiées ; elles représentent 7 541 des
57 923 instructions du jeu, soit 13 %. Comme ce sont les plus utilisées, elles remplacent 90 % des instructions exécutées
pendant nos combats de contrôle. Les noms sont des noms de travail, pas des symboles d'origine.

| Partie du jeu | État |
|---|---|
| Boucle du combat, commandes, historique, manipulations | reconstruit, sauf l'ordinateur |
| Déplacements, vol, saut, garde, caméra | reconstruit, sauf la publication des plans du décor (`$00:BF6D`) |
| Collisions (commande 10 du SA-1), dégâts, réactions | reconstruit, sauf les suites d'un objet touché (`$2A:8E31`) |
| Lecture des animations, sprites du combat, tuiles, barres de ki | reconstruit |
| Files de musique, d'effets et de voix | reconstruit ; l'envoi au SPC700 ne l'est pas |
| États des combattants | 5 routines sur 431 : immobile, marche, accroupi, se relève, saut |
| Objets et effets | boucle seulement ; aucune des routines propres à chaque genre |
| Ordinateur (207 routines) | rien |
| Étapes du combat | 1 sur 32 : le combat lui-même. Chargements, présentation, changements de décor restent à faire |
| Menus, histoire, sélection, crédits, chargement des décors, pilote SPC700 | rien |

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
ni durée. Elle exécute la ROM fournie et sert à quatre contrôles :

| Contrôle | Ce qui est comparé | Résultat |
|---|---|---|
| Console et Mesen | mémoire après chaque trame, 4 combats joués dans Mesen 2 | 5 653 trames identiques |
| Appels réels | chaque appel d'une routine, original puis C, depuis le même état | 7 846 338 appels, 0 écart |
| Variantes | mêmes états avec quelques octets lus modifiés au hasard | 1 488 969 variantes, 0 écart |
| Remplacement | combats entiers joués avec le C à la place de l'original | 64 653 trames identiques |

Les 34 combats font jouer les 10 personnages, au sol et en vol, par des manettes tirées au hasard ou par l'ordinateur ; dix
commencent avec 25 de ki pour aller jusqu'au KO. Ces contrôles exécutent 7 345 des 7 541 instructions d'origine
concernées ; le détail par routine est dans `reports/decompilation.md`, écrit à chaque passage.

Le contrôle voit les erreurs : sur 22 fautes glissées au hasard dans le C (essai ponctuel, avant l'ajout des 28 dernières
routines), 19 ont été signalées ; les 3 autres ne changeaient rien au calcul.

### Ce que ces contrôles ne prouvent pas

- Une branche jamais exécutée n'est vérifiée que par la lecture : 196 instructions sur 7 541.
- `music_play`, `fighter_hover_slow`, `sa1_command_07_lzss`, `sa1_command_11_rle`, `sa1_sprite_composite_top` et
  `object_effect_slot` n'ont jamais été appelées dans ces combats : seulement comparées sur des entrées fabriquées.
- Une variante impossible dans le jeu est écartée (image inexistante, par exemple). Ces conditions sont écrites dans
  `routines.c`, fonctions `domain_…` ; une condition trop large cacherait un écart.
- Les durées ne sont pas reproduites. Le jeu réel prend parfois du retard sur une trame ; la console jamais.
- La graine du hasard, `$62`, dépend de ces durées (voir [gameplay.md](gameplay.md#hasard)) : elle est imposée à chaque
  trame, comme les manettes.
- Aucun registre du matériel n'est interprété : l'image et le son ne sont pas comparés ici.

### Trous

Le C appelle encore l'original par `hardware->original`, que seule la console de contrôle fournit : **ce code ne peut donc
pas encore tourner sans la ROM exécutée**. Chaque appel porte « PAS ENCORE RECONSTRUIT ». Adresses fixes :

| Adresse | Rôle |
|---|---|
| `$2A:AA26` | décision de l'ordinateur |
| `$2A:8E31` | suites d'un projectile qui touche (SA-1) |
| `$0D:E158` | passage au décor suivant après un coup fort |
| `$00:BF6D`, `$00:C15F` | position des plans et animation du décor |
| `$00:DA04`, `$00:DA1D`, `$00:DDA2`, `$00:DF40` | envoi des voix, remise à zéro et arrêt du son |

Trois autres passent par une table : l'état d'un combattant (`$0F:8061`), le genre d'un objet (`$0F:B467`), l'étape du
combat (`$0E:8387`).

## Particularités de l'original, conservées

Vérifiées par la comparaison ; les corriger changerait le jeu.

- **Le joueur 2 a un avantage.** Après un coup du joueur 1, le SA-1 ne regarde plus ses projectiles pour cette trame ; après un
  coup du joueur 2, un saut différent fait que les siens sont regardés aussi (`$2A:811E`).
- **Double appui.** `$0D:FE5D` remonte l'historique sans fixer `$1C`, qui dit à qui il est. Pour le joueur 2, la recherche
  peut passer dans celui du joueur 1.
- **Bruit de coup unique.** `$0D:D189` calcule une place dans une table de bruits, puis lit toujours la première case.
- **Riposte pendant l'arrêt sur image.** `$0D:DDC8` cherche des boutons avec un masque dont l'octet haut (`$03`) vient d'une
  routine précédente. S'il trouve, il rend X modifié ; ses appelants le rechargent.
- **État `$D3` du personnage 5.** `$20:E56F` prend Y pour l'adresse de l'adversaire sans l'avoir fixé. Y contient la
  position de lecture de l'animation : le code peut modifier deux octets de la page directe. Vu par une variante
  seulement ; nous n'avons pas observé cet état en jeu.
- **Corps qui se repoussent.** Un saut manque dans `$2A:8A66` : dans un des deux sens, le cas 1 continue
  dans le cas 2.
- **Plus de place d'objet.** Quand deux projectiles se heurtent (`$2A:8C4A`), l'étincelle est écrite après la dernière place,
  en `$33B0`, si les cinq places du joueur 2 sont prises.

## Fonctions reconstruites

Table écrite par `PYTHONPATH=tools python3 -m verification.decomp table`, à partir du registre et des commentaires du C.

<!-- registre -->
| Adresse | Processeur | Fonction | Fichier |
|---|---|---|---|
| `$00:DE31` | S-CPU | `sound_effect_queue` | `decomp/audio/sound.c` |
| `$00:DE5A` | S-CPU | `music_play` | `decomp/audio/sound.c` |
| `$00:DE6F` | S-CPU | `music_queue` | `decomp/audio/sound.c` |
| `$00:DE9F` | S-CPU | `voice_play` | `decomp/audio/sound.c` |
| `$0D:D82E` | S-CPU | `fighter_sound` | `decomp/audio/sound.c` |
| `$00:995B` | S-CPU | `multiply_8x16` | `decomp/data/entries.c` |
| `$00:B265` | S-CPU | `resource_entry` | `decomp/data/entries.c` |
| `$00:B2AB` | S-CPU | `resource_load` | `decomp/data/entries.c` |
| `$00:B2D6` | S-CPU | `palette_entry` | `decomp/data/entries.c` |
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
| `$01:8369` | S-CPU | `fighter_graphics_update` | `decomp/graphics/graphics.c` |
| `$01:8382` | S-CPU | `fighter_graphics_load` | `decomp/graphics/graphics.c` |
| `$01:8418` | S-CPU | `fighter_extra_restore` | `decomp/graphics/graphics.c` |
| `$01:84B3` | S-CPU | `fighter_extra_graphics_load` | `decomp/graphics/graphics.c` |
| `$01:84EF` | S-CPU | `fighter_extra_palette_load` | `decomp/graphics/graphics.c` |
| `$0D:E041` | S-CPU | `fighter_palette_flash` | `decomp/graphics/graphics.c` |
| `$00:C57D` | S-CPU | `hud_ki_update` | `decomp/graphics/hud.c` |
| `$00:C5CE` | S-CPU | `hud_ki_colors` | `decomp/graphics/hud.c` |
| `$00:C5FC` | S-CPU | `hud_ki_number` | `decomp/graphics/hud.c` |
| `$00:C62D` | S-CPU | `hud_ki_bar` | `decomp/graphics/hud.c` |
| `$00:C6DE` | S-CPU | `hud_ki_color` | `decomp/graphics/hud.c` |
| `$00:C71C` | S-CPU | `hud_recharge_update` | `decomp/graphics/hud.c` |
| `$00:C731` | S-CPU | `hud_recharge_number` | `decomp/graphics/hud.c` |
| `$01:8597` | S-CPU | `fighter_animate` | `decomp/main_cpu/animation.c` |
| `$01:85FD` | S-CPU | `animation_step` | `decomp/main_cpu/animation.c` |
| `$00:A002` | S-CPU | `rotation_set` | `decomp/main_cpu/camera.c` |
| `$00:BC8C` | S-CPU | `background_scroll_unbounded` | `decomp/main_cpu/camera.c` |
| `$00:BC94` | S-CPU | `background_scroll` | `decomp/main_cpu/camera.c` |
| `$00:BEF1` | S-CPU | `background_loop` | `decomp/main_cpu/camera.c` |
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
| `$0D:C4E5` | S-CPU | `fight_quit_check` | `decomp/main_cpu/fight.c` |
| `$0D:CEC5` | S-CPU | `fight_end_check` | `decomp/main_cpu/fight.c` |
| `$0E:821C` | S-CPU | `fight_frame` | `decomp/main_cpu/fight.c` |
| `$0E:836B` | S-CPU | `fight_step_dispatch` | `decomp/main_cpu/fight.c` |
| `$0E:85E6` | S-CPU | `fight_step_play` | `decomp/main_cpu/fight.c` |
| `$0F:B445` | S-CPU | `objects_update` | `decomp/main_cpu/fight.c` |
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
| `$0D:C4C1` | S-CPU | `fighter_speed` | `decomp/main_cpu/walk.c` |
| `$0D:F9BD` | S-CPU | `fighter_try_walk` | `decomp/main_cpu/walk.c` |
| `$0D:FD7A` | S-CPU | `fighter_try_guard` | `decomp/main_cpu/walk.c` |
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
| `$00:80C4` | SA-1 | `sa1_command_02_hide_sprites` | `decomp/sa1_cpu/sprites.c` |
| `$00:80E8` | SA-1 | `sa1_command_03_draw_fight` | `decomp/sa1_cpu/sprites.c` |
| `$00:8157` | SA-1 | `sa1_fighter_draw` | `decomp/sa1_cpu/sprites.c` |
| `$00:8212` | SA-1 | `sa1_fighter_shadow` | `decomp/sa1_cpu/sprites.c` |
| `$00:843F` | SA-1 | `sa1_object_draw` | `decomp/sa1_cpu/sprites.c` |
| `$00:84C2` | SA-1 | `sa1_sprite_composite` | `decomp/sa1_cpu/sprites.c` |
| `$00:8F02` | SA-1 | `sa1_sprite_composite_top` | `decomp/sa1_cpu/sprites.c` |
<!-- fin -->
