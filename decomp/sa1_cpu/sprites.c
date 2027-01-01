#include "sprites.h"
#include "game.h"

enum { SLOT_BITS = 0x6860, SIZE_BITS = 0x009C10, END_MARK = 0x80, HIDDEN_Y = 0xF0 };

/* Taille et bit 8 de X, deux bits par sprite dans la table haute. Le premier sprite d'un octet l'écrit en entier. */
static void high_bits_set(hd_machine *m, uint16_t slot, int bits)
{
    uint32_t at = I_OAM_END + hd_r8(m, SLOT_BITS + slot);
    int place = (slot | bits) & 0x0F;
    hd_w8(m, at, place < 4 ? place : hd_r8(m, at) | hd_r8(m, SIZE_BITS + (uint32_t)place));
}

/* Hauteur affichable. Sans `top`, un sprite qui dépasse en haut disparaît ; avec, il est gardé s'il dépasse de moins de 16. */
static bool line_visible(int y, bool top)
{
    int page = y >> 8 & 0xFF, low = y & 0xFF;
    if (!top)
        return page == 0;
    return (page == 0 && low < HIDDEN_Y) || (page == 0xFF && low >= HIDDEN_Y);
}

/* Relève l'image qui vient d'être assemblée. Ajout au code d'origine : ne touche ni à sa mémoire, ni au compte de ses accès. */
static void drawing_note(hd_machine *m, const hd_sprite *s, uint16_t first, uint16_t end, const hd_beyond *beyond, unsigned beyond_count)
{
    hd_drawing *d = m->drawing;
    if (!d || (first >= end && !beyond_count))
        return;
    if (d->finished)
        d->count = d->beyond_count = 0;
    d->finished = false;
    /* Une nouvelle trame repart du premier sprite. */
    while (d->count && d->items[d->count - 1].first + (d->items[d->count - 1].count != 0) > (first - I_OAM) / 4)
        d->count--;
    while (d->beyond_count && d->beyond[d->beyond_count - 1].item >= d->count)
        d->beyond_count--;
    if (d->count == HD_DRAWN_MAX)
        return;
    for (unsigned i = 0; i < beyond_count && d->beyond_count < HD_BEYOND_MAX; i++) {
        d->beyond[d->beyond_count] = beyond[i];
        d->beyond[d->beyond_count++].item = (uint8_t)d->count;
    }
    const uint8_t *o = &m->iram[first - 0x3000];
    d->items[d->count++] = (hd_drawn){ s->name, o[0] | (uint32_t)o[1] << 8 | (uint32_t)o[2] << 16 | (uint32_t)o[3] << 24, (int16_t)s->x, (int16_t)s->y,
                                       s->flags, (uint8_t)((first - I_OAM) / 4), (uint8_t)((end - first) / 4) };
}

static void composite(hd_machine *m, const hd_sprite *s, bool top)
{
    uint16_t slot = hd_r16(m, I_OAM_NEXT), first = slot;
    hd_beyond beyond[HD_BEYOND_MAX];
    unsigned beyond_count = 0;
    for (uint32_t at = s->image; slot < I_OAM_END && hd_r8(m, at) != END_MARK; at += 4) {
        int attributes = hd_r16(m, at + 2);
        bool large = attributes & 0x1000;          /* bit 12 : 16 × 16 ; retiré de l'attribut */
        int8_t dx = (int8_t)hd_r8(m, at), dy = (int8_t)hd_r8(m, at + 1);
        if (s->flags & 0x40)
            dx = (int8_t)(-dx - (large ? 16 : 8));
        if (s->flags & 0x80)
            dy = (int8_t)(-dy - (large ? 16 : 8));
        int x = s->x + dx, y = s->y + dy, page = x >> 8 & 0xFF;
        hd_w8(m, slot, x);                         /* écrit même si le sprite est ensuite rejeté */
        if (x >= 256 && x < HD_BEYOND_END && line_visible(y, top) && beyond_count < HD_BEYOND_MAX) {
            uint16_t word = (uint16_t)(((attributes & 0xCFFF) + s->tiles) ^ s->flags << 8);
            beyond[beyond_count++] = (hd_beyond){ (int16_t)x, (uint8_t)y, (uint8_t)word, (uint8_t)(word >> 8), large, 0 };
        }
        if ((page != 0 && page != 0xFF) || !line_visible(y, top))
            continue;
        hd_w8(m, slot + 1u, y);
        hd_w16(m, I_OAM_NEXT, slot);
        high_bits_set(m, slot, (large ? 2 : 0) | (page != 0));
        hd_w16(m, slot + 2u, ((attributes & 0xCFFF) + s->tiles) ^ s->flags << 8);
        slot = (uint16_t)(slot + 4);
    }
    hd_w16(m, I_OAM_NEXT, slot);
    drawing_note(m, s, first, slot, beyond, beyond_count);
}

