package com.vnplayer.library

import java.io.File

/**
 * Works out which engine a game folder needs, from the files it contains.
 * Checked in order MangaGamer -> Ren'Py -> KiriKiri -> HUNEX -> NScripter, because Ren'Py / KiriKiri folders
 * can contain stray .txt files that would otherwise look like NScripter scripts.
 */
object EngineDetector {

    sealed interface Result {
        data class Found(val engine: Engine, val gameDir: File) : Result
        data class NotFound(val reason: String) : Result
    }

    fun detect(folder: File): Result {
        if (!folder.isDirectory) return Result.NotFound("Folder not found or not readable: ${folder.path}")
        // MangaGamer's Unity releases (Higurashi): the engine runs from StreamingAssets.
        mangaGamerRoot(folder)?.let { return Result.Found(Engine.MANGAGAMER, it) }
        // Users often pick the folder that *contains* the game; look one level down too.
        detectIn(folder)?.let { return Result.Found(it, folder) }
        folder.listFiles()?.filter { it.isDirectory }?.forEach { sub ->
            mangaGamerRoot(sub)?.let { return Result.Found(Engine.MANGAGAMER, it) }
            detectIn(sub)?.let { return Result.Found(it, sub) }
        }
        describeUnityGame(folder)?.let { return Result.NotFound(it) }
        return Result.NotFound(
            "No Higurashi (MangaGamer), Ren'Py, KiriKiri, HUNEX or NScripter game files found in ${folder.name}.\n" +
                "Pick the folder that contains the game's files (for example the one with " +
                "the 'game' folder, the .xp3 or .hfa files, or 0.txt / nscript.dat / arc.nsa)."
        )
    }

    private fun detectIn(dir: File): Engine? {
        val names = dir.list()?.map { it.lowercase() }?.toSet() ?: return null

        // Ren'Py: a "game" folder with Ren'Py files, or the renpy runtime folder.
        val gameSub = File(dir, "game")
        if ("renpy" in names && gameSub.isDirectory) return Engine.RENPY
        if (gameSub.isDirectory && gameSub.list()?.any { isRenpyFile(it) } == true) return Engine.RENPY
        if (names.any { isRenpyFile(it) }) return Engine.RENPY

        // KiriKiri: data.xp3 or any .xp3 archive, or loose startup.tjs.
        if (names.any { it.endsWith(".xp3") } || "startup.tjs" in names) return Engine.KIRIKIRI

        // HUNEX (e.g. Witch on the Holy Night, Steam): .hfa archives.
        if (names.any { it.endsWith(".hfa") }) return Engine.HUNEX

        // NScripter: plain/encrypted script or NSA/SAR archives.
        if (names.any { it in NSCRIPTER_SCRIPTS || NUMBERED_TXT.matches(it) } ||
            names.any { it.endsWith(".nsa") || it.endsWith(".sar") || it.startsWith("onscript.nt") }
        ) return Engine.NSCRIPTER

        return null
    }

    /**
     * The StreamingAssets folder of a MangaGamer Unity release, if [dir] is it, contains it, or is
     * the game folder holding `<Name>_Data/StreamingAssets`. Recognised by its entry script
     * (flow / init) in any of the folders the original engine loads scripts from: compiled
     * CompiledScripts/ or CompiledUpdateScripts/ (*.mg, Steam release) or Update/ or Scripts/
     * (*.txt, 07th-Mod patch).
     */
    fun mangaGamerRoot(dir: File): File? {
        fun isStreamingAssets(d: File): Boolean {
            val subdirs = d.listFiles()?.filter { it.isDirectory } ?: return false
            return SCRIPT_FOLDERS.any { (folder, ext) ->
                val names = subdirs.firstOrNull { it.name.equals(folder, true) }?.list()?.map { it.lowercase() }
                names != null && ("flow$ext" in names || "init$ext" in names)
            }
        }
        if (isStreamingAssets(dir)) return dir
        val children = dir.listFiles()?.filter { it.isDirectory } ?: return null
        children.firstOrNull { it.name.equals("StreamingAssets", true) && isStreamingAssets(it) }?.let { return it }
        for (data in children.filter { it.name.endsWith("_Data", true) }) {
            data.listFiles()?.firstOrNull { it.isDirectory && it.name.equals("StreamingAssets", true) }
                ?.takeIf { isStreamingAssets(it) }?.let { return it }
        }
        return null
    }

