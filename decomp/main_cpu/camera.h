/* Défilement du décor, propre à chaque famille de décors (G_STAGE). */
#ifndef HD_CAMERA_H
#define HD_CAMERA_H

#include "machine.h"

void rotation_set(hd_machine *m, uint8_t angle, bool carry);
void background_scroll(hd_machine *m, int amount, uint16_t unbounded);
void background_loop(hd_machine *m);
void camera_publish(hd_machine *m, uint16_t amount);

#endif
