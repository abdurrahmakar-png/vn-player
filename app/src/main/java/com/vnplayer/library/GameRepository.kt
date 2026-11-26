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
        return runCatching {
            val arr = JSONArray(file.readText())
            (0 until arr.length()).map { Game.fromJson(arr.getJSONObject(it)) }
        }.getOrDefault(emptyList())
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
        val game = Game(UUID.randomUUID().toString(), dir.name, dir.absolutePath, engine)
        save(games + game)
        return game
    }

    @Synchronized
    fun update(game: Game) = save(all().map { if (it.id == game.id) game else it })

    @Synchronized
    fun remove(game: Game) = save(all().filterNot { it.id == game.id })
}
