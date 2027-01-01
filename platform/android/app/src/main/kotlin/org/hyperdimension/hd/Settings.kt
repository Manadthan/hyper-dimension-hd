package org.hyperdimension.hd

import android.content.Context
import android.widget.Button
import java.io.File

/** Réglages gardés d'une partie à l'autre, et place de la ROM copiée. Écrits aussitôt. */
class Settings(private val context: Context) {
    private val saved = context.getSharedPreferences("reglages", Context.MODE_PRIVATE)

    /** Hors de ce qu'Android sauvegarde en ligne. */
    val rom = File(context.noBackupFilesDir, "rom.sfc")

    var square: Boolean
        get() = saved.getBoolean("carre", false)
        set(value) { saved.edit().putBoolean("carre", value).commit() }
    var volume: Int
        get() = saved.getInt("volume", 100)
        set(value) { saved.edit().putInt("volume", value).commit() }
    var swapped: Boolean
        get() = saved.getBoolean("echange", false)
        set(value) { saved.edit().putBoolean("echange", value).commit() }

    /** Trois boutons, les mêmes dans l'accueil et dans le menu d'une partie. Chaque appui passe à la valeur suivante. */
    fun buttons(changed: (what: Int, value: Int) -> Unit): List<Button> {
        fun button(text: () -> String, change: () -> Unit) = Button(context).apply {
            this.text = text()
            isAllCaps = false
            setOnClickListener { change(); this.text = text() }
        }
        return listOf(
            button({ context.getString(if (square) R.string.image_carre else R.string.image_tele) }) {
                square = !square
                changed(Native.SHAPE, if (square) 1 else 0)
            },
            button({ context.getString(R.string.volume, volume) }) {
                volume = if (volume == 0) 100 else volume - 20
                changed(Native.VOLUME, volume)
            },
            button({ context.getString(if (swapped) R.string.boutons_echange else R.string.boutons_origine) }) {
                swapped = !swapped
                changed(Native.SWAP, if (swapped) 1 else 0)
            },
        )
    }
}
