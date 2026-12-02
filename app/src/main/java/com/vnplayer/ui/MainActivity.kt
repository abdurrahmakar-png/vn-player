package com.vnplayer.ui

import android.content.Intent
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.os.Environment
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.enableEdgeToEdge
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import com.vnplayer.library.EngineLog
import com.vnplayer.library.GameRepository

class MainActivity : ComponentActivity() {
    private var hasStorageAccess by mutableStateOf(false)
    private var report by mutableStateOf<EngineLog.Report?>(null)

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        enableEdgeToEdge()
        val repo = GameRepository(this)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme()) {
                LibraryScreen(
                    repo = repo,
                    hasStorageAccess = hasStorageAccess,
                    requestStorageAccess = ::requestStorageAccess,
                    report = report,
                    onReportShown = { report = null },
                )
            }
        }
    }

    override fun onResume() {
        super.onResume()
        hasStorageAccess = checkStorageAccess()
        // Back from a game: collect its log. Wait a moment so the engine process has fully ended
        // and Android has recorded how it exited.
        if (EngineLog.hasPending(this)) {
            Thread {
                Thread.sleep(1500)
                val r = EngineLog.collect(applicationContext)
                if (r != null && r.abnormal) runOnUiThread { report = r }
            }.start()
        }
    }

    private fun checkStorageAccess(): Boolean =
        Build.VERSION.SDK_INT < Build.VERSION_CODES.R || Environment.isExternalStorageManager()

    /** Engines read game files directly from phone storage, which needs "All files access". */
    private fun requestStorageAccess() {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            val intent = Intent(
                Settings.ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION,
                Uri.parse("package:$packageName"),
            )
            runCatching { startActivity(intent) }
                .onFailure { startActivity(Intent(Settings.ACTION_MANAGE_ALL_FILES_ACCESS_PERMISSION)) }
        } else {
            requestPermissions(
                arrayOf(
                    android.Manifest.permission.READ_EXTERNAL_STORAGE,
                    android.Manifest.permission.WRITE_EXTERNAL_STORAGE,
                ), 1,
            )
        }
    }
}
