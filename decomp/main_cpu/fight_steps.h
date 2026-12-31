/* Étapes d'un combat, numéro en G_FIGHT_STEP : chargement du décor, présentation, combat, changements de décor, éclairs. */
#ifndef HD_FIGHT_STEPS_H
#define HD_FIGHT_STEPS_H

#include "machine.h"

void fight_step_run(hd_machine *m);

void step_stage_open(hd_machine *m);        /* 6, 13 */
void step_stage_send(hd_machine *m);        /* 7, 14 */
void step_first_open(hd_machine *m);        /* 0 */
void step_first_send(hd_machine *m);        /* 1 */
void step_blackout(hd_machine *m);          /* 2 */
void step_reveal(hd_machine *m);            /* 3 */
void step_play(hd_machine *m);              /* 4 */
void step_side_leave(hd_machine *m);        /* 5 */
void step_side_fly(hd_machine *m);          /* 8 */
void step_curtain_close(hd_machine *m);     /* 9 */
void step_curtain_open(hd_machine *m);      /* 10 */
void step_side_arrive(hd_machine *m);       /* 11 */
void step_height_leave(hd_machine *m);      /* 12 */
void step_height_arrive(hd_machine *m);     /* 15 */
void step_height_end(hd_machine *m);        /* 16 */
void step_dim_start(hd_machine *m);         /* 17 */
void step_dim(hd_machine *m);               /* 18 */
void step_dim_hold(hd_machine *m);          /* 19 */
void step_brighten(hd_machine *m);          /* 20 */
void step_return(hd_machine *m);            /* 21 */
void step_flash(hd_machine *m);             /* 22 */
void step_flash_end(hd_machine *m);         /* 23 */
void step_beams_reset(hd_machine *m);       /* 24 */
void step_scene_dim_start(hd_machine *m);   /* 28 */
void step_scene_dim(hd_machine *m);         /* 29 */
void step_scene_hold(hd_machine *m);        /* 30 */
void step_scene_brighten(hd_machine *m);    /* 31 */
void step_scene_return(hd_machine *m);      /* 32 */
void step_scene_flash(hd_machine *m);       /* 33 */
void step_scene_restore(hd_machine *m);     /* 34 */
void step_scene_white(hd_machine *m);       /* 35 */
void step_scene_white_save(hd_machine *m);  /* 36 */

#endif
