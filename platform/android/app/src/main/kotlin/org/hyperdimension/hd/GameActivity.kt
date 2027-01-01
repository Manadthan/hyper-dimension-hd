package org.hyperdimension.hd

import android.app.AlertDialog
import android.os.Bundle
import android.view.InputDevice
import android.view.KeyEvent
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import org.libsdl.app.SDLActivity

/** La partie. SDL tient l'écran, le son et les manettes ; le bouton retour ouvre un menu, et met en pause. */
class GameActivity : SDLActivity() {
    private lateinit var settings: Settings
    private var menu: AlertDialog? = null

    override fun onCreate(saved: Bundle?) {
        settings = Settings(this)
        super.onCreate(saved)
    }

    /* Ordre de jni/main.c. */
    override fun getArguments() = arrayOf(
        settings.rom.path, if (settings.square) "carre" else "tele", settings.volume.toString(), if (settings.swapped) "echange" else "origine")

    /* SDL garde toutes les touches pour le jeu : le bouton retour est pris avant lui. */
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.keyCode != KeyEvent.KEYCODE_BACK || isSelect(event.device)) return super.dispatchKeyEvent(event)
        if (event.action == KeyEvent.ACTION_UP && !event.isCanceled) menuOpen()
        return true
    }

    /** Certaines manettes n'ont pas d'autre bouton Select que « retour » : il reste alors au jeu. */
    private fun isSelect(device: InputDevice?) = device != null && device.supportsSource(InputDevice.SOURCE_GAMEPAD) &&
        !device.hasKeys(KeyEvent.KEYCODE_BUTTON_SELECT)[0]

    override fun onDestroy() {
        menu?.dismiss()
        super.onDestroy()
    }

    private fun menuOpen() {
        if (menu != null || isFinishing) return
        Native.ask(Native.PAUSE, 1)
        val column = LinearLayout(this).apply { orientation = LinearLayout.VERTICAL; setPadding(32, 16, 32, 16) }
        fun entry(text: Int, action: () -> Unit) = column.addView(Button(this).apply {
            setText(text)
            isAllCaps = false
            setOnClickListener { action(); menu?.dismiss() }
        })
        entry(R.string.reprendre) { }
        settings.buttons(Native::ask).forEach(column::addView)
        entry(R.string.recommencer) { Native.ask(Native.RESTART, 0) }
        entry(R.string.quitter) { Native.ask(Native.QUIT, 0) }
        column.addView(TextView(this).apply { text = Native.report().ifEmpty { getString(R.string.mesures) } })
        menu = AlertDialog.Builder(this).setView(ScrollView(this).apply { addView(column) }).create().apply {
            setOnDismissListener { menu = null; Native.ask(Native.PAUSE, 0) }
            show()
        }
        column.getChildAt(0).requestFocus()
    }
}
