#include "pack.h"

#include <string.h>

/* En-tête : « HDPACK3\n », nombre d'images, nombre de transformations, puis les transformations (form_read), puis par image, noms croissants : nom, échelle, nombre de couleurs, largeur, hauteur, ancre
 * (deux mots signés), palette d'origine, place des couleurs, place des lignes. Entiers petit-boutistes. Une ligne est une suite de (points vides, points peints, leurs indices)
 * terminée par 0, 0. */
enum { HEADER = 16, FORM = 36, ENTRY = 24 };
static const char MAGIC[8] = { 'H', 'D', 'P', 'A', 'C', 'K', '3', '\n' };

static unsigned le16(const uint8_t *p) { return p[0] | (unsigned)p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | (uint32_t)le16(p + 2) << 16; }
static int signed16(const uint8_t *p) { return (int)(le16(p) ^ 0x8000u) - 0x8000; }

static void entry_read(const hd_pack *p, unsigned number, pack_image *out)
{
    const uint8_t *e = p->data + p->entries + ENTRY * (size_t)number;
    *out = (pack_image){ .name = le32(e), .scale = e[4], .color_count = e[5], .width = le16(e + 6), .height = le16(e + 8), .anchor_x = signed16(e + 10),
                         .anchor_y = signed16(e + 12), .palette = le16(e + 14), .colors = p->data + le32(e + 16), .rows = p->data + le32(e + 20) };
}

static hd_form form_read(const uint8_t *e)
{
    hd_form f = { .character = e[0], .attack = e[1], .defense = e[2], .hold = (uint16_t)le16(e + 4), .drain = (uint16_t)le16(e + 6),
                  .low_ki = (uint16_t)le16(e + 8), .hair = e[10] & 15, .skin = e[11] & 15,
                  .crown_first = e[32], .crown_last = e[33], .crown_height = e[34] };
    for (unsigned i = 0; i < FORM_TINTS; i++) {
        f.tints[i].index = e[12 + 4 * i] & 15;
        memcpy(f.tints[i].color, e + 13 + 4 * i, 3);
    }
    return f;
}

static bool row_valid(const hd_pack *p, const pack_image *image, uint32_t at)
{
    for (unsigned x = 0;;) {
        if (at > p->size || p->size - at < 2)
            return false;
        unsigned skipped = p->data[at], painted = p->data[at + 1];
        if (!skipped && !painted)
            return true;
        at += 2;
        x += skipped + painted;
        if (x > image->width || p->size - at < painted)
            return false;
        for (unsigned i = 0; i < painted; i++) {
            if (!p->data[at + i] || p->data[at + i] > image->color_count)
                return false;
        }
        at += painted;
    }
}

const char *pack_open(hd_pack *p, const uint8_t *data, size_t size)
{
    *p = (hd_pack){ .data = data, .size = size };
    if (size >= HEADER && (!memcmp(data, "HDPACK1\n", sizeof MAGIC) || !memcmp(data, "HDPACK2\n", sizeof MAGIC)))
        return "paquet d'images HD d'une ancienne version : à construire de nouveau";
    if (size < HEADER || memcmp(data, MAGIC, sizeof MAGIC))
        return "ce n'est pas un paquet d'images HD";
    uint32_t count = le32(data + 8), forms = le32(data + 12), last = 0;
    if (forms > FORMS_MAX || forms * FORM > size - HEADER || count > (size - HEADER - forms * FORM) / ENTRY)
        return "paquet d'images HD incomplet";
    p->entries = HEADER + forms * FORM;
    for (uint32_t i = 0; i < forms; i++) {
        p->forms[i] = form_read(data + HEADER + FORM * (size_t)i);
        if (!p->forms[i].hold || !p->forms[i].low_ki || form_of(p->forms, i, p->forms[i].character))
            return "transformation abîmée dans le paquet";
    }
    for (uint32_t i = 0; i < count; i++) {
        pack_image image;
        entry_read(p, i, &image);
        const uint8_t *e = data + p->entries + ENTRY * (size_t)i;
        size_t colors = le32(e + 16), rows = le32(e + 20);
        if (image.name <= last || !image.scale || image.scale > PACK_SCALE_MAX || !image.width || image.width > PACK_SIDE_MAX || !image.height
            || image.height > PACK_SIDE_MAX || colors > size || size - colors < 4 * (size_t)image.color_count || rows > size
            || size - rows < 4 * (size_t)image.height)
            return "paquet d'images HD abîmé";
        last = image.name;
        for (unsigned y = 0; y < image.height; y++) {
            if (!row_valid(p, &image, le32(image.rows + 4 * y)))
                return "image HD abîmée dans le paquet";
        }
    }
    p->count = count;
    p->form_count = forms;
    return NULL;
}

bool pack_find(const hd_pack *p, uint32_t name, pack_image *out)
{
    unsigned low = 0, high = p->count;
    while (low < high) {
        unsigned middle = (low + high) / 2;
        uint32_t found = le32(p->data + p->entries + ENTRY * (size_t)middle);
        if (found == name) {
            entry_read(p, middle, out);
            return true;
        }
        if (found < name)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

void pack_row(const hd_pack *p, const pack_image *image, unsigned row, uint8_t *out)
{
    const uint8_t *at = p->data + le32(image->rows + 4 * row);
    memset(out, 0, image->width);
    while (at[0] || at[1]) {
        memcpy(out + at[0], at + 2, at[1]);
        out += at[0] + at[1];
        at += 2 + at[1];
    }
}
