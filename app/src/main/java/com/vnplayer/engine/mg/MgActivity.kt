package com.vnplayer.engine.mg

import android.util.Log
import com.vnplayer.engine.EngineActivity
import com.vnplayer.library.FontPicker
import java.io.File

/**
 * MangaGamer (Higurashi, Unity release) backend: VN Player's own reimplementation of the
 * script player, native library "mgengine" (engines/mg). The game dir is StreamingAssets.
 * Back / ☰ send Escape, which opens the engine's menu.
 */
class MgActivity : EngineActivity() {

    override fun getLibraries() = arrayOf("SDL2", "SDL2_image", "SDL2_mixer", "SDL2_ttf", "mgengine")

    override fun getArguments(): Array<String> {
        val args = mutableListOf("--root", File(gameDir).absolutePath, "--save-dir", saveDir)
        // Japanese text needs a CJK font; the phone's Noto CJK covers English too.
        FontPicker.pick(File("/nonexistent"), SYSTEM_FONTS)?.let { args += listOf("--font", it) }
        Log.i("VNPlayer", "Higurashi args: $args")
        return args.toTypedArray()
    }

    private companion object {
        val SYSTEM_FONTS = listOf(
            "/system/fonts/NotoSansCJK-Regular.ttc",
            "/system/fonts/NotoSansCJKjp-Regular.otf",
            "/system/fonts/DroidSansFallbackFull.ttf",
            "/system/fonts/DroidSansFallback.ttf",
            "/system/fonts/Roboto-Regular.ttf",
        ).map(::File)
    }
}
