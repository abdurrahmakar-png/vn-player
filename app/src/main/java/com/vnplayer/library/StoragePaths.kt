package com.vnplayer.library

import android.content.Context
import android.net.Uri
import android.os.Environment
import android.os.storage.StorageManager
import android.provider.DocumentsContract
import java.io.File

object StoragePaths {

    /**
     * Turns a folder picked with the system folder picker (a content:// tree URI) into a real
     * file path, because the native engines read files with normal fopen().
     * e.g. "primary:VN/MyGame" -> /storage/emulated/0/VN/MyGame
     *      "1A2B-3C4D:VN/MyGame" (SD card) -> /storage/1A2B-3C4D/VN/MyGame
     */
    fun treeUriToFile(context: Context, uri: Uri): File? {
        val docId = runCatching { DocumentsContract.getTreeDocumentId(uri) }.getOrNull() ?: return null
        val volume = docId.substringBefore(':')
        val relative = docId.substringAfter(':', "")
        val root: File = if (volume.equals("primary", ignoreCase = true)) {
            Environment.getExternalStorageDirectory()
        } else {
            val sm = context.getSystemService(StorageManager::class.java)
            sm.storageVolumes.firstOrNull { it.uuid.equals(volume, ignoreCase = true) }?.directory
                ?: File("/storage/$volume")
        }
        return if (relative.isEmpty()) root else File(root, relative)
    }

    /** Per-game save folder, kept outside the game folder so saves survive replacing the game files. */
    fun saveDir(context: Context, game: Game): File =
        File(context.getExternalFilesDir(null), "saves/${game.id}").apply { mkdirs() }
}
