#include "startup.h"

/* $00:8040 — SA-1. Départ, puis attente des commandes que le S-CPU écrit en $3020. L'original fixe aussi les protections de la
 * I-RAM et de la BW-RAM ($222A, $2225, $2227), arrête la DMA et le minuteur, et autorise l'interruption que le S-CPU pourrait lui
 * envoyer ($220A) : aucun de ces réglages n'agit sur les commandes. */
void sa1_reset(hd_machine *m)
{
    hd_w16(m, 0x3040, 0x94F3);                     /* routine de l'interruption, qui ne fait rien */
    hd_w16(m, 0x3020, 0);
    hd_w16(m, 0x3022, 0);
}