/* $00:84C2 — SA-1 ; $00:80E1 : la même, en commande 5. */
void sa1_sprite_composite(hd_machine *m, const hd_sprite *sprite) { composite(m, sprite, false); }

/* $00:8F02 — SA-1 ; $00:8EFB : commande 15. La même, pour les images qui entrent par le haut de l'écran. */
void sa1_sprite_composite_top(hd_machine *m, const hd_sprite *sprite) { composite(m, sprite, true); }

/* $00:80C4 — SA-1, commande 2. Cache les sprites de la trame précédente au-delà du dernier dessiné. */
void sa1_command_02_hide_sprites(hd_machine *m)
{
    uint16_t next = hd_r16(m, I_OAM_NEXT);
    uint32_t last = hd_r16(m, 0x3026), at = next;
    if (next != I_OAM_END) {
        do {
            hd_w8(m, at + 1, HIDDEN_Y);
            at += 4;
        } while (at < last);
    }
    hd_w16(m, 0x3026, next);
    if (m->drawing)
        m->drawing->finished = true;
}

/* Priorité devant les plans : plus faible dans les décors $0C à $0F et $11, qui ont un premier plan. */
static int priority(const hd_machine *m)
{
    int stage = hd_r8(m, I_STAGE);
    return (stage >= 0x0C && stage <= 0x0F) || stage == 0x11 ? 0x20 : 0x30;
}

/* $00:8212 — SA-1. Ombre au sol, si l'image courante en a une (un bit par image, table $00:82F6) et si le combattant est
 * dans l'image ; quatre tailles selon la hauteur. Rend vrai si elle a été dessinée. Aucune en vol. */
bool sa1_fighter_shadow(hd_machine *m, uint16_t fighter)
{
    uint32_t character = hd_r8(m, fighter) * 2u, image = hd_r16(m, fighter + FT_IMAGE);
    uint16_t camera = hd_r16(m, I_CAMERA_Y_INT);
    if (hd_r16(m, I_FLIGHT) || !(hd_r8(m, hd_r16(m, 0x0082F6 + character) + (image >> 3)) & hd_r8(m, 0x0082EE + (image & 7))))
        return false;
    uint16_t height = (uint16_t)(camera + hd_r16(m, fighter + FT_SCREEN_Y + 1u));
    if (height < 0x79 || height >= 0xCB)
        return false;
    uint32_t size = height > 0xB8 ? 0 : (0xB8u - height) >> 4 & 3;
    uint32_t images = 0x090000 | hd_r16(m, 0x09B26E + character);
    hd_sprite shadow = {
        .image = hd_r24(m, images + size * 3),
        .flags = (uint8_t)(hd_r8(m, fighter + FT_SPRITE_PALETTE) | priority(m)),
        .tiles = fighter == PLAYER_1 ? 0x080 : 0x180,
        .x = hd_r16(m, fighter + FT_SCREEN_X + 1u),
        .y = (uint16_t)(0xC8 - camera)
    };
    sa1_sprite_composite(m, &shadow);
    return true;
}

