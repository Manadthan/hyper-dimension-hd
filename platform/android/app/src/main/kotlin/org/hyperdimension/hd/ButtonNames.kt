package org.hyperdimension.hd

/** Noms des boutons choisis, d'après le texte de controls_write : douze boutons de SDL, puis la commande de chaque gâchette. */
object ButtonNames {
    /* Par leur place : leur nom change d'une manette à l'autre. Ordre de SDL_GamepadButton. */
    private val NAMES = listOf("bouton du bas", "bouton de droite", "bouton de gauche", "bouton du haut", "Select", "Guide", "Start", "stick gauche enfoncé",
        "stick droit enfoncé", "L1", "R1", "croix haut", "croix bas", "croix gauche", "croix droite")
    private val TRIGGERS = listOf("L2", "R2")

    fun of(text: String, pad: Pad): String {
        val values = text.split(',').map { it.toInt() }
        val button = values[pad.ordinal]
        val triggers = TRIGGERS.filterIndexed { i, _ -> values[Pad.entries.size + i] == pad.ordinal }
        return (listOf(NAMES.getOrElse(button) { "bouton n° $button" }) + triggers).joinToString(", ")
    }
}
