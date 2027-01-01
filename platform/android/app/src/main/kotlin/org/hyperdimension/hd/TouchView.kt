package org.hyperdimension.hd

import android.annotation.SuppressLint
import android.content.Context
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.os.Build
import android.view.MotionEvent
import android.view.View

/** Commandes dessinées par-dessus l'image. N'envoie au jeu que les changements. */
@SuppressLint("ViewConstructor")
class TouchView(context: Context, private val menu: () -> Unit) : View(context) {
    private var layout: TouchLayout? = null
    private val onCross = mutableSetOf<Int>()          // doigts posés sur la croix : ils y restent jusqu'à ce qu'ils se lèvent
    private var pressed = 0
    private val fill = Paint(Paint.ANTI_ALIAS_FLAG)
    private val line = Paint(Paint.ANTI_ALIAS_FLAG).apply { style = Paint.Style.STROKE; color = Color.argb(170, 255, 255, 255) }
    private val text = Paint(Paint.ANTI_ALIAS_FLAG).apply { textAlign = Paint.Align.CENTER; color = Color.argb(230, 255, 255, 255) }

    override fun onSizeChanged(width: Int, height: Int, oldWidth: Int, oldHeight: Int) {
        val notch = if (Build.VERSION.SDK_INT >= 28) rootWindowInsets?.displayCutout else null
        val left = if (notch != null && Build.VERSION.SDK_INT >= 28) notch.safeInsetLeft else 0
        val right = if (notch != null && Build.VERSION.SDK_INT >= 28) notch.safeInsetRight else 0
        val made = TouchLayout(width.toFloat(), height.toFloat(), resources.displayMetrics.density, left.toFloat(), right.toFloat())
        layout = made
        line.strokeWidth = resources.displayMetrics.density * 1.5f
        /* Un pouce qui glisse depuis le bord ne doit pas être pris pour le geste « retour ». */
        if (Build.VERSION.SDK_INT >= 29) {
            val top = (made.cross.y - made.cross.radius).toInt()
            val bottom = (made.cross.y + made.cross.radius).toInt()
            systemGestureExclusionRects = listOf(Rect(0, top, width / 4, bottom), Rect(width * 3 / 4, top, width, bottom))
        }
    }

    /** Lève tous les doigts : le menu s'ouvre, ou les commandes disparaissent. */
    fun release() {
        onCross.clear()
        send(0)
    }

    override fun onVisibilityChanged(changed: View, visibility: Int) {
        super.onVisibilityChanged(changed, visibility)
        if (visibility != VISIBLE && layout != null) release()
    }

    @SuppressLint("ClickableViewAccessibility")
    override fun onTouchEvent(event: MotionEvent): Boolean {
        val layout = layout ?: return false
        val index = event.actionIndex
        when (event.actionMasked) {
            MotionEvent.ACTION_DOWN, MotionEvent.ACTION_POINTER_DOWN -> {
                if (layout.onMenu(event.getX(index), event.getY(index))) {
                    release()
                    menu()
                    return true
                }
                if (layout.onCross(event.getX(index), event.getY(index))) onCross += event.getPointerId(index)
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                release()
                return true
            }
        }
        var state = 0
        for (i in 0 until event.pointerCount) {
            if (event.actionMasked == MotionEvent.ACTION_POINTER_UP && i == index) continue
            val x = event.getX(i)
            val y = event.getY(i)
            state = state or if (event.getPointerId(i) in onCross) layout.directions(x, y) else layout.buttonsAt(x, y)
        }
        if (event.actionMasked == MotionEvent.ACTION_POINTER_UP) onCross -= event.getPointerId(index)
        send(state)
        return true
    }

    private fun send(state: Int) {
        if (state == pressed) return
        pressed = state
        Native.ask(Native.TOUCH, state)
        invalidate()
    }

    override fun onDraw(canvas: Canvas) {
        val layout = layout ?: return
        disc(canvas, layout.cross, false, "")
        for ((pad, x, y) in listOf(Triple(Pad.LEFT, -1, 0), Triple(Pad.RIGHT, 1, 0), Triple(Pad.UP, 0, -1), Triple(Pad.DOWN, 0, 1))) {
            val arm = TouchLayout.Disc(layout.cross.x + x * layout.cross.radius * 0.62f, layout.cross.y + y * layout.cross.radius * 0.62f, layout.cross.radius * 0.28f)
            disc(canvas, arm, pressed and pad.bit != 0, "")
        }
        for ((pad, place) in layout.buttons) disc(canvas, place, pressed and pad.bit != 0, pad.label)
        disc(canvas, layout.menu, false, "≡")
    }

    private fun disc(canvas: Canvas, disc: TouchLayout.Disc, held: Boolean, label: String) {
        fill.color = if (held) Color.argb(170, 255, 154, 31) else Color.argb(80, 0, 0, 0)     // sombre : lisible aussi sur un décor clair
        canvas.drawCircle(disc.x, disc.y, disc.radius, fill)
        canvas.drawCircle(disc.x, disc.y, disc.radius, line)
        text.textSize = disc.radius * if (label.length > 1) 0.6f else 0.95f
        canvas.drawText(label, disc.x, disc.y - (text.ascent() + text.descent()) / 2, text)
    }
}
