package org.hyperdimension.hd

/** Fonctions de jni/main.c. */
object Native {
    /* Demandes à la partie en cours, dans l'ordre de main.c. */
    const val PAUSE = 0
    const val RESTART = 1
    const val SHAPE = 2
    const val VOLUME = 3
    const val SWAP = 4
    const val QUIT = 5
    const val TOUCH = 6
    const val CAPTURE = 7
    const val DEFAULT = 8
    const val GRAPHICS = 9
    const val WIDE = 10
    const val FORMS = 11

    init {
        System.loadLibrary("SDL3")
        System.loadLibrary("main")
    }

    external fun ask(what: Int, value: Int)
    external fun report(): String
    external fun buttons(): String
    external fun captures(): Int

    /** Place de la ROM dans le contenu d'un fichier, ou -1 si ce n'est pas la version attendue. */
    external fun romHeader(file: ByteArray): Int
}
