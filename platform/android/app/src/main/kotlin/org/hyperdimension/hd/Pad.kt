package org.hyperdimension.hd

/** Commandes de la manette d'origine, dans l'ordre de PAD_NAMES (platform/sdl/controls.c). */
enum class Pad(val label: String) {
    UP("haut"), DOWN("bas"), LEFT("gauche"), RIGHT("droite"), A("A"), B("B"), X("X"), Y("Y"), L("L"), R("R"), START("Start"), SELECT("Select");

    val bit get() = 1 shl ordinal
}
