package org.hyperdimension.hd

import android.content.Context
import android.view.KeyEvent
import android.widget.Button

/** Choix des boutons : on prend une commande du jeu, puis on appuie sur le bouton voulu. Le choix est fait et gardé par jni/main.c. */
class ButtonsDialog(context: Context, private val settings: Settings) : PadDialog(context) {
    private val rows = mutableMapOf<Pad, Button>()
    private var waiting: Pad? = null
    private var captures = 0
    private var shown = ""
    private val held = mutableSetOf<Int>()             // touches gardées pour le choix : leur relâchement ne doit rien commander ici

    init {
        for (pad in Pad.entries.drop(CROSS)) rows[pad] = row("") { wait(pad) }
        row(context.getString(R.string.boutons_echanger)) { Native.ask(Native.SWAP, 0) }
        row(context.getString(R.string.boutons_origine)) { Native.ask(Native.DEFAULT, 0) }
        row(context.getString(R.string.fermer)) { dismiss() }
        setOnDismissListener { stop() }
        column.post(object : Runnable {                // la partie répond depuis un autre fil
            override fun run() {
                refresh()
                if (isShowing) column.postDelayed(this, 50)
            }
        })
    }

    private fun wait(pad: Pad) {
        captures = Native.captures()
        waiting = pad
        shown = ""
        Native.ask(Native.CAPTURE, pad.ordinal)
    }

    private fun stop() {
        waiting = null
        shown = ""
        Native.ask(Native.CAPTURE, -1)
    }

    private fun refresh() {
        if (waiting != null && Native.captures() != captures) {
            waiting = null
            shown = ""
        }
        val now = Native.buttons()
        if (now == shown || now.isEmpty()) return
        shown = now
        settings.buttons = now
        for ((pad, button) in rows)
            button.text = if (pad == waiting) context.getString(R.string.boutons_attente, pad.label) else "${pad.label} : ${ButtonNames.of(now, pad)}"
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        val key = event.keyCode
        val asked = waiting != null && (key != KeyEvent.KEYCODE_BACK || Keys.isSelect(event.device))
        if (asked || key in held) {
            tell(event)
            if (event.action == KeyEvent.ACTION_DOWN) held += key else held -= key
            return true
        }
        if (waiting != null) {                         // « retour » renonce au choix, sans fermer la liste
            if (event.action == KeyEvent.ACTION_UP) stop()
            return true
        }
        return super.dispatchKeyEvent(event)
    }

    private companion object { const val CROSS = 4 }
}
