/* Demandes de sons au processeur sonore, côté S-CPU. */
#ifndef HD_SOUND_H
#define HD_SOUND_H

#include "machine.h"

void sound_effect_queue(hd_machine *m, uint8_t sound);
void music_queue(hd_machine *m, uint8_t command);
void music_play(hd_machine *m, uint8_t music);
void voice_start(hd_machine *m, uint8_t voice);
void voice_play(hd_machine *m, uint16_t fighter, uint8_t voice);
void fighter_sound(hd_machine *m, uint16_t fighter, uint8_t sound);

#endif
