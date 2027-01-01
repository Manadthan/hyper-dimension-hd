package org.hyperdimension.hd

import android.view.InputDevice
import android.view.KeyEvent

object Keys {
    /** Certaines manettes n'ont pas d'autre bouton Select que « retour » : il reste alors au jeu. */
    fun isSelect(device: InputDevice?) = device != null && device.supportsSource(InputDevice.SOURCE_GAMEPAD) &&
        !device.hasKeys(KeyEvent.KEYCODE_BUTTON_SELECT)[0]

    /** Une vraie manette est là. Un capteur d'empreintes peut se dire manette : on demande aussi un bouton A et un stick. */
    fun padPresent() = InputDevice.getDeviceIds().any { id ->
        val device = InputDevice.getDevice(id)
        device != null && !device.isVirtual && device.supportsSource(InputDevice.SOURCE_JOYSTICK) && device.hasKeys(KeyEvent.KEYCODE_BUTTON_A)[0]
    }
}
