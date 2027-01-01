package org.hyperdimension.hd

import android.app.Dialog
import android.content.Context
import android.view.KeyEvent
import android.view.MotionEvent
import android.view.View
import android.view.ViewGroup
import android.view.Window
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import org.libsdl.app.SDLControllerManager

/**
 * Fenêtre ouverte pendant une partie, qui se parcourt à la manette. SDL continue d'y recevoir la manette : sans cela, un bouton tenu à l'ouverture
 * et relâché ici resterait appuyé dans le jeu.
 */
open class PadDialog(context: Context) : Dialog(context) {
    protected val column = LinearLayout(context).apply { orientation = LinearLayout.VERTICAL; setPadding(32, 16, 32, 16) }

    init {
        requestWindowFeature(Window.FEATURE_NO_TITLE)
        setContentView(ScrollView(context).apply { addView(column) })
        window?.setLayout((440 * context.resources.displayMetrics.density).toInt(), ViewGroup.LayoutParams.WRAP_CONTENT)
    }

    protected fun row(text: String, action: () -> Unit): Button {
        val button = Button(context).apply { this.text = text; isAllCaps = false; setOnClickListener { action() } }
        column.addView(button)
        return button
    }

    protected fun row(view: View) = column.addView(view)

    override fun onStart() {
        super.onStart()
        column.getChildAt(0).requestFocus()
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        tell(event)
        return super.dispatchKeyEvent(event)
    }

    override fun dispatchGenericMotionEvent(event: MotionEvent): Boolean {
        if (SDLControllerManager.isDeviceSDLJoystick(event.deviceId)) SDLControllerManager.handleJoystickMotionEvent(event)
        return super.dispatchGenericMotionEvent(event)
    }

    /* Android ajoute ses propres touches à celles d'une manette, par exemple « retour » pour B : elles ne viennent pas d'elle. */
    protected fun tell(event: KeyEvent) {
        if (event.flags and KeyEvent.FLAG_FALLBACK != 0 || event.repeatCount != 0 || !SDLControllerManager.isDeviceSDLJoystick(event.deviceId)) return
        if (event.action == KeyEvent.ACTION_DOWN) SDLControllerManager.onNativePadDown(event.deviceId, event.keyCode, event.scanCode)
        else SDLControllerManager.onNativePadUp(event.deviceId, event.keyCode, event.scanCode)
    }
}
