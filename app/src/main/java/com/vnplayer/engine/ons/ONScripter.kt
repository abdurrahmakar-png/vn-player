package com.vnplayer.engine.ons

import android.util.Log
import com.vnplayer.engine.EngineActivity
import com.vnplayer.engine.EngineLauncher
import com.vnplayer.library.EngineDetector
import com.vnplayer.library.TextEncoding
import java.io.File

/**
 * NScripter backend (ONScripter-Jh, native lib "onscripter").
 * The class must be named "ONScripter" in package com.vnplayer.engine.ons because the
 * native library exports JNI functions for Java_com_vnplayer_engine_ons_ONScripter_*.
 */
class ONScripter : EngineActivity() {

    override fun getLibraries() = arrayOf("SDL2", "SDL2_image", "SDL2_mixer", "SDL2_ttf", "onscripter")

    override fun getArguments(): Array<String> {
        val dir = File(gameDir)
        val args = mutableListOf(
            "--root", dir.absolutePath + "/",
            "--save-dir", saveDir + "/",
            "--fullscreen",
        )

        val encoding = runCatching {
            TextEncoding.valueOf(intent.getStringExtra(EngineLauncher.EXTRA_ENCODING) ?: "AUTO")
        }.getOrDefault(TextEncoding.AUTO).let {
            if (it == TextEncoding.AUTO) EngineDetector.detectNscripterEncoding(dir) else it
        }
        // ONScripter-Jh defaults to GBK; Japanese (and English) games need Shift-JIS.
        if (encoding == TextEncoding.SJIS) args += "--enc:sjis"

        // Games normally ship default.ttf; if missing, use the phone's built-in CJK font.
        if (dir.listFiles()?.none { it.name.equals("default.ttf", true) } != false) {
            systemFont()?.let { args += listOf("--font", it) }
        }
        Log.i("VNPlayer", "ONScripter args: $args")
        return args.toTypedArray()
    }

    private fun systemFont(): String? = listOf(
        "/system/fonts/NotoSansCJK-Regular.ttc",
        "/system/fonts/NotoSansCJKjp-Regular.otf",
        "/system/fonts/DroidSansFallback.ttf",
        "/system/fonts/DroidSansFallbackFull.ttf",
        "/system/fonts/Roboto-Regular.ttf",
    ).firstOrNull { File(it).canRead() }
}
