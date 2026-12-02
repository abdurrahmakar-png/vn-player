package com.vnplayer.library

import android.content.Context
import org.json.JSONArray
import java.io.File
import java.util.UUID

/** Stores the game library as a small JSON file in the app's private storage. */
class GameRepository(context: Context) {
    private val file = File(context.filesDir, "games.json")

    @Synchronized
    fun all(): List<Game> {
        if (!file.exists()) return emptyList()
        val loaded = runCatching {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).map { Game.fromJson(arr.getJSONObject(it)) }
        }.getOrDefault(emptyList())
        // Games added before titles were guessed are named after a generic folder like "Game".
        val fixed = loaded.map {
            if (GameTitle.isGeneric(it.title) && it.title == File(it.path).name) {
                it.copy(title = GameTitle.fromFolder(File(it.path)))
            } else it
        }
        if (fixed != loaded) save(fixed)
        return fixed
            .sortedWith(compareByDescending<Game> { it.lastPlayed }.thenBy { it.title.lowercase() })
    }

    @Synchronized
    private fun save(games: List<Game>) {
        val arr = JSONArray().apply { games.forEach { put(it.toJson()) } }
        val tmp = File(file.parentFile, "games.json.tmp")
        tmp.writeText(arr.toString())
        tmp.renameTo(file)
    }

    /** Adds the game, or returns the existing entry if that folder is already in the library. */
    @Synchronized
    fun add(dir: File, engine: Engine): Game {
        val games = all()
        games.firstOrNull { it.path == dir.absolutePath }?.let { return it }
        val game = Game(UUID.randomUUID().toString(), GameTitle.fromFolder(dir), dir.absolutePath, engine)
        save(games + game)
        return game
    }

    @Synchronized
    fun update(game: Game) = save(all().map { if (it.id == game.id) game else it })

    @Synchronized
    fun remove(game: Game) = save(all().filterNot { it.id == game.id })
}
