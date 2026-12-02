package com.vnplayer.library

import org.junit.Assert.assertEquals
import org.junit.Test
import java.io.File

class GameTitleTest {
    @Test fun genericFolderUsesParent() =
        assertEquals("Tsukihime", GameTitle.fromFolder(File("/storage/emulated/0/Documents/VN-reader/Tsukihime/Game")))

    @Test fun skipsSeveralGenericLevels() =
        assertEquals("Fate Stay Night", GameTitle.fromFolder(File("/sdcard/VN/Fate_Stay_Night/English/game")))

    @Test fun normalFolderKept() =
        assertEquals("Umineko", GameTitle.fromFolder(File("/sdcard/VN/Umineko")))

    @Test fun genericMatchIsCaseInsensitive() =
        assertEquals("Higurashi", GameTitle.fromFolder(File("/sdcard/Higurashi/DATA")))
}
