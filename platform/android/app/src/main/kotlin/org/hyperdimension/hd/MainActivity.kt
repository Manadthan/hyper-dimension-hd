package org.hyperdimension.hd

import android.app.Activity
import android.content.Intent
import android.net.Uri
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.widget.Button
import android.widget.LinearLayout
import android.widget.ScrollView
import android.widget.TextView
import java.io.IOException

/** Accueil : choisir la ROM, régler, jouer. Tout se commande aussi avec la croix d'une manette. */
class MainActivity : Activity() {
    private lateinit var settings: Settings
    private lateinit var status: TextView
    private lateinit var play: Button
    private lateinit var choose: Button

    override fun onCreate(saved: Bundle?) {
        super.onCreate(saved)
        settings = Settings(this)
    }

    /* Les réglages ont pu changer pendant la partie : l'écran est refait à chaque retour. */
    override fun onResume() {
        super.onResume()
        setContentView(build())
        show(if (settings.rom.exists()) R.string.avec_rom else R.string.sans_rom)
    }

    private fun build(): View {
        val column = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.CENTER_HORIZONTAL
            val edge = (24 * resources.displayMetrics.density).toInt()
            setPadding(edge, edge, edge, edge)
        }
        val width = (420 * resources.displayMetrics.density).toInt()
        fun add(view: View) = column.addView(view, LinearLayout.LayoutParams(width, LinearLayout.LayoutParams.WRAP_CONTENT))
        add(TextView(this).apply { setText(R.string.nom); textSize = 26f; gravity = Gravity.CENTER })
        status = TextView(this).apply { textSize = 15f; setPadding(0, 16, 0, 16) }
        add(status)
        play = button(R.string.jouer) { start() }
        choose = button(R.string.choisir) { chooseRom() }
        add(play)
        add(choose)
        settings.buttons { _, _ -> }.forEach(::add)
        return ScrollView(this).apply { isFillViewport = true; addView(column) }
    }

    private fun button(text: Int, action: () -> Unit) = Button(this).apply {
        setText(text)
        isAllCaps = false
        setOnClickListener { action() }
    }

    private fun show(message: Int) {
        status.setText(message)
        play.isEnabled = settings.rom.exists()
        (if (play.isEnabled) play else choose).requestFocus()
    }

    private fun start() = startActivity(Intent(this, GameActivity::class.java))

    /* --- ROM */

    private fun chooseRom() {
        val intent = Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("*/*")
        try {
            startActivityForResult(intent, CHOICE)
        } catch (_: android.content.ActivityNotFoundException) {
            show(R.string.illisible)
        }
    }

    /* Appelé avant onResume : le résultat de la lecture arrive toujours après. */
    override fun onActivityResult(request: Int, result: Int, data: Intent?) {
        val uri = data?.data
        if (request == CHOICE && result == RESULT_OK && uri != null) Thread { import(uri) }.start()
    }

    private fun import(uri: Uri) {
        runOnUiThread { show(R.string.lecture) }
        val message = try {
            val done = contentResolver.openInputStream(uri)?.use { RomImport.run(it, settings.rom) }
            if (done == RomImport.Result.DONE) R.string.avec_rom else R.string.refusee
        } catch (_: IOException) {
            R.string.illisible
        } catch (_: SecurityException) {
            R.string.illisible
        } catch (_: IllegalStateException) {
            R.string.illisible
        }
        runOnUiThread { show(message) }
    }

    private companion object { const val CHOICE = 1 }
}
