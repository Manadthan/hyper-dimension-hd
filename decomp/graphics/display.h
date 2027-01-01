/* Affichage : registres, envois vers la mémoire vidéo, fenêtres et fondus. */
#ifndef HD_DISPLAY_H
#define HD_DISPLAY_H

#include "machine.h"
#include "sprites.h"

void wait_vblank(hd_machine *m);
void nmi_enable(hd_machine *m);
void nmi_disable(hd_machine *m);
void display_set(hd_machine *m, uint16_t copy, uint8_t value); /* `copy` : P_BGMODE, P_TM, etc. */
void display_off(hd_machine *m);
void display_reset(hd_machine *m);
void scroll_send(hd_machine *m);
void scroll_reset(hd_machine *m);
void palettes_clear(hd_machine *m);
void sprites_finish(hd_machine *m);
void sprite_draw(hd_machine *m, const hd_sprite *sprite);
void sprite_draw_top(hd_machine *m, const hd_sprite *sprite);
void display_registers_send(hd_machine *m);
void display_color_send(hd_machine *m, uint8_t color); /* couleur fixe, un appel par composante */
void hdma_set_from(hd_machine *m, unsigned channel, uint16_t mode_and_register, uint32_t table, uint8_t data_bank);
void hdma_set(hd_machine *m, unsigned channel, uint16_t mode_and_register, uint32_t table);

void vram_queue_flush(hd_machine *m);
void vram_upload_7e8000(hd_machine *m, uint16_t to);
void upload_buffer_send(hd_machine *m);
void map_upload(hd_machine *m, uint16_t to, uint16_t size);
void map_upload_from(hd_machine *m, uint32_t map, uint16_t to, uint16_t size);
typedef enum { FIRST_MAP = 0xA1, SECOND_MAP = 0xA8 } transfer_slot;
void transfer_ask(hd_machine *m, transfer_slot slot, uint32_t from, uint16_t to, uint16_t size);

enum { WINDOW_TOP = 0x7E282C, WINDOW_BOTTOM = 0x7E28ED, WINDOW_HALF = 0xC0 }; /* bords par ligne, en deux moitiés */
void windows_open_left(hd_machine *m);
void windows_open_right(hd_machine *m);

typedef struct {
    uint16_t from, to;         /* octets de la palette */
    uint8_t target;            /* luminosité visée, de 0 à 16 */
    uint8_t down;              /* non nul : on assombrit */
    uint8_t step;
} palette_fade;
void palette_save(hd_machine *m, uint16_t from, uint16_t to, uint8_t level);
void palette_restore(hd_machine *m, uint16_t from, uint16_t to);
bool palette_fade_step(hd_machine *m, const palette_fade *fade);

#endif
