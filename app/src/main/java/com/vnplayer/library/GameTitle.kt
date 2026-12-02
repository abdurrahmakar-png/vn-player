package com.vnplayer.library

import java.io.File

/** Works out a display title for a game from its folder. */
object GameTitle {
    /** Folder names that say nothing about the game; the parent folder's name is used instead. */
    private val GENERIC = setOf(
        "game", "games", "data", "files", "bin", "app", "main", "content", "contents", "root",
        "release", "install", "english", "en", "eng", "jp", "japanese", "gamedata", "game data",
        "program", "programs",
    )

    fun isGeneric(name: String) = name.trim().lowercase() in GENERIC

    fun fromFolder(dir: File): String {
        var d: File? = dir
        while (d != null && isGeneric(d.name)) d = d.parentFile
        val name = d?.name?.takeIf { it.isNotBlank() } ?: dir.name
        return name.replace('_', ' ').trim()
    }
}