/* $00:8157 — SA-1. Un combattant, une image rémanente si le bit 6 de +$27 est mis, puis l'ombre. */
void sa1_fighter_draw(hd_machine *m, uint16_t fighter)
{
    if (hd_r8(m, fighter + FT_FLAGS_28) & 0x80)
        return;
    uint32_t image = hd_r16(m, fighter + FT_IMAGE);
    int offset = hd_r16(m, fighter + FT_DRAW_X), x = hd_r16(m, fighter + FT_SCREEN_X + 1u);
    hd_sprite sprite = {
        .image = hd_r24(m, hd_r24(m, fighter + FT_ANIMATIONS) + (uint16_t)(image * 3)),
        .flags = (uint8_t)((hd_r8(m, fighter + FT_FACING) ^ hd_r8(m, fighter + FT_DRAW_FLIP)) | hd_r8(m, fighter + FT_SPRITE_PALETTE) | priority(m)),
        .tiles = fighter == PLAYER_1 ? 0 : 0x100,
        .x = (uint16_t)(x + offset),
        .y = (uint16_t)(hd_r16(m, fighter + FT_SCREEN_Y + 1u) + hd_r16(m, fighter + FT_DRAW_Y)),
        .name = HD_FIGHTER(m->iram[fighter - 0x3000], image)   /* lu à part : hd_r8 compterait un accès de plus */
    };
    sa1_sprite_composite(m, &sprite);
    if (hd_r8(m, fighter + FT_FLAGS_27) & 0x40) {
        /* Huit positions retenues à partir de $30E6, dans un anneau commun aux deux combattants. */
        uint32_t old = hd_r16(m, hd_r16(m, 0x30DA) & 1 ? 0x30E4 : 0x30E5) & 15u;
        sprite.x = (uint16_t)(hd_r16(m, 0x30E6 + old) + offset);
        hd_w16(m, 0x30E6 + (hd_r8(m, 0x30E4) & 15u), x);
        hd_add8(m, 0x30E4, 2);
        hd_add8(m, 0x30E5, 2);
        sa1_sprite_composite(m, &sprite);
    }
    sa1_fighter_shadow(m, fighter);
}

/* $00:843F — SA-1. Un projectile ou un effet : tables $09:B258 par famille, puis numéro, puis image. */
void sa1_object_draw(hd_machine *m, uint16_t object)
{
    uint32_t type = hd_r8(m, object);
    if (!(type & 0x80))
        return;
    uint32_t number, numbers = 0x090000 | hd_r16(m, 0x09B258 + (type & 15) * 2);
    uint32_t images = 0x090000 | hd_r16(m, numbers + (number = hd_r8(m, object + OB_NUMBER + 0u)) * 2u), image = hd_r8(m, object + OB_IMAGE + 0u);
    hd_sprite sprite = {
        .image = hd_r24(m, images + image * 3),
        .flags = (uint8_t)(hd_r8(m, object + OB_FLAGS + 0u) | priority(m)),
        .tiles = (uint16_t)(hd_r8(m, object + OB_TILES + 0u) << 4),
        .x = (uint16_t)(hd_r16(m, object + OB_X + 0u) - hd_r16(m, I_CAMERA_X_INT)),
        .y = (uint16_t)(hd_r16(m, object + OB_Y + 0u) - hd_r16(m, I_CAMERA_Y_INT)),
        .name = HD_OBJECT(type & 15, number, image)
    };
    sa1_sprite_composite(m, &sprite);
}

/* $00:80E8 — SA-1, commande 3. Objets d'abord, donc devant, puis le combattant de devant et l'autre. */
void sa1_command_03_draw_fight(hd_machine *m)
{
    for (uint16_t object = OBJECTS; object < OBJECTS_END; object += OBJECT_SIZE)
        sa1_object_draw(m, object);
    bool second_first = hd_r8(m, I_FLAGS) & 1;
    sa1_fighter_draw(m, second_first ? PLAYER_2 : PLAYER_1);
    sa1_fighter_draw(m, second_first ? PLAYER_1 : PLAYER_2);
}
