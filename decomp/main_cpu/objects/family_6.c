/* Objets de la famille 6, par numéro : ceux du personnage 6. */
#include "object_table.h"
#include "object_tools.h"
#include "game.h"
#include "objects.h"

/* $0F:D006 — S-CPU. Numéro $01, comme celui des familles 3, 7 et 8. */
void object_6_01(hd_machine *m, uint16_t object)
{
    object_drift(m, object);
}

/* $0F:D009 — S-CPU. Numéros $02, $03, $04 : file droit pendant 39 trames, une seule image. */
void object_6_02(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE) && !object_expires(m, object, 0x28))
        object_move(m, object);
}

static void play_once(hd_machine *m, uint16_t object, uint32_t images, int count)
{
    if (!hd_r8(m, I_FREEZE))
        object_play_once(m, object, images, count);
}

static void play_and_move(hd_machine *m, uint16_t object, uint32_t images, int count)
{
    object_play_loop(m, object, images, count);
    object_move(m, object);
}

/* $0F:D023 — S-CPU. Numéro $05 : 11 trames sur place (table $0F:D04F). */
void object_6_05(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD04F, 0x0C);
}

/* $0F:D05B — S-CPU. Numéro $06 : file pendant 80 trames ; toutes les huit, sa hauteur se corrige vers l'adversaire. */
void object_6_06(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_expires(m, object, 0x50))
        return;
    hd_w8(m, object + OB_IMAGE, (hd_r8(m, G_FRAME) & 8) >> 2);
    if (!(hd_r8(m, G_FRAME) & 7))
        object_rise_to_target(m, object);
    object_move(m, object);
}

/* $0F:D0C4 — S-CPU. Numéro $07 : 11 trames sur place, une seule image. */
void object_6_07(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE) && !object_expires(m, object, 0x0C))
        hd_w8(m, object + OB_IMAGE, 0);
}

/* $0F:D0E2 — S-CPU. Numéro $08 : descend pendant les états $A7 et $CD, puis court devant lui en devenant le numéro $09 : au sol, dès
 * qu'il le touche ; en vol, quand le compteur du propriétaire vaut 2. En vol, sortir par le bas remet ce compteur à 0. */
void object_6_08(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xA7, 0xCD))
        return;
    uint16_t owner = object_owner(object), y = hd_r16(m, object + OB_Y);
    bool flight = hd_r8(m, G_FLIGHT);
    if (flight ? hd_r8(m, owner + FT_WORK_0) != 2 : y < 0xC8) {
        if (flight && y >= 0xD8)
            hd_w16(m, owner + FT_WORK_0, 0);
        play_and_move(m, object, 0x0FD183, 6);
        return;
    }
    hd_w8(m, owner + FT_WORK_0, 0);
    hd_w16(m, object, 0x09C6);
    hd_w16(m, object + OB_SPEED_Y, 0);
    hd_w16(m, object + OB_TIME, 0);
    object_speed_ahead(m, object, 0x300);
    if (!flight)
        hd_w16(m, object + OB_Y, 0xC8);
}

/* $0F:D189 — S-CPU. Numéro $09 : file droit, sans limite de temps (table $0F:D1B2). */
void object_6_09(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        play_and_move(m, object, 0x0FD1B2, 0x0C);
}

/* $0F:D1BE — S-CPU. Numéro $0A : 8 trames sur place (table $0F:D1EA). */
void object_6_0a(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD1EA, 9);
}

/* $0F:D1F3 — S-CPU. Numéro $0B : 11 trames sur place (table $0F:D21F). */
void object_6_0b(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD21F, 0x0C);
}

/* $0F:D236 — S-CPU. Numéro $0D : 17 trames sur place (table $0F:D262). */
void object_6_0d(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD262, 0x12);
}

/* $0F:D274 — S-CPU. Numéro $0E : descend en biais de deux points par trame, du côté où regarde le propriétaire, tant qu'il est dans
 * les états $A6 et $CC et n'a pas atteint l'étape 3 (table $0F:D2E5). */
