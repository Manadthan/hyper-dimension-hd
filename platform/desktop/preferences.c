#include "preferences.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void settings_init(settings *s)
{
    *s = (settings){ .shape = SHAPE_TV, .vsync = true, .forms = true, .volume = 100 };
    controls_init(&s->controls);
}

/* Nom d'une touche, tel qu'écrit sur le clavier en service. */
static const char *key_name(SDL_Scancode key)
{
    const char *name = SDL_GetKeyName(SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false));
    return *name ? name : SDL_GetScancodeName(key);
}

static SDL_Scancode key_named(const char *name)
{
    SDL_Scancode key = SDL_GetScancodeFromKey(SDL_GetKeyFromName(name), NULL);
    return key != SDL_SCANCODE_UNKNOWN ? key : SDL_GetScancodeFromName(name);
}

static void settings_write(const settings *s, FILE *f)
{
    fprintf(f, "# Réglages de Hyper Dimension HD. Supprimez ce fichier pour retrouver les valeurs d'origine.\n\n"
               "rom = %s\n"
               "image = %s            # tele : proportions d'un téléviseur ; carre : points carrés\n"
               "graphismes = %s       # classic ; hd ; hd_carre : hd, où ce qui n'est pas redessiné garde ses points carrés\n"
               "large = %s             # oui : 16/9 en combat, en mode HD ; non : 4/3, comme l'original\n"
               "transformations = %s   # oui : L et R tenus ensemble transforment un combattant qui le peut, en mode HD ; non : combat d'origine\n"
               "images_hd = %s        # paquet fabriqué par sprite_converter ; vide : aucun\n"
               "plein_ecran = %s\n"
               "synchro = %s           # attend le rafraîchissement de l'écran\n"
               "volume = %d\n\n"
               "# Les boutons sont ceux de la manette d'origine.\n",
            s->rom, s->shape == SHAPE_TV ? "tele" : "carre", GRAPHICS_NAMES[s->graphics], s->wide ? "oui" : "non", s->forms ? "oui" : "non", s->pack, s->fullscreen ? "oui" : "non", s->vsync ? "oui" : "non", s->volume);
    for (int player = 0; player < PLAYERS; player++) {
        for (int i = 0; i < PAD_BUTTONS; i++)
            fprintf(f, "clavier%d.%s = %s\n", player + 1, PAD_NAMES[i], key_name(s->controls.keys[player][i]));
        fprintf(f, "\n");
    }
    fprintf(f, "# Manettes : a, b, x, y désignent les boutons du bas, de droite, de gauche et du haut, quel que soit leur nom.\n");
    for (int i = 0; i < PAD_BUTTONS; i++)
        fprintf(f, "manette.%s = %s\n", PAD_NAMES[i], SDL_GetGamepadStringForButton(s->controls.buttons[i]));
}

static bool flag_read(const char *value, bool *flag)
{
    *flag = !strcmp(value, "oui");
    return *flag || !strcmp(value, "non");
}

static int button_named(const char *name)
{
    for (int i = 0; i < PAD_BUTTONS; i++)
        if (!strcmp(name, PAD_NAMES[i]))
            return i;
    return -1;
}

static bool setting_read(settings *s, const char *name, const char *value)
{
    const char *dot = strchr(name, '.');
    int button = dot ? button_named(dot + 1) : -1;
    if (button >= 0 && (!strncmp(name, "clavier1.", 9) || !strncmp(name, "clavier2.", 9))) {
        SDL_Scancode key = key_named(value);
        if (key != SDL_SCANCODE_UNKNOWN)
            s->controls.keys[name[7] - '1'][button] = key;
        return key != SDL_SCANCODE_UNKNOWN;
    }
    if (button >= 0 && !strncmp(name, "manette.", 8)) {
        SDL_GamepadButton found = SDL_GetGamepadButtonFromString(value);
        if (found != SDL_GAMEPAD_BUTTON_INVALID)
            s->controls.buttons[button] = found;
        return found != SDL_GAMEPAD_BUTTON_INVALID;
    }
    bool flag;
    if (!strcmp(name, "rom") && strlen(value) < sizeof s->rom) {
        strcpy(s->rom, value);
    } else if (!strcmp(name, "image") && (!strcmp(value, "tele") || !strcmp(value, "carre"))) {
        s->shape = value[0] == 't' ? SHAPE_TV : SHAPE_SQUARE;
    } else if (!strcmp(name, "graphismes") && graphics_named(value) != GRAPHICS_COUNT) {
        s->graphics = graphics_named(value);
    } else if (!strcmp(name, "large") && flag_read(value, &flag)) {
        s->wide = flag;
    } else if (!strcmp(name, "transformations") && flag_read(value, &flag)) {
        s->forms = flag;
    } else if (!strcmp(name, "images_hd") && strlen(value) < sizeof s->pack) {
        strcpy(s->pack, value);
    } else if (!strcmp(name, "plein_ecran") && flag_read(value, &flag)) {
        s->fullscreen = flag;
    } else if (!strcmp(name, "synchro") && flag_read(value, &flag)) {
        s->vsync = flag;
    } else if (!strcmp(name, "volume")) {
        char *end;
        long volume = strtol(value, &end, 10);
        if (end == value || *end || volume < 0 || volume > 100)
            return false;
        s->volume = (int)volume;
    } else {
        return false;
    }
    return true;
}

static char *trimmed(char *text)
{
    text += strspn(text, " \t");
    size_t size = strlen(text);
    while (size && strchr(" \t\r\n", text[size - 1]))
        text[--size] = 0;
    return text;
}

int settings_load(settings *s, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        f = fopen(path, "w");
        if (!f)
            return -1;
        settings_write(s, f);
        return fclose(f) ? -1 : 0;
    }
    char line[1200];
    int wrong = 0;
    for (int number = 1; fgets(line, sizeof line, f); number++) {
        /* Un commentaire commence la ligne ou suit un espace : « # » peut aussi être une touche, ou faire partie d'un nom de fichier. */
        char *text = trimmed(line), *comment = strstr(text, " # ");
        if (!*text || *text == '#')
            continue;
        if (comment)
            *comment = 0;
        char *equal = strchr(text, '=');
        if (equal)
            *equal = 0;
        if (equal && setting_read(s, trimmed(text), trimmed(equal + 1)))
            continue;
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "%s, ligne %d : réglage ignoré", path, number);
        wrong++;
    }
    fclose(f);
    return wrong;
}