    private val SCRIPT_FOLDERS = listOf(
        "CompiledScripts" to ".mg", "CompiledUpdateScripts" to ".mg", "Update" to ".txt", "Scripts" to ".txt",
    )

    /** A Unity game folder (Game.exe + Game_Data) whose scripts we could not find: say what is there. */
    private fun describeUnityGame(folder: File): String? {
        val candidates = listOf(folder) + (folder.listFiles()?.filter { it.isDirectory } ?: emptyList())
        for (dir in candidates) {
            val data = dir.listFiles()?.firstOrNull { it.isDirectory && it.name.endsWith("_Data", true) } ?: continue
            if (dir.list()?.none { it.endsWith(".exe", true) } != false) continue
            val sa = data.listFiles()?.firstOrNull { it.isDirectory && it.name.equals("StreamingAssets", true) }
                ?: return "Found ${data.name} but it has no StreamingAssets folder. Copy the whole ${data.name} " +
                    "folder from the PC, including StreamingAssets."
            val inside = sa.list()?.sorted()?.take(15)?.joinToString(", ") ?: "(unreadable)"
            return "Found ${data.name}/StreamingAssets, but no Higurashi scripts (flow / init in CompiledScripts, " +
                "CompiledUpdateScripts, Update or Scripts). It contains: $inside"
        }
        return null
    }

    private fun isRenpyFile(n: String) =
        n.lowercase().let { it.endsWith(".rpa") || it.endsWith(".rpyc") || it.endsWith(".rpy") }

    private val NSCRIPTER_SCRIPTS = setOf("nscript.dat", "nscr_sec.dat", "nscript.___", "arc.nsa", "arc.sar")
    private val NUMBERED_TXT = Regex("""^\d{1,2}\.(txt|utf)$""")

    /**
     * ONScripter must be told whether a script is Japanese (Shift-JIS) or Chinese (GBK).
     * Counts byte pairs typical of each and picks the more likely one (Shift-JIS on a tie,
     * which also covers English games since those are plain ASCII).
     */
    fun detectNscripterEncoding(dir: File): TextEncoding {
        val bytes = readScriptSample(dir) ?: return TextEncoding.SJIS
        var jp = 0
        var cn = 0
        var i = 0
        while (i < bytes.size - 1) {
            val a = bytes[i].toInt() and 0xFF
            val b = bytes[i + 1].toInt() and 0xFF
            when {
                a == 0x82 && b in 0x9F..0xF1 -> { jp++; i += 2 }        // hiragana
                a == 0x83 && b in 0x40..0x96 -> { jp++; i += 2 }        // katakana
                a in 0xB0..0xF7 && b in 0xA1..0xFE -> { cn++; i += 2 }  // GB2312 hanzi
                a >= 0x80 -> i += 2
                else -> i++
            }
        }
        return if (cn > jp * 2) TextEncoding.GBK else TextEncoding.SJIS
    }

    private fun readScriptSample(dir: File): ByteArray? {
        val files = dir.listFiles() ?: return null
        files.firstOrNull { NUMBERED_TXT.matches(it.name.lowercase()) }?.let { return it.readSample() }
        files.firstOrNull { it.name.equals("nscript.dat", true) }?.let { f ->
            return f.readSample().also { b -> for (k in b.indices) b[k] = (b[k].toInt() xor 0x84).toByte() }
        }
        return null
    }

    private fun File.readSample(): ByteArray =
        inputStream().use { s -> ByteArray(256 * 1024).let { buf -> buf.copyOf(s.read(buf).coerceAtLeast(0)) } }
}
