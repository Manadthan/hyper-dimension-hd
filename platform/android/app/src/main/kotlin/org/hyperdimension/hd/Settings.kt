package org.hyperdimension.hd

import android.content.Context
import android.widget.Button
import java.io.File

/** Quand montrer les commandes tactiles. AUTO : s'il n'y a pas de manette. */
enum class TouchMode(val text: Int) {
    AUTO(R.string.tactile_auto), ALWAYS(R.string.tactile_toujours), NEVER(R.string.tactile_jamais)
}

/** Graphismes, dans l'ordre et avec les noms de session.h. */
enum class Graphics(val code: String, val text: Int) {
    CLASSIC("classic", R.string.graphismes_classic), HD("hd", R.string.graphismes_hd), HD_SQUARE("hd_carre", R.string.graphismes_hd_carre)
}

/** Réglages gardés d'une partie à l'autre, et place de la ROM copiée. Écrits aussitôt. */
class Settings(context: Context) {
    private val saved = context.getSharedPreferences("reglages", Context.MODE_PRIVATE)

    /** Hors de ce qu'Android sauvegarde en ligne. */
    val rom = File(context.noBackupFilesDir, "rom.sfc")

    var graphics: Graphics
        get() = Graphics.entries.firstOrNull { it.code == saved.getString("graphismes", null) } ?: Graphics.CLASSIC
        set(value) { saved.edit().putString("graphismes", value.code).commit() }
    /** 16/9 en combat ; sans effet en Classic. */
    var wide: Boolean
        get() = saved.getBoolean("large", false)
        set(value) { saved.edit().putBoolean("large", value).commit() }
    /** Transformations ; sans effet en Classic. */
    var forms: Boolean
        get() = saved.getBoolean("transformations", true)
        set(value) { saved.edit().putBoolean("transformations", value).commit() }
    var square: Boolean
        get() = saved.getBoolean("carre", false)
        set(value) { saved.edit().putBoolean("carre", value).commit() }
    var volume: Int
        get() = saved.getInt("volume", 100)
        set(value) { saved.edit().putInt("volume", value).commit() }
    var touch: TouchMode
        get() = TouchMode.entries.getOrElse(saved.getInt("tactile", 0)) { TouchMode.AUTO }
        set(value) { saved.edit().putInt("tactile", value.ordinal).commit() }

    /** Texte de controls_write, vide pour les boutons d'origine. « echange » reprend le réglage de la version 0.1. */
    var buttons: String
        get() = saved.getString("boutons", null) ?: if (saved.getBoolean("echange", false)) "echange" else ""
        set(value) { saved.edit().putString("boutons", value).commit() }

    /** Les réglages, les mêmes dans l'accueil et dans le menu d'une partie. Chaque appui passe à la valeur suivante. */
    fun rows(context: Context, ask: (what: Int, value: Int) -> Unit, touchChanged: () -> Unit): List<Button> {
        fun row(text: () -> String, change: () -> Unit) = Button(context).apply {
            this.text = text()
            isAllCaps = false
            setOnClickListener { change(); this.text = text() }
        }
        return listOf(
            row({ context.getString(graphics.text) }) {
                graphics = Graphics.entries[(graphics.ordinal + 1) % Graphics.entries.size]
                ask(Native.GRAPHICS, graphics.ordinal)
            },
            row({ context.getString(if (wide) R.string.format_large else R.string.format_origine) }) {
                wide = !wide
                ask(Native.WIDE, if (wide) 1 else 0)
            },
            row({ context.getString(if (forms) R.string.transformations_oui else R.string.transformations_non) }) {
                forms = !forms
                ask(Native.FORMS, if (forms) 1 else 0)
            },
            row({ context.getString(if (square) R.string.image_carre else R.string.image_tele) }) {
                square = !square
                ask(Native.SHAPE, if (square) 1 else 0)
            },
            row({ context.getString(R.string.volume, volume) }) {
                volume = if (volume == 0) 100 else volume - 20
                ask(Native.VOLUME, volume)
            },
            row({ context.getString(touch.text) }) {
                touch = TouchMode.entries[(touch.ordinal + 1) % TouchMode.entries.size]
                touchChanged()
            },
        )
    }
}
