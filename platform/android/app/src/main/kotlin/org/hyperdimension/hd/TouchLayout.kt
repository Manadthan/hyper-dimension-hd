package org.hyperdimension.hd

import kotlin.math.abs
import kotlin.math.hypot
import kotlin.math.min

/**
 * Place des commandes tactiles, et ce que touche un doigt. Croix et Select à gauche, A B X Y et Start à droite, L et R en haut.
 * `density` : pixels par dp. `left` et `right` : bords pris par une encoche.
 */
class TouchLayout(width: Float, height: Float, density: Float, left: Float = 0f, right: Float = 0f) {
    class Disc(val x: Float, val y: Float, val radius: Float) {
        fun distance(px: Float, py: Float) = hypot(px - x, py - y)
    }

    private val unit = min(density, height / 360)      // un écran bas resserre tout
    private val west = left + 100 * unit
    private val east = width - right - 110 * unit
    private val middle = height * 0.55f

    val cross = Disc(west, middle, 78 * unit)
    val buttons: Map<Pad, Disc> = mapOf(
        Pad.X to Disc(east, middle - 54 * unit, 31 * unit),
        Pad.B to Disc(east, middle + 54 * unit, 31 * unit),
        Pad.Y to Disc(east - 54 * unit, middle, 31 * unit),
        Pad.A to Disc(east + 54 * unit, middle, 31 * unit),
        Pad.L to Disc(west, 42 * unit, 30 * unit),
        Pad.R to Disc(east, 42 * unit, 30 * unit),
        Pad.SELECT to Disc(west, height - 30 * unit, 22 * unit),
        Pad.START to Disc(east, height - 30 * unit, 22 * unit),
    )
    val menu = Disc(width / 2, height - 26 * unit, 18 * unit)

    fun onMenu(x: Float, y: Float) = menu.distance(x, y) < menu.radius * REACH
    fun onCross(x: Float, y: Float) = cross.distance(x, y) < cross.radius * REACH

    /** Boutons sous un doigt : deux s'il est entre deux. */
    fun buttonsAt(x: Float, y: Float) = buttons.entries.sumOf { (pad, disc) -> if (disc.distance(x, y) < disc.radius * REACH) pad.bit else 0 }

    /** Directions d'un doigt posé sur la croix, même s'il en est sorti depuis. Huit directions égales, rien au centre. */
    fun directions(x: Float, y: Float): Int {
        val dx = x - cross.x
        val dy = y - cross.y
        if (hypot(dx, dy) < cross.radius * 0.22f) return 0
        val across = if (abs(dx) < abs(dy) * SECTOR) 0 else if (dx < 0) Pad.LEFT.bit else Pad.RIGHT.bit
        val along = if (abs(dy) < abs(dx) * SECTOR) 0 else if (dy < 0) Pad.UP.bit else Pad.DOWN.bit
        return across or along
    }

    private companion object {
        const val REACH = 1.35f        // un doigt est moins précis que le dessin
        const val SECTOR = 0.4142f     // tangente de 22,5 degrés
    }
}
