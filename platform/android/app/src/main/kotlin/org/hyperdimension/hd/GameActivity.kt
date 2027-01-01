package org.hyperdimension.hd

import android.hardware.input.InputManager
import android.os.Bundle
import android.view.KeyEvent
import android.view.View
import android.view.ViewGroup
import android.widget.TextView
import org.libsdl.app.SDLActivity

/** La partie. SDL tient l'écran, le son et les manettes ; le bouton retour ouvre un menu, et met en pause. */
class GameActivity : SDLActivity(), InputManager.InputDeviceListener {
    private lateinit var settings: Settings
    private lateinit var touch: TouchView
    private var menu: Menu? = null

    override fun onCreate(saved: Bundle?) {
        settings = Settings(this)
        super.onCreate(saved)
        touch = TouchView(this, ::menuOpen)
        addContentView(touch, ViewGroup.LayoutParams(ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT))
        touchShow()
        getSystemService(InputManager::class.java).registerInputDeviceListener(this, null)
    }

    /* Ordre de jni/main.c. */
    override fun getArguments() = arrayOf(settings.rom.path, if (settings.square) "carre" else "tele", settings.volume.toString(), settings.buttons, settings.graphics.code,
        if (settings.wide) "large" else "4/3", if (settings.forms) "oui" else "non")

    /* SDL garde toutes les touches pour le jeu : le bouton retour est pris avant lui. */
    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.keyCode != KeyEvent.KEYCODE_BACK || Keys.isSelect(event.device)) return super.dispatchKeyEvent(event)
        if (event.action == KeyEvent.ACTION_UP && !event.isCanceled) menuOpen()
        return true
    }

    override fun onDestroy() {
        getSystemService(InputManager::class.java).unregisterInputDeviceListener(this)
        menu?.dismiss()
        super.onDestroy()
    }

    /* --- Commandes tactiles */

    override fun onInputDeviceAdded(id: Int) = touchShow()
    override fun onInputDeviceRemoved(id: Int) = touchShow()
    override fun onInputDeviceChanged(id: Int) = touchShow()

    private fun touchShow() {
        val wanted = when (settings.touch) {
            TouchMode.AUTO -> !Keys.padPresent()
            TouchMode.ALWAYS -> true
            TouchMode.NEVER -> false
        }
        touch.visibility = if (wanted) View.VISIBLE else View.GONE
    }

    /* --- Menu */

    private fun menuOpen() {
        if (menu != null || isFinishing) return
        touch.release()
        Native.ask(Native.PAUSE, 1)
        menu = Menu().apply {
            setOnDismissListener { menu = null; Native.ask(Native.PAUSE, 0) }
            show()
        }
    }

    private inner class Menu : PadDialog(this@GameActivity) {
        init {
            row(context.getString(R.string.reprendre)) { dismiss() }
            settings.rows(context, Native::ask, ::touchShow).forEach(::row)
            row(context.getString(R.string.boutons)) { ButtonsDialog(context, settings).show() }
            row(context.getString(R.string.recommencer)) { Native.ask(Native.RESTART, 0); dismiss() }
            row(context.getString(R.string.quitter)) { Native.ask(Native.QUIT, 0); dismiss() }
            row(TextView(context).apply { text = Native.report().ifEmpty { getString(R.string.mesures) } })
        }
    }
}
