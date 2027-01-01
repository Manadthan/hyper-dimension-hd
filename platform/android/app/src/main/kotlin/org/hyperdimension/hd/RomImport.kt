package org.hyperdimension.hd

import java.io.File
import java.io.InputStream
import java.util.zip.ZipInputStream

/** Copie la ROM choisie par le joueur, seule ou dans une archive ZIP. */
object RomImport {
    enum class Result { DONE, REFUSED }

    private const val LARGEST = 8 * 1024 * 1024    // la ROM en fait 3 ; au-delà, ce n'est pas elle

    fun run(input: InputStream, rom: File): Result {
        val file = read(input)
        val zip = file != null && file.size > 4 && file[0] == 'P'.code.toByte() && file[1] == 'K'.code.toByte()
        val found = (if (zip) unzipped(file!!) else sequenceOf(file)).filterNotNull().firstNotNullOfOrNull { data ->
            Native.romHeader(data).takeIf { it >= 0 }?.let { data.copyOfRange(it, data.size) }
        } ?: return Result.REFUSED
        /* Une copie interrompue ne doit pas remplacer une bonne ROM. */
        val pending = File(rom.path + ".part")
        pending.writeBytes(found)
        check(pending.renameTo(rom)) { "copie impossible" }
        return Result.DONE
    }

    private fun unzipped(file: ByteArray) = sequence {
        ZipInputStream(file.inputStream()).use { zip ->
            while (zip.nextEntry != null) yield(read(zip))
        }
    }

    /** Tout le contenu, ou null s'il est trop long. */
    private fun read(input: InputStream): ByteArray? {
        val out = java.io.ByteArrayOutputStream()
        val part = ByteArray(65536)
        while (true) {
            val count = input.read(part)
            if (count < 0) return out.toByteArray()
            if (out.size() + count > LARGEST) return null
            out.write(part, 0, count)
        }
    }
}
