package org.hyperdimension.hd

import android.app.Activity
import android.app.PendingIntent
import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.content.pm.PackageInstaller
import android.net.Uri
import android.os.Build
import java.io.File
import java.io.IOException
import java.net.HttpURLConnection
import java.net.URL
import java.security.MessageDigest
import kotlin.concurrent.thread
import org.json.JSONException

/** Mise à jour depuis les versions publiées sur GitHub. Android demande toujours une confirmation, et refuse un APK signé par une autre clé. */
class Updater(private val activity: Activity, private val tell: (State) -> Unit) {
    sealed interface State {
        data object Searching : State
        data object Latest : State
        class Available(val release: Release) : State
        class Permission(val release: Release) : State
        class Downloading(val percent: Int) : State
        data object Installing : State
        class Failed(val reason: Int) : State
    }

    private val receiver = object : BroadcastReceiver() {
        override fun onReceive(context: Context, intent: Intent) {
            when (intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE)) {
                PackageInstaller.STATUS_PENDING_USER_ACTION -> {
                    @Suppress("DEPRECATION")
                    intent.getParcelableExtra<Intent>(Intent.EXTRA_INTENT)?.let(activity::startActivity)
                }
                PackageInstaller.STATUS_SUCCESS -> tell(State.Latest)
                PackageInstaller.STATUS_FAILURE_ABORTED -> tell(State.Failed(R.string.maj_annulee))
                else -> tell(State.Failed(R.string.maj_refusee))
            }
        }
    }

    fun open() {
        val filter = IntentFilter(ACTION)
        if (Build.VERSION.SDK_INT >= 33) activity.registerReceiver(receiver, filter, Context.RECEIVER_NOT_EXPORTED)
        else @Suppress("UnspecifiedRegisterReceiverFlag") activity.registerReceiver(receiver, filter)
    }

    fun close() = activity.unregisterReceiver(receiver)

    fun search() = work {
        val release = connect(BuildConfig.UPDATES).run {
            /* GitHub répond « introuvable » s'il n'y a aucune version, ou si le dépôt est privé. */
            if (responseCode == HttpURLConnection.HTTP_NOT_FOUND) null else inputStream.use { Release.read(it.readBytes().decodeToString()) }
        }
        say(when {
            release == null -> State.Failed(R.string.maj_aucune)
            release.newerThan(BuildConfig.VERSION_NAME) -> State.Available(release)
            else -> State.Latest
        })
    }

    /** Installe, ou ouvre d'abord le réglage d'Android qui l'autorise : `resume` reprend ensuite. */
    fun install(release: Release) {
        if (activity.packageManager.canRequestPackageInstalls()) return fetch(release)
        tell(State.Permission(release))
        activity.startActivity(Intent(android.provider.Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.parse("package:" + activity.packageName)))
    }

    /** De retour du réglage. */
    fun resume(release: Release) = if (activity.packageManager.canRequestPackageInstalls()) fetch(release) else tell(State.Available(release))

    private fun fetch(release: Release) = work {
        val file = File(activity.cacheDir, "mise_a_jour.apk")
        if (download(release, file) != release.sha256) {
            file.delete()
            say(State.Failed(R.string.maj_abimee))
            return@work
        }
        say(State.Installing)
        val installer = activity.packageManager.packageInstaller
        val parameters = PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL)
        parameters.setAppPackageName(activity.packageName)
        installer.openSession(installer.createSession(parameters)).use { session ->
            session.openWrite("apk", 0, file.length()).use { out ->
                file.inputStream().use { it.copyTo(out) }
                session.fsync(out)
            }
            file.delete()
            val mutable = if (Build.VERSION.SDK_INT >= 31) PendingIntent.FLAG_MUTABLE else 0
            val intent = Intent(ACTION).setPackage(activity.packageName)
            session.commit(PendingIntent.getBroadcast(activity, 0, intent, PendingIntent.FLAG_UPDATE_CURRENT or mutable).intentSender)
        }
    }

    /** Rend l'empreinte de ce qui a été reçu. */
    private fun download(release: Release, file: File): String {
        val digest = MessageDigest.getInstance("SHA-256")
        var done = 0L
        var percent = -1
        connect(release.url).inputStream.use { input ->
            file.outputStream().use { out ->
                val part = ByteArray(65536)
                while (true) {
                    val count = input.read(part)
                    if (count < 0) break
                    out.write(part, 0, count)
                    digest.update(part, 0, count)
                    done += count
                    val now = (done * 100 / release.size.coerceAtLeast(1)).toInt()
                    if (now > 100) throw IOException("plus long qu'annoncé")
                    if (now != percent) say(State.Downloading(now))
                    percent = now
                }
            }
        }
        return digest.digest().joinToString("") { "%02x".format(it) }
    }

    private fun connect(url: String) = (URL(url).openConnection() as HttpURLConnection).apply {
        connectTimeout = 10000
        readTimeout = 20000
        setRequestProperty("User-Agent", "hyper-dimension-hd")
    }

    private fun work(action: () -> Unit) {
        thread {
            try {
                action()
            } catch (_: IOException) {
                say(State.Failed(R.string.maj_reseau))
            } catch (_: JSONException) {
                say(State.Failed(R.string.maj_aucune))
            }
        }
    }

    private fun say(state: State) = activity.runOnUiThread { if (!activity.isDestroyed) tell(state) }

    private companion object { const val ACTION = "org.hyperdimension.hd.INSTALLATION" }
}
