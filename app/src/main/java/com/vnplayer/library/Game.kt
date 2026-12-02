package com.vnplayer.library

import org.json.JSONObject

enum class Engine(val label: String) {
    RENPY("Ren'Py"),
    KIRIKIRI("KiriKiri"),
    NSCRIPTER("NScripter"),
    HUNEX("HUNEX"),
    MANGAGAMER("Higurashi (MangaGamer)"),
}

/** Text encoding of NScripter scripts. AUTO is resolved by [EngineDetector.detectNscripterEncoding]. */
enum class TextEncoding { AUTO, SJIS, GBK }

data class Game(
    val id: String,
    val title: String,
    /** Absolute path of the game folder on the phone, e.g. /storage/emulated/0/VN/MyGame */
    val path: String,
    val engine: Engine,
    val encoding: TextEncoding = TextEncoding.AUTO,
    val lastPlayed: Long = 0L,
) {
    fun toJson(): JSONObject = JSONObject()
        .put("id", id).put("title", title).put("path", path)
        .put("engine", engine.name).put("encoding", encoding.name)
        .put("lastPlayed", lastPlayed)

    companion object {
        fun fromJson(o: JSONObject) = Game(
            id = o.getString("id"),
            title = o.getString("title"),
            path = o.getString("path"),
            engine = Engine.valueOf(o.getString("engine")),
            encoding = runCatching { TextEncoding.valueOf(o.optString("encoding")) }
                .getOrDefault(TextEncoding.AUTO),
            lastPlayed = o.optLong("lastPlayed"),
        )
    }
}
