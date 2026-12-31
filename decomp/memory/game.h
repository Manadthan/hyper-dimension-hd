/* Adresses des variables du jeu employées par le code reconstruit.
 *
 * Les noms sont des noms de travail, déduits du code et des observations (docs/gameplay.md) : ce ne sont pas des symboles
 * d'origine. Une variable au rôle encore inconnu garde son adresse dans le code.
 */
#ifndef HD_GAME_H
#define HD_GAME_H

#include <stdint.h>

/* Structure d'un combattant : 256 octets en $3100 et $3200. */
enum { PLAYER_1 = 0x3100, PLAYER_2 = 0x3200 };

enum {
    FT_CHARACTER = 0x00,
    FT_SCREEN_X = 0x02,        /* 8.8 : la position entière est en +$03 */
    FT_SCREEN_Y = 0x06,
    FT_IMAGE = 0x0A,
    FT_IMAGE_SHOWN = 0x0C,
    FT_DRAW_X = 0x0E,
    FT_DRAW_Y = 0x10,
    FT_FACING = 0x12,          /* bit 6 : regarde à gauche */
    FT_DRAW_FLIP = 0x14,
    FT_SPRITE_PALETTE = 0x15,  /* attributs des sprites : palette dans les bits 1 à 3 */
    FT_HOVER_TIME = 0x16,
    FT_PALETTE = 0x17,
    FT_ANIMATIONS = 0x19,      /* adresse sur 24 bits de la table des animations */
    FT_X = 0x1F,               /* 24 bits : fraction sur 8 bits, position sur 16 */
    FT_X_INT = 0x20,
    FT_Y = 0x22,
    FT_Y_INT = 0x23,
    FT_FLAGS_25 = 0x25,        /* bit 7 : attaque active ; 3 : coup reçu ; 2 : ce coup vient d'un projectile */
    FT_FLAGS_26 = 0x26,        /* bit 0 : coup bloqué ; 2 : état nouveau ; 4 : ordinateur ; 5 : enchaînable */
    FT_FLAGS_27 = 0x27,
    FT_FLAGS_28 = 0x28,
    FT_COMMAND = 0x30,         /* numéro de la dernière manipulation examinée */
    FT_JUMP_ATTACKS = 0x31,    /* attaques déjà faites pendant ce saut */
    FT_NO_THROW_TIME = 0x32,   /* trames pendant lesquelles l'ordinateur ne tente pas de prise */
    FT_LANDING_SPEED = 0x33,
    FT_COMMAND_DELAY = 0x35,   /* trames avant qu'une technique puisse resservir */
    FT_STATE = 0x40,
    FT_ANIMATION_SET = 0x41,
    FT_STATE_TIME = 0x44,
    FT_PHASE = 0x46,
    FT_FRAME_TIME = 0x4A,
    FT_SITUATION = 0x4C,
    FT_COMMAND_LIST = 0x4F,    /* 24 bits */
    FT_LEVEL = 0x52,           /* ordinateur : niveau, de 0 à 3 */
    FT_AI_FLAGS = 0x53,        /* bit 7 : une action est en cours */
    FT_AI_ACTION = 0x54,
    FT_AI_OBJECT_TIME = 0x56,  /* trames depuis la dernière réaction à un projectile */
    FT_AI_CHOICE_TIME = 0x57,
    FT_AI_IDLE_TIME = 0x58,
    FT_AI_CALM_TIME = 0x59,
    FT_STATE_COUNT = 0x5A,     /* ordinateur : étape de l'action ; un changement d'état mène à la suivante */
    FT_AI_WAITED = 0x5B,       /* écrit par les étapes, jamais relu */
    FT_AI_STEP_TIME = 0x5C,    /* mot : trames passées dans l'action */
    FT_KI = 0x60,
    FT_KI_MAX = 0x62,
    FT_KI_SHOWN = 0x64,
    FT_STUN = 0x68,
    FT_ATTACK_BONUS = 0x6A,
    FT_DEFENSE_BONUS = 0x6B,
    FT_SOUNDS_DONE = 0x6C,     /* rang du prochain son de l'animation, puis des voix, objets et rayons */
    FT_VOICES_DONE = 0x6D,
    FT_OBJECTS_DONE = 0x6E,
    FT_BEAMS_DONE = 0x6F,
    FT_KO_TIME = 0x70,
    FT_DAMAGE = 0x78,
    FT_WAKE_TIME = 0x7A,       /* comme +$32, écrit en se relevant */
    FT_JUGGLES = 0x7B,         /* coups reçus en l'air dans l'état $1E */
    FT_SPEED_X = 0x7C,         /* 8.8 signé */
    FT_SPEED_Y = 0x7E,
    FT_COMMAND_SPEED_X = 0x80, /* vitesse au moment où la technique a commencé */
    FT_COMMAND_SPEED_Y = 0x82,
    FT_GRAVITY = 0x86,
    FT_RECOIL_X = 0x88,
    FT_RECOIL_Y = 0x8A,
    FT_RECOIL_X_TIME = 0x8C,
    FT_RECOIL_Y_TIME = 0x8E,
    FT_GRAPHICS = 0x90,
    FT_HIT_STATE = 0x92,
    FT_HIT_PHASE = 0x93,
    FT_LATE_CHARGE = 0x94,     /* trames où un coup simple peut encore devenir une charge, puis une prise */
    FT_LATE_COMMAND = 0x95,
    FT_CONTACTS = 0x96,        /* mot : le bit 7 de +$97 indique que les corps se touchent */
    FT_BOXES = 0xA0,
    FT_NEW_RAW = 0xE8,         /* boutons nouveaux, puis les mêmes orientés selon le côté regardé */
    FT_NEW = 0xEA,
    FT_HELD_RAW = 0xEC,
    FT_HELD = 0xEE,
    FT_WORK_0 = 0xF0,          /* seize octets dont le rôle change avec chaque état */
    FT_WORK_1 = 0xF1,
    FT_WORK_2 = 0xF2,
    FT_WORK_3 = 0xF3,
    FT_WORK_4 = 0xF4,
    FT_WORK_5 = 0xF5,
    FT_WORK_6 = 0xF6,
    FT_WORK_7 = 0xF7,
    FT_WORK_8 = 0xF8,
    FT_WORK_9 = 0xF9,
    FT_WORK_A = 0xFA,
    FT_WORK_B = 0xFB,
    FT_WORK_C = 0xFC,
    FT_WORK_D = 0xFD,
    FT_WORK_E = 0xFE,
    FT_WORK_F = 0xFF
};

