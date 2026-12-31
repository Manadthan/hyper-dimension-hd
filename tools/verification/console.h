/* Console minimale : les deux processeurs interprétés, leurs mémoires et le matériel que le jeu interroge.
 *
 * Ce n'est pas un émulateur : pas de durées, pas d'image ni de son. Une commande du SA-1 s'exécute en entier dès qu'elle est
 * envoyée, et une interruption d'affichage n'en coupe jamais une autre. Le processeur sonore est réduit à ses accusés de
 * réception. tests/regression/test_decomp.py compare cette console à Mesen, image par image.
 */
#ifndef HD_CONSOLE_H
#define HD_CONSOLE_H

#include "cpu65816.h"
#include "machine.h"
#include "sa1_bus.h"

#include <stdbool.h>

enum { CPU_MAIN, CPU_SA1 };

typedef struct {
    uint8_t vram[0x10000], cgram[0x200], oam[0x220];
    uint16_t vram_address, cgram_address, oam_address;
} hd_video;

typedef struct hd_console hd_console;
struct hd_console {
    hd_machine m;                /* premier membre : un hd_machine de la console désigne aussi la console */
    hd_regs cpu[2];
    uint16_t lowest[2];          /* plus petite valeur de S atteinte : en dessous, la pile n'a pas servi */
    uint16_t pads[2];            /* au format de $4218 et $421A */

    uint8_t factor, vram_mode;   /* $4202, $2115 */
    uint16_t dividend, quotient, product;
    uint32_t wram_address;
    uint8_t dma[0x80];
    uint16_t sa1_start;          /* $2203 */
    uint8_t sa1_control;         /* $2200 */
    uint8_t sa1_math;            /* $2250 */
    uint16_t sa1_factor, sa1_operand;
    uint64_t sa1_result;
    uint8_t apu[4];
    bool apu_ready, apu_loading, vblank, nmi_enabled, sa1_request;
    uint16_t apu_answers;        /* non nul : après autant d'octets par le port 0, le processeur sonore ne répond plus */
    bool apu_silent;
    bool high_wram;              /* une écriture a eu lieu au-delà des 8 premiers Kio de WRAM */

    uint64_t written;            /* empreinte de la suite des écritures dans les registres, hors calcul */
    uint64_t steps, limit;       /* instructions exécutées ; au-delà de limit, arrêt sur erreur */
    const char *error;
    uint32_t error_pc;
    hd_video *video;             /* NULL : écritures vers la vidéo ignorées */

    /* Appelée avant la première instruction d'une routine atteinte par un appel ou un saut (return_op vaut 0), et après
     * chaque retour. */
    void (*hook)(hd_console *c, int id, int return_op);
    void (*on_read)(hd_console *c, hd_mem_kind kind, uint32_t offset);
    void (*on_write)(hd_console *c, hd_mem_kind kind, uint32_t offset);
    uint8_t *executed[2];        /* un bit par octet de ROM, ou NULL */
};

void console_init(hd_console *c, const uint8_t *rom, uint32_t rom_size, hd_video *video);

/* Mise sous tension : $00:91F3. */
void console_reset(hd_console *c);

/* Place les processeurs dans l'attente du mode en cours, pour reprendre depuis des mémoires relevées ailleurs ; ou au début de
 * ce mode, si le bit 7 de $32 dit qu'il reste à préparer. */
void console_enter_mode(hd_console *c);

/* Exécute le démarrage ou la préparation, jusqu'à l'attente. À appeler avant la première image. */
bool console_prepare(hd_console *c);

/* Une fois prêt, chaque mode attend les interruptions dans une boucle, pile vide : adresse de cette boucle, 0 pour les modes que
 * la console ne sait pas jouer ; et vrai si le S-CPU en est là. */
uint32_t console_main_loop(int mode);
bool console_idle(const hd_console *c);

/* Place dans la ROM de la prochaine instruction. */
uint32_t console_rom_offset(const hd_console *c, int id);

/* Exécute une instruction, puis la commande SA-1 qu'elle a éventuellement envoyée. */
bool console_step(hd_console *c, int id);

/* Interruption d'affichage, jusqu'à son retour, ou jusqu'à ce qu'un autre mode soit prêt. */
bool console_nmi(hd_console *c);

/* Commande SA-1 déjà écrite en $3020, jusqu'à ce qu'il attende la suivante. */
bool console_sa1(hd_console *c);

#endif
