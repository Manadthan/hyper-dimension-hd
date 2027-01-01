package org.hyperdimension.hd

import org.json.JSONObject

/** Une version publiée sur GitHub : son numéro, son APK et l'empreinte SHA-256 de celui-ci. */
class Release(val version: String, val url: String, val size: Long, val sha256: String) {
    fun newerThan(installed: String) = compare(version, installed) > 0

    companion object {
        /** Lit la réponse de GitHub. Rend null si elle n'a pas d'APK avec son empreinte : on n'installe rien qu'on ne puisse vérifier. */
        fun read(json: String): Release? {
            val release = JSONObject(json)
            val assets = release.getJSONArray("assets")
            val apk = (0 until assets.length()).map(assets::getJSONObject).firstOrNull { it.getString("name").endsWith(".apk") } ?: return null
            val digest = apk.optString("digest")
            if (!digest.startsWith("sha256:")) return null
            return Release(release.getString("tag_name").removePrefix("v"), apk.getString("browser_download_url"), apk.getLong("size"), digest.removePrefix("sha256:"))
        }

        /** Numéros séparés par des points : 0.10 vient après 0.9. */
        fun compare(one: String, other: String): Int {
            val a = one.split('.').map { it.toIntOrNull() ?: 0 }
            val b = other.split('.').map { it.toIntOrNull() ?: 0 }
            for (i in 0 until maxOf(a.size, b.size)) {
                val order = a.getOrElse(i) { 0 }.compareTo(b.getOrElse(i) { 0 })
                if (order != 0) return order
            }
            return 0
        }
    }
}
