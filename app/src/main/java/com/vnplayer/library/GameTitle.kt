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

    /** Episode folders of MangaGamer's Higurashi releases (HigurashiEp01_Data, ...). */
    private val HIGURASHI_ARCS = listOf(
        "Onikakushi", "Watanagashi", "Tatarigoroshi", "Himatsubushi",
        "Meakashi", "Tsumihoroboshi", "Minagoroshi", "Matsuribayashi",
    )
    private val HIGURASHI_EP = Regex("""(?i)^higurashiep0?(\d+)(_data)?$""")

    fun fromFolder(dir: File): String {
        // MangaGamer games are added by their StreamingAssets folder: name them after <Game>_Data.
        var start: File? = dir
        if (dir.name.equals("StreamingAssets", true)) start = dir.parentFile ?: dir
        start?.name?.let { n ->
            HIGURASHI_EP.find(n)?.let { m ->
                val ep = m.groupValues[1].toInt()
                val arc = HIGURASHI_ARCS.getOrNull(ep - 1)
                return if (arc != null) "Higurashi Ch.$ep $arc" else "Higurashi Ch.$ep"
            }
            if (n.endsWith("_Data", true) && n.length > 5) return n.dropLast(5).replace('_', ' ').trim()
        }
        var d: File? = start
        while (d != null && isGeneric(d.name)) d = d.parentFile
        val name = d?.name?.takeIf { it.isNotBlank() } ?: dir.name
        return name.replace('_', ' ').trim()
    }
}
