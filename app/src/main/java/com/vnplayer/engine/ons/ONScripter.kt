package com.vnplayer.engine.ons

import android.os.Bundle
import android.os.ParcelFileDescriptor
import android.util.Log
import androidx.annotation.Keep
import com.vnplayer.engine.EngineActivity
import com.vnplayer.engine.EngineLauncher
import com.vnplayer.library.EngineDetector
import com.vnplayer.library.FontPicker
import com.vnplayer.library.TextEncoding
import java.io.File

/**
 * NScripter backend (ONScripter-Jh, native lib "onscripter").
 * The class must be named "ONScripter" in package com.vnplayer.engine.ons because the
 * native library exports JNI functions for Java_com_vnplayer_engine_ons_ONScripter_*.
 */
class ONScripter : EngineActivity() {

    /**
     * Registers this Activity with the native side. On Android, ONScripter-Jh routes every failed
     * fopen()/mkdir() to the Java callbacks below (getFD / mkdir / playVideo). Without this call
     * the native side calls them on a null object and the engine process aborts on startup.
     */
    private external fun nativeInitJavaCallbacks(): Int

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState) // loads the native libraries
        // SDL's main thread starts later (once the surface exists), so this runs before the first fopen.
        runCatching { nativeInitJavaCallbacks() }
            .onSuccess { Log.i("VNPlayer", "Native callbacks registered") }
            .onFailure { Log.e("VNPlayer", "nativeInitJavaCallbacks failed", it) }
    }

    /** Native callback, signature ([CI)I. mode 0 = read, 1 = write. Returns a detached fd, or -1. */
    @Keep
    fun getFD(path: CharArray, mode: Int): Int = try {
        val file = File(String(path))
        val pfd = if (mode == 1) {
            file.parentFile?.mkdirs()
            ParcelFileDescriptor.open(
                file,
                ParcelFileDescriptor.MODE_WRITE_ONLY or ParcelFileDescriptor.MODE_CREATE or
                    ParcelFileDescriptor.MODE_TRUNCATE,
            )
        } else {
            ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY)
        }
        pfd.detachFd()
    } catch (e: Exception) {
        Log.w("VNPlayer", "getFD: cannot open ${String(path)} (mode $mode): ${e.message}")
        -1 // file missing / not accessible: native side treats NULL FILE* as "not found"
    }

    /** Native callback, signature ([C)I. Returns 0 if the directory exists afterwards. */
    @Keep
    fun mkdir(path: CharArray): Int = File(String(path)).let { if (it.isDirectory || it.mkdirs()) 0 else -1 }

    /** Native callback, signature ([C)V. Video playback isn't supported yet; the game just continues. */
    @Keep
    fun playVideo(path: CharArray) {
        Log.w("VNPlayer", "Video not supported, skipping: ${String(path)}")
    }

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

        // Always pass an absolute font path: ONScripter-Jh otherwise opens the relative name
        // "default.ttf", which SDL on Android looks up inside the APK, not in the game folder.
        FontPicker.pick(dir, SYSTEM_FONTS)?.let { args += listOf("--font", it) }
        Log.i("VNPlayer", "ONScripter args: $args")
        return args.toTypedArray()
    }

    private companion object {
        val SYSTEM_FONTS = listOf(
            "/system/fonts/NotoSansCJK-Regular.ttc",
            "/system/fonts/NotoSansCJKjp-Regular.otf",
            "/system/fonts/DroidSansFallback.ttf",
            "/system/fonts/DroidSansFallbackFull.ttf",
            "/system/fonts/Roboto-Regular.ttf",
        ).map(::File)
    }
}