/* Projectiles et effets : 10 places de 16 octets, alternées entre les deux combattants ($3300 et $3310 à l'origine). */
enum {
    OBJECTS = 0x3300,
    OBJECTS_END = 0x33A0,
    OBJECT_SIZE = 0x10,
    OB_TYPE = 0x00,            /* bits 0 à 3 : famille ; 4 et 5 : force ; 6 : touche ; 7 : actif */
    OB_NUMBER = 0x01,
    OB_IMAGE = 0x02,
    OB_TILES = 0x03,
    OB_FLAGS = 0x04,           /* attributs des sprites ; bit 6 : retourné */
    OB_X = 0x06,
    OB_Y = 0x09,
    OB_TIME = 0x0B,
    OB_SPEED_X = 0x0C,
    OB_SPEED_Y = 0x0E
};

/* Variables de la I-RAM, partagées par les deux processeurs. */
enum {
    I_ARGUMENT = 0x3000,       /* arguments des commandes, puis page directe du SA-1 */
    I_OAM = 0x33C0,            /* sprites, copiés à chaque trame : 4 octets chacun, puis la table haute */
    I_OAM_NEXT = 0x3024,       /* prochaine place libre dans la table des sprites */
    I_OAM_END = 0x35C0,
    I_BOXES_1 = 0x3080,        /* rectangles comparés : x1, x2, y1, y2, deux par côté */
    I_BOXES_2 = 0x3088,
    I_STAGE = 0x30A6,
    I_FLIGHT = 0x30A8,
    I_CAMERA_X = 0x30AA,       /* copies de G_CAMERA_X et G_CAMERA_Y */
    I_CAMERA_X_INT = 0x30AB,
    I_CAMERA_Y_INT = 0x30AE,
    I_FLAGS = 0x30B0,          /* bit 0 : joueur 2 devant ; 1 : fin du round ; 6 : deux coups simultanés */
    I_FREEZE = 0x30B2,         /* arrêt sur image après un coup : bit 7 et type, puis durée en I_FREEZE_TIME */
    I_FREEZE_TIME = 0x30B3,
    I_SOUND = 0x30B9,          /* son demandé ; bit 7 : aucun */
    I_BEAM_1 = 0x30BA,         /* rayons : 16 octets par combattant */
    I_BEAM_2 = 0x30CA,
    I_PAUSE = 0x30DE,
    I_OVERLAP = 0x30DC         /* paire de rectangles qui se touche, de 0 à 3 */
};

/* Zone de 16 octets du rayon d'un combattant : sorte, puis un ou deux points et une épaisseur, selon la sorte. */
enum { BM_X = 2, BM_Y = 4, BM_X2 = 6, BM_Y2 = 8, BM_SIZE = 0x0A };

static inline uint32_t beam_of(uint16_t fighter) { return fighter == PLAYER_1 ? I_BEAM_1 : I_BEAM_2; }

