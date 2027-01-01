/* Réglages : un fichier texte, « nom = valeur » par ligne. Le programme le crée la première fois et ne le récrit jamais. */
#ifndef HD_PREFERENCES_H
#define HD_PREFERENCES_H

#include "controls.h"

typedef enum {
    SHAPE_TV,                  /* points un peu plus larges que hauts, 8 pour 7, comme sur un téléviseur */
    SHAPE_SQUARE               /* points carrés, agrandissement entier */
} picture_shape;

typedef struct {
    char rom[1024];
    picture_shape shape;
    bool fullscreen;
    bool vsync;
    int volume;                /* 0 à 100 */
    controls controls;
} settings;

void settings_init(settings *s);

/* Lit le fichier, ou le crée s'il n'existe pas. Une ligne incomprise est signalée et laisse la valeur par défaut. Rend le nombre de ces lignes, -1 si
 * le fichier ne peut être ni lu ni créé. À appeler après SDL_Init : les noms des touches dépendent du clavier. */
int settings_load(settings *s, const char *path);

#endif
