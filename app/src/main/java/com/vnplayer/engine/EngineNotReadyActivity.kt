package com.vnplayer.engine

import android.app.Activity
import android.app.AlertDialog
import android.os.Bundle
import android.os.Process

/**
 * Temporary stand-in for engine backends that are not built yet (Ren'Py, KiriKiri).
 * Runs in the engine's own process, exactly where the real engine will run later.
 */
abstract class EngineNotReadyActivity(private val engineName: String) : Activity() {
    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val title = intent.getStringExtra(EngineLauncher.EXTRA_TITLE) ?: "This game"
        AlertDialog.Builder(this)
            .setTitle("$engineName engine coming soon")
            .setMessage("\"$title\" was detected as a $engineName game, but the $engineName engine " +
                "is not built into this version of the app yet.")
            .setPositiveButton("OK") { _, _ -> finish() }
            .setOnCancelListener { finish() }
            .show()
    }

    override fun onDestroy() {
        super.onDestroy()
        Process.killProcess(Process.myPid())
    }
}
