#include "controls.h"
#include "engine.h"

const char *const PAD_NAMES[PAD_BUTTONS] = { "haut", "bas", "gauche", "droite", "A", "B", "X", "Y", "L", "R", "start", "select" };
const uint16_t PAD_BITS[PAD_BUTTONS] = { PAD_UP, PAD_DOWN, PAD_LEFT, PAD_RIGHT, PAD_A, PAD_B, PAD_X, PAD_Y, PAD_L, PAD_R, PAD_START, PAD_SELECT };

enum { STICK_LIMIT = 16384 };                      /* moitié de la course */

void controls_init(controls *c)
{
    /* Les boutons gardent la place qu'ils ont sur la manette : X en haut, B en bas, Y à gauche, A à droite. */
    static const controls DEFAULTS = {
        .keys = {
            { SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_D, SDL_SCANCODE_S, SDL_SCANCODE_W,
              SDL_SCANCODE_A, SDL_SCANCODE_Q, SDL_SCANCODE_E, SDL_SCANCODE_RETURN, SDL_SCANCODE_BACKSPACE },
            { SDL_SCANCODE_I, SDL_SCANCODE_K, SDL_SCANCODE_J, SDL_SCANCODE_L, SDL_SCANCODE_KP_6, SDL_SCANCODE_KP_2, SDL_SCANCODE_KP_8,
              SDL_SCANCODE_KP_4, SDL_SCANCODE_KP_7, SDL_SCANCODE_KP_9, SDL_SCANCODE_KP_ENTER, SDL_SCANCODE_KP_0 },
        },
        .buttons = { SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                     SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_WEST,
                     SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_BACK },
        .triggers = { 8, 9 },                      /* L, R */
        .trigger_buttons = { -1, -1 },
    };
    *c = DEFAULTS;
}

void controls_swap(controls *c)
{
    for (int i = 4; i < 8; i += 2) {               /* A B, puis X Y */
        SDL_GamepadButton kept = c->buttons[i];
        c->buttons[i] = c->buttons[i + 1];
        c->buttons[i + 1] = kept;
    }
}

void controls_close(controls *c)
{
    for (int i = 0; i < PLAYERS; i++) {
        SDL_CloseGamepad(c->pads[i]);
        c->pads[i] = NULL;
    }
}

static int player_of(const controls *c, SDL_JoystickID id)
{
    for (int i = 0; i < PLAYERS; i++)
        if (c->pads[i] && SDL_GetGamepadID(c->pads[i]) == id)
            return i;
    return -1;
}

static void pad_plug(controls *c, SDL_JoystickID id)
{
    for (int i = 0; i < PLAYERS && player_of(c, id) < 0; i++) {
        if (c->pads[i])
            continue;
        c->pads[i] = SDL_OpenGamepad(id);
        if (c->pads[i])
            SDL_Log("Manette du joueur %d : %s", i + 1, SDL_GetGamepadName(c->pads[i]));
        return;
    }
}

/* Une manette en trop attend qu'une place se libère. */
static void pad_unplug(controls *c, SDL_JoystickID id)
{
    int player = player_of(c, id);
    if (player < 0)
        return;
    SDL_CloseGamepad(c->pads[player]);
    c->pads[player] = NULL;
    int count;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count; i++)
        if (ids[i] != id)
            pad_plug(c, ids[i]);
    SDL_free(ids);
}

