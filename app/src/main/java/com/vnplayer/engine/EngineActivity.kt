package com.vnplayer.engine

import android.app.AlertDialog
import android.os.Bundle
import android.os.Process
import android.view.KeyEvent
import android.view.WindowInsets
import android.view.WindowInsetsController
import org.libsdl.app.SDLActivity

/**
 * Base for SDL-based engines. Each subclass runs in its own process (see AndroidManifest),
 * and that process is killed when the game closes, so the next game always starts with a
 * clean engine (the engines keep global state that is not safe to reuse).
 *
 * Back button: one press = the game's own menu (sent as Escape, which VN engines treat as
 * right-click). Two presses within one second = "Quit game?" dialog.
 */
abstract class EngineActivity : SDLActivity() {
    private var lastBack = 0L

    protected val gameDir: String get() = intent.getStringExtra(EngineLauncher.EXTRA_GAME_DIR)!!
    protected val saveDir: String get() = intent.getStringExtra(EngineLauncher.EXTRA_SAVE_DIR)!!

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        hideSystemBars()
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) hideSystemBars()
    }

    private fun hideSystemBars() {
        window.insetsController?.apply {
            hide(WindowInsets.Type.systemBars())
            systemBarsBehavior = WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
        }
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        if (event.keyCode == KeyEvent.KEYCODE_BACK) {
            if (event.action == KeyEvent.ACTION_UP) {
                val now = System.currentTimeMillis()
                if (now - lastBack < 1000) {
                    confirmQuit()
                } else {
                    SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ESCAPE)
                    SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ESCAPE)
                }
                lastBack = now
            }
            return true
        }
        return super.dispatchKeyEvent(event)
    }

    @Deprecated("Back is handled in dispatchKeyEvent")
    override fun onBackPressed() {
        confirmQuit()
    }

    private fun confirmQuit() {
        AlertDialog.Builder(this)
            .setTitle("Quit game?")
            .setMessage("Unsaved progress will be lost.")
            .setPositiveButton("Quit") { _, _ -> finish() }
            .setNegativeButton("Cancel", null)
            .show()
    }

    override fun onDestroy() {
        super.onDestroy()
        // Engine process is single-use: kill it so the next launch starts fresh.
        Process.killProcess(Process.myPid())
    }
}