void object_6_0e(hd_machine *m, uint16_t object)
{
    if (OWNER_LEFT(m, object, 0xA6, 0xCC) || hd_r8(m, I_FREEZE))
        return;
    uint16_t owner = object_owner(object);
    if (hd_r8(m, owner + FT_PHASE) == 3) {
        object_destroy(m, object);
        return;
    }
    hd_add16(m, object + OB_X, hd_r8(m, owner + FT_FACING) & 0x40 ? -2 : 2);
    hd_add16(m, object + OB_Y, 2);
    object_play_loop(m, object, 0x0FD2E5, 0x0C);
}

/* $0F:D2F1 — S-CPU. Numéro $0F : 43 trames sur place (table $0F:D31D). */
void object_6_0f(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD31D, 0x2C);
}

/* $0F:D349 — S-CPU. Numéro $10 : 35 trames sur place (table $0F:D375). */
void object_6_10(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD375, 0x24);
}

/* $0F:D399 — S-CPU. Numéro $11 : file droit, sans limite de temps (table $0F:D3C2). */
void object_6_11(hd_machine *m, uint16_t object)
{
    if (!hd_r8(m, I_FREEZE))
        play_and_move(m, object, 0x0FD3C2, 0x0C);
}

/* $0F:D3CE — S-CPU. Numéro $12 : 5 trames sur place (table $0F:D3FA). */
void object_6_12(hd_machine *m, uint16_t object)
{
    play_once(m, object, 0x0FD3FA, 6);
}

/* $0F:D400 — S-CPU. Numéro $13 : file droit (table $0F:D489) ; au sol, à la hauteur $C0, devient le numéro $0F et ouvre au même
 * endroit un numéro $10. Sans place libre, l'original laisse un mot sur la pile et se perd ; le C s'arrête là. */
void object_6_13(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE))
        return;
    if (hd_r8(m, G_FLIGHT) || hd_r16(m, object + OB_Y) < 0xC0) {
        play_and_move(m, object, 0x0FD489, 0x0C);
        return;
    }
    hd_w16(m, object, 0x0FC6);
    hd_w8(m, object + OB_IMAGE, 0);
    hd_w16(m, object + OB_SPEED_X, 0);
    hd_w16(m, object + OB_SPEED_Y, 0);
    hd_w16(m, object + OB_TIME, 0);
    hd_w16(m, object + OB_Y, 0x00C8);
    uint16_t slot = object_free_slot(m, object_owner(object));
    if (!slot)
        return;
    hd_w16(m, slot, 0x10C6);
    hd_w16(m, slot + OB_IMAGE, hd_r16(m, object + OB_IMAGE));
    hd_w16(m, slot + OB_FLAGS, hd_r16(m, object + OB_FLAGS));
    hd_w16(m, slot + OB_X, hd_r16(m, object + OB_X));
    hd_w16(m, slot + OB_Y, hd_r16(m, object + OB_Y));
    hd_w16(m, slot + OB_TIME, 0);
    hd_w16(m, slot + OB_SPEED_X, 0);
    hd_w16(m, slot + OB_SPEED_Y, 0);
}

/* $0F:D495 — S-CPU. Numéro $14 : 11 trames sur place, dans les états $A5 et $CB (table $0F:D4CA). */
void object_6_14(hd_machine *m, uint16_t object)
{
    if (!OWNER_LEFT(m, object, 0xA5, 0xCB))
        object_play_once(m, object, 0x0FD4CA, 0x0C);
}

/* $0F:D4DA — S-CPU. Numéro $15 : tête de rayon ; disparaît aussi si le propriétaire est dans l'état $37. */
void object_6_15(hd_machine *m, uint16_t object)
{
    if (hd_r8(m, I_FREEZE) || object_head_left(m, object, 0xAC, 0xD2))
        return;
    if (!object_owner_left(m, object, 0x37)) {
        hd_w8(m, object, 0);
        return;
    }
    object_beam_follow(m, object, 0x11);
    object_move(m, object);
}
