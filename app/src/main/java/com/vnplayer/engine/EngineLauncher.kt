package com.vnplayer.engine

import android.content.Context
import android.content.Intent
import com.vnplayer.engine.hunex.HunexActivity
import com.vnplayer.engine.krkr.KrkrActivity
import com.vnplayer.engine.mg.MgActivity
import com.vnplayer.engine.ons.ONScripter
import com.vnplayer.engine.renpy.RenpyActivity
import com.vnplayer.library.Engine
import com.vnplayer.library.EngineLog
import com.vnplayer.library.Game
import com.vnplayer.library.StoragePaths

/** Starts the right engine Activity (each lives in its own process) for a game. */
object EngineLauncher {
    const val EXTRA_GAME_DIR = "game_dir"
    const val EXTRA_SAVE_DIR = "save_dir"
    const val EXTRA_TITLE = "title"
    const val EXTRA_ENCODING = "encoding"

    fun launch(context: Context, game: Game) {
        val cls = when (game.engine) {
            Engine.NSCRIPTER -> ONScripter::class.java
            Engine.RENPY -> RenpyActivity::class.java
            Engine.KIRIKIRI -> KrkrActivity::class.java
            Engine.HUNEX -> HunexActivity::class.java
            Engine.MANGAGAMER -> MgActivity::class.java
        }
        EngineLog.markLaunch(context, game)
        context.startActivity(
            Intent(context, cls)
                .putExtra(EXTRA_GAME_DIR, game.path)
                .putExtra(EXTRA_SAVE_DIR, StoragePaths.saveDir(context, game).absolutePath)
                .putExtra(EXTRA_TITLE, game.title)
                .putExtra(EXTRA_ENCODING, game.encoding.name)
        )
    }
}
