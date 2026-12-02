package com.vnplayer.library

import android.app.ActivityManager
import android.app.ApplicationExitInfo
import android.content.Context
import android.os.Build
import java.io.File
import java.text.SimpleDateFormat
import java.util.Date
import java.util.Locale

/**
 * Captures what happened while a game ran, so failures can be diagnosed without adb.
 *
 * Engines run in their own process but under the same app UID, and an app may read the logcat
 * lines its own UID wrote. So after the engine process ends, the launcher dumps logcat since the
 * launch time, adds how the process ended (ApplicationExitInfo) and a listing of the game folder,
 * and saves that per game.
 */
object EngineLog {
    private const val PREFS = "engine_log"
    private const val MAX_LINES = 2000
    private const val SHORT_RUN_MS = 8_000L

    data class Report(val gameId: String, val title: String, val text: String, val abnormal: Boolean)

    fun markLaunch(context: Context, game: Game) {
        prefs(context).edit()
            .putLong("time", System.currentTimeMillis())
            .putString("id", game.id).putString("title", game.title).putString("path", game.path)
            .putString("engine", game.engine.label).putString("encoding", game.encoding.name)
            .apply()
    }

    fun hasPending(context: Context) = prefs(context).contains("id")

    /** Builds and saves the report for the last launch. Call off the main thread. */
    fun collect(context: Context): Report? {
        val p = prefs(context)
        val id = p.getString("id", null) ?: return null
        val launch = p.getLong("time", 0L)
        val title = p.getString("title", "") ?: ""
        val path = p.getString("path", "") ?: ""
        val engine = p.getString("engine", "")
        val encoding = p.getString("encoding", "")
        p.edit().clear().apply()

        val elapsed = System.currentTimeMillis() - launch
        val exit = exitInfo(context, launch)
        val abnormal = (exit?.abnormal ?: false) || elapsed < SHORT_RUN_MS

        val text = buildString {
            append(header(context, title, path, engine, encoding, launch, elapsed))
            append("\n== How the engine process ended ==\n")
            append(exit?.text ?: "(not available on this Android version, or not recorded yet)\n")
            append("\n== Game folder ==\n")
            append(folderListing(File(path)))
            append("\n== Log ==\n")
            append(logcatSince(launch))
        }
        runCatching { logFile(context, id).apply { parentFile?.mkdirs() }.writeText(text) }
        return Report(id, title, text, abnormal)
    }

    fun lastLog(context: Context, gameId: String): String? =
        logFile(context, gameId).takeIf { it.exists() }?.readText()

    private fun logFile(context: Context, gameId: String) = File(context.filesDir, "logs/$gameId.log")

    private fun prefs(context: Context) = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)

    private fun header(
        context: Context, title: String, path: String, engine: String?, encoding: String?,
        launch: Long, elapsed: Long,
    ): String {
        val version = runCatching {
            context.packageManager.getPackageInfo(context.packageName, 0).versionName
        }.getOrNull()
        return "== VN Player $version ==\n" +
            "Device: ${Build.MANUFACTURER} ${Build.MODEL}, Android ${Build.VERSION.RELEASE} (API ${Build.VERSION.SDK_INT})\n" +
            "Game: $title\nPath: $path\nEngine: $engine, encoding setting: $encoding\n" +
            "Launched: ${Date(launch)}, ran for ${elapsed / 1000.0}s\n"
    }

    /** Top-level files of the game folder with sizes, so we can see which scripts/archives exist. */
    fun folderListing(dir: File, limit: Int = 100): String {
        val files = dir.listFiles() ?: return "(cannot read ${dir.path}: missing or no permission)\n"
        val sorted = files.sortedWith(compareBy({ !it.isDirectory }, { it.name.lowercase() }))
        return buildString {
            sorted.take(limit).forEach {
                append(if (it.isDirectory) "  [dir] ${it.name}/\n" else "  ${it.name}  (${it.length()} bytes)\n")
                if (isSmallConfig(it)) runCatching {
                    it.readText(Charsets.ISO_8859_1).trimEnd().lines().forEach { l -> append("      | $l\n") }
                }
            }
            if (sorted.size > limit) append("  ... and ${sorted.size - limit} more\n")
            if (sorted.isEmpty()) append("  (empty)\n")
        }
    }

    private fun isSmallConfig(f: File) =
        f.isFile && f.length() <= 1024 && f.extension.lowercase() in setOf("cfg", "id", "ini")

    private class Exit(val text: String, val abnormal: Boolean)

    private fun exitInfo(context: Context, since: Long): Exit? {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.R) return null
        val am = context.getSystemService(ActivityManager::class.java) ?: return null
        val info = runCatching { am.getHistoricalProcessExitReasons(context.packageName, 0, 10) }
            .getOrNull()
            ?.firstOrNull { it.processName.startsWith(context.packageName + ":") && it.timestamp >= since - 1000 }
            ?: return null
        val reason = when (info.reason) {
            ApplicationExitInfo.REASON_CRASH -> "Java crash"
            ApplicationExitInfo.REASON_CRASH_NATIVE -> "Native crash"
            ApplicationExitInfo.REASON_ANR -> "Not responding (ANR)"
            ApplicationExitInfo.REASON_EXIT_SELF -> "Engine exited by itself"
            ApplicationExitInfo.REASON_SIGNALED -> "Killed by signal"
            ApplicationExitInfo.REASON_LOW_MEMORY -> "Killed: low memory"
            ApplicationExitInfo.REASON_INITIALIZATION_FAILURE -> "Initialization failure"
            ApplicationExitInfo.REASON_EXCESSIVE_RESOURCE_USAGE -> "Killed: excessive resource usage"
            else -> "Other (reason ${info.reason})"
        }
        val abnormal = when (info.reason) {
            ApplicationExitInfo.REASON_CRASH, ApplicationExitInfo.REASON_CRASH_NATIVE,
            ApplicationExitInfo.REASON_ANR, ApplicationExitInfo.REASON_INITIALIZATION_FAILURE -> true
            ApplicationExitInfo.REASON_EXIT_SELF -> info.status != 0
            else -> false
        }
        return Exit(
            "Process: ${info.processName}\nReason: $reason\nStatus: ${info.status}\n" +
                "Description: ${info.description ?: "-"}\n",
            abnormal,
        )
    }

    private fun logcatSince(launch: Long): String = runCatching {
        // A couple of seconds of margin so lines logged during process start aren't cut off.
        val since = SimpleDateFormat("MM-dd HH:mm:ss.SSS", Locale.US).format(Date(launch - 2000))
        val proc = ProcessBuilder("logcat", "-d", "-v", "threadtime", "-T", since)
            .redirectErrorStream(true).start()
        val lines = proc.inputStream.bufferedReader().readLines()
        proc.waitFor()
        val kept = lines.takeLast(MAX_LINES)
        (if (lines.size > MAX_LINES) "(showing last $MAX_LINES of ${lines.size} lines)\n" else "") +
            kept.joinToString("\n") + "\n"
    }.getOrElse { "(could not read log: ${it.message})\n" }
}
