package com.vnplayer.library

import java.io.File

/** Chooses the font file passed to ONScripter (always as an absolute path). */
object FontPicker {
    private const val MIN_SIZE = 4 * 1024
    private val MAGICS = listOf(
        byteArrayOf(0x00, 0x01, 0x00, 0x00), "OTTO".toByteArray(), "true".toByteArray(), "ttcf".toByteArray(),
    )

    /** The game's own default.ttf if it looks like a real font, else the first readable system font. */
    fun pick(gameDir: File, systemFonts: List<File>): String? {
        val own = gameDir.listFiles()?.firstOrNull { it.isFile && it.name.equals("default.ttf", true) }
        if (own != null && looksLikeFont(own)) return own.absolutePath
        return systemFonts.firstOrNull { it.canRead() }?.absolutePath
    }

    fun looksLikeFont(f: File): Boolean = runCatching {
        if (f.length() < MIN_SIZE) return false
        val head = f.inputStream().use { s -> ByteArray(4).also { if (s.read(it) != 4) return false } }
        MAGICS.any { it.contentEquals(head) }
    }.getOrDefault(false)
}
