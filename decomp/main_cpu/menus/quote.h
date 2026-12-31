/* Réplique du vainqueur : son portrait et un texte, puis, en versus, le compte des combats. */
#ifndef HD_QUOTE_H
#define HD_QUOTE_H

#include "machine.h"

enum { /* combats de la session, un mot chacun, jusqu'à 99 */
    Q_WINS_1 = 0x1B03, Q_WINS_2 = 0x1B05, Q_LOSSES_1 = 0x1B07, Q_LOSSES_2 = 0x1B09, Q_DRAWS_1 = 0x1B0B, Q_DRAWS_2 = 0x1B0D
};

/* Écran partagé avec le vainqueur du tournoi. */
void quote_screen_setup(hd_machine *m, bool stop_hdma);
void quote_text_setup(hd_machine *m);
void quote_portrait_draw(hd_machine *m);       /* celui du premier concurrent */
void quote_step(hd_machine *m);
void results_draw(hd_machine *m);

#endif
