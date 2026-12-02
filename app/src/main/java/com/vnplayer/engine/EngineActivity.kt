package com.vnplayer.engine

import android.graphics.Color
import android.graphics.drawable.GradientDrawable
import android.os.Build
import android.os.Bundle
import android.os.Process
import android.view.Gravity
import android.view.KeyEvent
import android.view.ViewGroup
import android.view.WindowInsets
import android.view.WindowInsetsController
import android.widget.RelativeLayout
import android.widget.TextView
import android.widget.Toast
import android.window.OnBackInvokedDispatcher
import org.libsdl.app.SDLActivity

/**
 * Base for SDL-based engines. Each subclass runs in its own process (see AndroidManifest),
 * and that process is killed when the game closes, so the next game always starts with a
 * clean engine (the engines keep global state that is not safe to reuse).
 *
 * Opening the game's menu (where Save / Load live):
 *  - the "☰" button in the top-right corner, or
 *  - Back once. Back again within [EXIT_WINDOW_MS] closes the game.
 * The menu is opened by sending Escape, which VN engines treat as a right-click.
 */
abstract class EngineActivity : SDLActivity() {
    private var lastBack = 0L

    protected val gameDir: String get() = intent.getStringExtra(EngineLauncher.EXTRA_GAME_DIR)!!
    protected val saveDir: String get() = intent.getStringExtra(EngineLauncher.EXTRA_SAVE_DIR)!!

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        hideSystemBars()
        addMenuButton()
        // Android 13+ (and always when targeting Android 16) delivers Back through this callback
        // instead of KEYCODE_BACK / onBackPressed, and would otherwise just close the Activity.
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            onBackInvokedDispatcher.registerOnBackInvokedCallback(
                OnBackInvokedDispatcher.PRIORITY_DEFAULT,
            ) { handleBack() }
        }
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

    /** A small, semi-transparent menu button over the game, top-right corner. */
    private fun addMenuButton() {
        val layout = getContentView() as? ViewGroup ?: return
        val dp = resources.displayMetrics.density
        val button = TextView(this).apply {
            text = "☰"
            textSize = 20f
            setTextColor(Color.WHITE)
            gravity = Gravity.CENTER
            alpha = 0.55f
            contentDescription = "Game menu"
            background = GradientDrawable().apply {
                shape = GradientDrawable.OVAL
                setColor(Color.argb(140, 0, 0, 0))
            }
            setOnClickListener { openGameMenu() }
        }
        val size = (44 * dp).toInt()
        val margin = (10 * dp).toInt()
        layout.addView(button, RelativeLayout.LayoutParams(size, size).apply {
            addRule(RelativeLayout.ALIGN_PARENT_TOP)
            addRule(RelativeLayout.ALIGN_PARENT_END)
            setMargins(margin, margin, margin, margin)
        })
    }

    protected open fun openGameMenu() {
        SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ESCAPE)
        SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ESCAPE)
    }

    /** First Back: open the game's menu. Second Back within [EXIT_WINDOW_MS]: close the game. */
    private fun handleBack() {
        val now = System.currentTimeMillis()
        if (now - lastBack < EXIT_WINDOW_MS) {
            finish()
        } else {
            openGameMenu()
            Toast.makeText(this, "Press Back again to exit the game", Toast.LENGTH_SHORT).show()
        }
        lastBack = now
    }

    override fun dispatchKeyEvent(event: KeyEvent): Boolean {
        // Older Android versions and hardware/controller back keys still come through here.
        if (event.keyCode == KeyEvent.KEYCODE_BACK) {
            if (event.action == KeyEvent.ACTION_UP) handleBack()
            return true
        }
        return super.dispatchKeyEvent(event)
    }

    @Deprecated("Back is handled in dispatchKeyEvent / OnBackInvokedCallback")
    override fun onBackPressed() = handleBack()

    override fun onDestroy() {
        super.onDestroy()
        // Engine process is single-use: kill it so the next launch starts fresh.
        Process.killProcess(Process.myPid())
    }

    private companion object {
        const val EXIT_WINDOW_MS = 2500L
    }
}