void controls_event(controls *c, const SDL_Event *event)
{
    int player;
    switch (event->type) {
    case SDL_EVENT_GAMEPAD_ADDED: pad_plug(c, event->gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED: pad_unplug(c, event->gdevice.which); break;
    case SDL_EVENT_KEY_DOWN:
        for (int i = 0; i < PLAYERS * PAD_BUTTONS && !event->key.repeat; i++)
            if (c->keys[i / PAD_BUTTONS][i % PAD_BUTTONS] == event->key.scancode)
                c->pressed[i / PAD_BUTTONS] |= PAD_BITS[i % PAD_BUTTONS];
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:           /* gâchettes seulement */
        player = player_of(c, event->type == SDL_EVENT_GAMEPAD_AXIS_MOTION ? event->gaxis.which : event->jbutton.which);
        if (player >= 0 && controls_input(c, event) >= 0)
            c->pressed[player] |= PAD_BITS[c->triggers[controls_input(c, event) - INPUT_TRIGGER]];
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        player = player_of(c, event->gbutton.which);
        for (int i = 0; i < PAD_BUTTONS && player >= 0; i++)
            if (c->buttons[i] == event->gbutton.button)
                c->pressed[player] |= PAD_BITS[i];
        break;
    default: break;
    }
}

void controls_touch(controls *c, uint16_t state)
{
    c->pressed[0] |= state;
    c->touch = state;
}

void controls_forget(controls *c)
{
    for (int i = 0; i < PLAYERS; i++)
        c->pressed[i] = 0;
}

void controls_android(controls *c)
{
    c->trigger_buttons[0] = 15;                    /* KEYCODE_BUTTON_L2 et R2, d'après keycode_to_SDL dans SDL */
    c->trigger_buttons[1] = 16;
}

/* --- Choix des boutons */

int controls_input(const controls *c, const SDL_Event *event)
{
    switch (event->type) {
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: return event->gbutton.button;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        for (int i = 0; i < TRIGGERS; i++)
            if (event->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER + i && event->gaxis.value > STICK_LIMIT)
                return INPUT_TRIGGER + i;
        return -1;
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN:
        for (int i = 0; i < TRIGGERS; i++)
            if (event->jbutton.button == c->trigger_buttons[i])
                return INPUT_TRIGGER + i;
        return -1;
    default: return -1;
    }
}

void controls_assign(controls *c, int name, int input)
{
    if (input >= INPUT_TRIGGER) {
        c->triggers[input - INPUT_TRIGGER] = (int8_t)name;
        return;
    }
    for (int i = 0; i < PAD_BUTTONS; i++)
        if (c->buttons[i] == (SDL_GamepadButton)input)
            c->buttons[i] = c->buttons[name];
    c->buttons[name] = (SDL_GamepadButton)input;
}

void controls_default(controls *c)
{
    controls origin;
    controls_init(&origin);
    SDL_memcpy(c->buttons, origin.buttons, sizeof c->buttons);
    SDL_memcpy(c->triggers, origin.triggers, sizeof c->triggers);
}

void controls_write(const controls *c, char *text, size_t size)
{
    *text = 0;
    for (int i = 0; i < PAD_BUTTONS + TRIGGERS; i++) {
        size_t used = SDL_strlen(text);
        SDL_snprintf(text + used, size - used, i ? ",%d" : "%d", i < PAD_BUTTONS ? (int)c->buttons[i] : c->triggers[i - PAD_BUTTONS]);
    }
}

bool controls_restore(controls *c, const char *text)
{
    long values[PAD_BUTTONS + TRIGGERS];
    for (int i = 0; i < PAD_BUTTONS + TRIGGERS; i++) {
        char *end;
        values[i] = SDL_strtol(text, &end, 10);
        if (end == text || values[i] < 0 || values[i] >= (i < PAD_BUTTONS ? (long)SDL_GAMEPAD_BUTTON_COUNT : PAD_BUTTONS)
            || *end != (i < PAD_BUTTONS + TRIGGERS - 1 ? ',' : 0))
            return false;
        text = end + 1;
    }
    for (int i = 0; i < PAD_BUTTONS; i++)
        c->buttons[i] = (SDL_GamepadButton)values[i];
    for (int i = 0; i < TRIGGERS; i++)
        c->triggers[i] = (int8_t)values[PAD_BUTTONS + i];
    return true;
}

/* --- Lecture */

static uint16_t sticks_read(SDL_Gamepad *pad)
{
    int x = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), y = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    int state = (x > STICK_LIMIT ? PAD_RIGHT : x < -STICK_LIMIT ? PAD_LEFT : 0) | (y > STICK_LIMIT ? PAD_DOWN : y < -STICK_LIMIT ? PAD_UP : 0);
    return (uint16_t)state;
}

static uint16_t triggers_read(const controls *c, SDL_Gamepad *pad)
{
    SDL_Joystick *raw = SDL_GetGamepadJoystick(pad);
    uint16_t state = 0;
    for (int i = 0; i < TRIGGERS; i++)
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER + i) > STICK_LIMIT
            || (c->trigger_buttons[i] >= 0 && SDL_GetJoystickButton(raw, c->trigger_buttons[i])))
            state |= PAD_BITS[c->triggers[i]];
    return state;
}

uint16_t controls_read(controls *c, int player)
{
    const bool *keyboard = SDL_GetKeyboardState(NULL);
    SDL_Gamepad *pad = c->pads[player];
    uint16_t state = c->pressed[player] | (player ? 0 : c->touch);
    c->pressed[player] = 0;
    for (int i = 0; i < PAD_BUTTONS; i++)
        if (keyboard[c->keys[player][i]] || (pad && SDL_GetGamepadButton(pad, c->buttons[i])))
            state |= PAD_BITS[i];
    if (pad)
        state |= sticks_read(pad) | triggers_read(c, pad);
    for (int opposites = PAD_LEFT | PAD_RIGHT, k = 0; k < 2; k++, opposites = PAD_UP | PAD_DOWN)
        if ((state & opposites) == opposites)
            state &= (uint16_t)~opposites;
    return state;
}
