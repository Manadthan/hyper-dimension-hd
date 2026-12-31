/* Sons, côté S-CPU : demandes mises en file, puis dialogue avec le processeur sonore par ses quatre ports. */
#ifndef HD_SOUND_H
#define HD_SOUND_H

#include "machine.h"

void sound_effect_queue(hd_machine *m, uint8_t sound);
void music_queue(hd_machine *m, uint8_t command);
void music_play(hd_machine *m, uint8_t music);
void music_fade(hd_machine *m);
void voice_start(hd_machine *m, uint8_t voice);
void voice_play(hd_machine *m, uint16_t fighter, uint8_t voice);
void fighter_sound(hd_machine *m, uint16_t fighter, uint8_t sound);

void sound_queues_clear(hd_machine *m);
void sound_reset(hd_machine *m);
void sound_effect_send(hd_machine *m, uint8_t sound);
void sound_command_send(hd_machine *m, uint8_t command);
void sound_command_wait(hd_machine *m, uint8_t command);
void sound_queue_flush(hd_machine *m);
void sound_restart(hd_machine *m);

void sound_upload(hd_machine *m, uint32_t source);
void sound_upload_at(hd_machine *m, uint32_t source, uint16_t to);
void sound_bank_load(hd_machine *m, uint8_t number);
void music_load(hd_machine *m, uint8_t music);
void music_samples_load(hd_machine *m, uint8_t music);
void fighter_sounds_load(hd_machine *m, uint16_t fighter);

void voice_stop(hd_machine *m);
void voice_refill(hd_machine *m);
void voice_step(hd_machine *m);
void voice_send(hd_machine *m);

#endif
