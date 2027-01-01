package org.hyperdimension.hd

import kotlin.math.cos
import kotlin.math.sin
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class TouchLayoutTest {
    private class Screen(val width: Float, val height: Float, val density: Float)

    /* Retroid Pocket 6, téléphone allongé, petit écran, tablette. */
    private val screens = listOf(Screen(1920f, 1080f, 2.5f), Screen(2400f, 1080f, 2.75f), Screen(1280f, 720f, 2.5f), Screen(2560f, 1600f, 2f))

    private fun each(check: (TouchLayout, Screen) -> Unit) = screens.forEach { check(TouchLayout(it.width, it.height, it.density), it) }

    @Test fun everythingIsOnTheScreen() = each { layout, screen ->
        for (disc in layout.buttons.values + layout.cross + layout.menu) {
            assertTrue(disc.x - disc.radius >= 0 && disc.x + disc.radius <= screen.width)
            assertTrue(disc.y - disc.radius >= 0 && disc.y + disc.radius <= screen.height)
        }
    }

    @Test fun nothingOverlaps() = each { layout, _ ->
        val discs = layout.buttons.values + layout.cross + layout.menu
        for (one in discs) for (other in discs)
            assertTrue(one === other || one.distance(other.x, other.y) > one.radius + other.radius)
    }

    @Test fun centreOfAButtonPressesItAlone() = each { layout, _ ->
        for ((pad, disc) in layout.buttons) {
            assertEquals(pad.bit, layout.buttonsAt(disc.x, disc.y))
            assertTrue(!layout.onCross(disc.x, disc.y) && !layout.onMenu(disc.x, disc.y))
        }
        assertEquals(0, layout.buttonsAt(layout.cross.x, layout.cross.y))
    }

    @Test fun betweenTwoButtonsPressesBoth() = each { layout, _ ->
        val a = layout.buttons.getValue(Pad.A)
        val b = layout.buttons.getValue(Pad.B)
        assertEquals(Pad.A.bit or Pad.B.bit, layout.buttonsAt((a.x + b.x) / 2, (a.y + b.y) / 2))
    }

    @Test fun eightDirections() = each { layout, _ ->
        val up = Pad.UP.bit; val down = Pad.DOWN.bit; val left = Pad.LEFT.bit; val right = Pad.RIGHT.bit
        val wanted = listOf(right, right or down, down, down or left, left, left or up, up, up or right)
        for (degrees in 0 until 360) {
            if (degrees % 45 in 21..24) continue       // limite entre deux directions
            val angle = Math.toRadians(degrees.toDouble())
            for (distance in listOf(0.3, 1.0, 3.0))
                assertEquals(wanted[(degrees + 22) / 45 % 8], layout.directions(
                    layout.cross.x + (cos(angle) * distance * layout.cross.radius).toFloat(), layout.cross.y + (sin(angle) * distance * layout.cross.radius).toFloat()))
        }
        assertEquals(0, layout.directions(layout.cross.x, layout.cross.y))
    }

    @Test fun names() {
        val origin = "11,12,13,14,1,0,3,2,9,10,6,4,8,9"
        assertEquals("bouton de droite", ButtonNames.of(origin, Pad.A))
        assertEquals("L1, L2", ButtonNames.of(origin, Pad.L))
        assertEquals("bouton n° 20, L2, R2", ButtonNames.of("11,12,13,14,20,0,3,2,9,10,6,4,4,4", Pad.A))
    }
}
