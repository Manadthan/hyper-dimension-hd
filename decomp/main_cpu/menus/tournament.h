/* Tournoi : inscription de huit concurrents, puis tableau des sept combats. */
#ifndef HD_TOURNAMENT_H
#define HD_TOURNAMENT_H

#include "machine.h"

enum { ENTRANTS = 8, MATCHES = 7 };
enum {
    T_CURRENT = 0x1AA3,        /* concurrent qui s'inscrit ; huit une fois tous inscrits */
    T_ENTRANT = 0x1AA5,        /* un mot par concurrent : place du personnage à l'écran de sélection ; bit 15 : ordinateur */
    T_COMPUTER = 0x8000,
    T_MATCH = 0x1AB5,          /* combats joués */
    T_BRACKET = 0x1AB7,        /* quinze octets : les huit concurrents, puis le vainqueur de chaque combat */
    T_WINNERS = 0x1ABF,
    T_COUNT = 0x1A89,          /* inscription : trames avant le concurrent suivant ; tableau : crans du trait */
    T_ROULETTE = 0x1A9F,
    T_ROULETTE_TIME = 0x1AE3,
    T_CURSOR_AGE = 0x1AE5,
    T_LINE_TIME = 0x1ADF,
    T_BLINK_TIME = 0x1AE7,
    T_BLINK = 0x1AE9,
    T_LINE = 0x1AEB,           /* crans du trait qui avance vers le combat suivant, et leur nombre */
    T_LINE_END = 0x1AED,
    T_AUTO_TIME = 0x1AF1,      /* inscriptions faites toutes seules */
    T_AUTO = 0x1AF3,
    T_WINNER = 0x1AF5,         /* combat entre deux ordinateurs : 0 ou 1 */
    T_SWAPPED = 0x1AF7         /* le premier du combat joue avec la manette 2 */
};

/* Portrait et nom d'un concurrent, à gauche ; `at` : place dans la carte. Servent aussi au vainqueur d'un combat. */
enum { FRAME_LEFT = 0x20C4, FRAME_RIGHT = 0x20EA };     /* cadres décodés en $7F */
void entrant_frame_draw(hd_machine *m, uint16_t frame, uint16_t at);
void entrant_name_draw(hd_machine *m, uint16_t at);
void entrant_tiles_send(hd_machine *m);
void entrant_palette_load(hd_machine *m);
void portraits_load(hd_machine *m);

void entrants_map_send(hd_machine *m);
void entrant_face_draw(hd_machine *m, unsigned entrant);
void entrant_step(hd_machine *m);
void entrant_cursor_draw(hd_machine *m);
void entrant_label_draw(hd_machine *m, unsigned entrant, bool is_computer);
void entrants_labels_draw(hd_machine *m);
void match_prepare(hd_machine *m);
void match_text_draw(hd_machine *m);
void number_place(hd_machine *m, uint16_t at, unsigned number, bool is_computer);

typedef struct { uint16_t tile, cell; } line_point;
line_point match_line_at(const hd_machine *m, unsigned match, uint16_t at);  /* `match` : de 1 à 7 ; `at` : crans */
void match_line_draw(hd_machine *m, unsigned match);                         /* `match` : de 1 à 6 */
void match_lines_draw(hd_machine *m);
void match_line_step(hd_machine *m);
void match_wait(hd_machine *m);
void match_decide(hd_machine *m);
int match_start(hd_machine *m);

#endif
