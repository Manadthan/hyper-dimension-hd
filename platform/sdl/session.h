/* Une partie en cours : le moteur, sa fenêtre et son son. Commun au bureau et à Android, qui décident du reste par leurs événements. */
#ifndef HD_SESSION_H
#define HD_SESSION_H

#include "canvas.h"
#include "controls.h"
#include "crew.h"
#include "engine.h"
#include "pace.h"
#include "speaker.h"

typedef enum {
    SHAPE_TV,                  /* points un peu plus larges que hauts, 8 pour 7, comme sur un téléviseur */
    SHAPE_SQUARE               /* points carrés, agrandissement entier */
} picture_shape;

typedef enum {
    GRAPHICS_CLASSIC,
    GRAPHICS_HD,
    GRAPHICS_HD_SHARP,         /* HD, mais ce qui n'est pas redessiné garde ses points carrés */
    GRAPHICS_COUNT
} graphics_mode;

/* Noms dans les réglages : classic, hd, hd_carre. Rend GRAPHICS_COUNT pour un nom inconnu. */
extern const char *const GRAPHICS_NAMES[GRAPHICS_COUNT];
graphics_mode graphics_named(const char *name);

/* Proportions, sur un téléviseur, d'une image large de `width` points de la console. */
#define TV_RATIO(width) ((float)((width) * 8) / (float)(PPU_HEIGHT * 7))


typedef struct {
    hd_engine *engine;
    uint8_t *file, *rom;       /* la ROM commence après un éventuel en-tête de copieur */
    uint32_t rom_size;
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    graphics_mode graphics;
    hd_canvas *canvas;         /* mode HD : créés au premier usage */
    uint32_t *big;
    crew painters;             /* ouverts avec `canvas` */
    uint8_t *pack_file;
    hd_pack pack;
    picture_shape shape;
    bool wide;                 /* 16/9 en combat ; n'agit qu'en mode HD */
    bool forms;                /* transformations ; n'agit qu'en mode HD */
    controls *controls;
    speaker speaker;
    pace pace;
    bool vsync, paused, quit;
    /* Mesures */
    unsigned played, shown, doubled, skipped;
    uint64_t working, longest; /* ns passées dans le moteur : au total, et pour l'image la plus longue */
    unsigned long long last;   /* dernière image à jouer ; 0 : sans fin */
} session;

typedef void session_event(void *owner, const SDL_Event *event);
typedef void session_step(void *owner);

/* Place de la ROM dans un fichier : 512 s'il a un en-tête de copieur, sinon 0. */
size_t rom_header(size_t file_size);

/* Lit la ROM et met la console sous tension. Rend NULL, ou pourquoi c'est impossible. */
const char *session_load(session *s, const char *path);
bool session_window(session *s, int width, int height, SDL_WindowFlags flags, bool vsync);
/* Images HD à montrer, avant session_graphics. Rend NULL, ou pourquoi elles sont refusées : le jeu marche sans elles. */
const char *session_pack(session *s, const char *path);
/* Après session_window. En cas d'échec, reste au mode précédent. */
bool session_graphics(session *s, graphics_mode mode);
bool session_wide(session *s, bool wide);
void session_forms(session *s, bool forms);
/* Largeur montrée, en points de la console : 256, ou 348 en 16/9. */
int session_width(const session *s);
void session_pause(session *s, bool paused);
void session_restart(session *s);

/* Joue jusqu'à `quit`. Chaque événement passe par `event`, à qui il revient d'appeler controls_event ; `step`, s'il est là, est appelé après
 * chaque affichage. */
void session_run(session *s, session_event *event, session_step *step, void *owner);
void session_close(session *s);

#endif