/* Copies en mémoire de registres d'affichage, envoyées à chaque interruption. */
enum {
    P_INIDISP = 0x0506,
    P_OBJSEL = 0x0508,
    P_BGMODE = 0x0509,
    P_MOSAIC = 0x050A,
    P_BG1SC = 0x050B,
    P_BG2SC = 0x050C,
    P_BG3SC = 0x050D,
    P_BG12NBA = 0x050F,
    P_BG34NBA = 0x0510,
    P_W12SEL = 0x0511,
    P_W34SEL = 0x0512,
    P_WOBJSEL = 0x0513,
    P_WH0 = 0x0514,
    P_WH1 = 0x0515,
    P_WH2 = 0x0516,
    P_TM = 0x0518,
    P_TS = 0x0519,
    P_TMW = 0x051A,
    P_CGWSEL = 0x051C,
    P_CGADSUB = 0x051D,
    P_COLDATA = 0x051E,        /* trois octets : bleu, vert, rouge */
    P_SETINI = 0x0521,
    P_NMITIMEN = 0x0522,
    P_HDMA = 0x0524,           /* canaux HDMA en marche */
    P_HDMA_SENT = 0x0528       /* ceux de la dernière trame complète */
};

/* Variables communes. */
enum {
    G_WINDOW = 0x6002,         /* BW-RAM. Trames accordées à chaque étape d'une manipulation, réglage courant */
    G_WINDOW_WIDE = 0x6006,
    G_CHARGE_TIME = 0x600A,    /* durée d'une direction à tenir */
    G_HISTORY_1 = 0x600C,      /* prochaine place des historiques de 240 trames */
    G_HISTORY_2 = 0x600E,
    G_HISTORY_HELD = 0x6010,
    G_HISTORY_NEW = 0x63D0,
    G_RANDOM = 0x62,
    G_NEW_PADS = 0x70,         /* deux mots, comme G_HELD_PADS */
    G_HELD_PADS = 0x6C,
    /* Combattant dont l'historique est lu, fixé par les recherches de manipulation. Les déplacements s'en servent aussi pour
     * le bord de l'image, et la détection du double appui ($0D:FE97) le lit sans le fixer : sa valeur doit donc survivre. */
    G_HISTORY_FIGHTER = 0x1C,
    G_MODE = 0x32,             /* bit 7 : en préparation */
    G_PREVIOUS_MODE = 0x33,
    G_FRAME_MODE = 0x36,       /* mode dont la routine de trame est appelée : G_MODE, une fois le mode prêt */
    G_FRAME_BUSY = 0x3E,       /* non nul : la trame précédente n'est pas finie */
    G_SOUND_BUSY = 0xDF,
    G_FIGHT_STEP = 0x37,
    G_FRAME = 0x74,
    G_SCROLLS = 0x7A,          /* six mots : X et Y de chacun des trois plans */
    G_SCROLL_Y = 0x7C,
    G_SCROLL_Y_2 = 0x80,
    G_TRANSFERS = 0x8A,        /* un bit par transfert à faire à la prochaine interruption d'affichage */
    G_DECODED_SIZE = 0xBB,
    G_DIGITS = 0x10,           /* chiffres d'un nombre, unités d'abord */
    G_TEXT_COLOR = 0xB3,       /* attributs ajoutés aux caractères */
    G_TEXT_FLIP = 0xB5,
    G_SHAKE = 0xE3,
    G_PALETTES = 0x0100,
    G_LAUNCHED = 0x0500,       /* $0200 moins ce mot donne la place du combattant projeté hors du décor */
    G_LAUNCH_WAY = 0x0502,     /* bit 6 : vers la gauche ; bit 7 : vers le haut */
    /* Répétition des boutons tenus : trois compteurs et un délai par joueur. */
    G_REPEAT_TIMES_1 = 0x0546,
    G_REPEAT_1 = 0x0549,
    G_REPEAT_TIMES_2 = 0x054A,
    G_REPEAT_2 = 0x054D,
    G_STAGE = 0x054E,
    G_NEXT_STAGE = 0x0550,
    G_FLIGHT = 0x0552,         /* non nul : combat en vol */
    G_CAMERA_X_REST = 0x056E,
    G_CAMERA_X = 0x0570,       /* 24 bits, comme FT_X */
    G_CAMERA_X_INT = 0x0571,
    G_CAMERA_Y = 0x0573,
    G_CAMERA_Y_INT = 0x0574,
    G_FADE_LEVEL = 0x0584,     /* luminosité des couleurs pendant un fondu, de 0 à 16 */
    G_BRIGHTNESS = 0x0580,     /* deux octets nuls quand le fondu au noir est fini */
    G_CIRCUIT = 0xDD,          /* suite de décors du combat, puis numéro du décor */
    G_UPLOAD_LATER = 0x8C,     /* non nul : les tuiles vont dans un tampon en $7F au lieu de la VRAM */
    G_FADE_STEP = 0x1A01,      /* niveau des fondus de menu, de 0 à 15 */
    G_SPEED_LINES = 0x1600,    /* compteur des bandes de vitesse */
    G_GAME_TYPE = 0x1A02,      /* 0 : histoire ; 3 : entraînement */
    G_DEMO = 0x1B15,
    G_DECODED = 0x7E8000
};

#endif
