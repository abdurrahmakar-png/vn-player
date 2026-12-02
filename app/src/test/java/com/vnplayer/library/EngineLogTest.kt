package com.vnplayer.library

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class EngineLogTest {
    @get:Rule val tmp = TemporaryFolder()

    @Test fun listsDirsFirstWithSizes() {
        val dir = tmp.newFolder()
        File(dir, "arc.nsa").writeBytes(ByteArray(10))
        File(dir, "0.txt").writeBytes(ByteArray(3))
        File(dir, "save").mkdir()
        assertEquals("  [dir] save/\n  0.txt  (3 bytes)\n  arc.nsa  (10 bytes)\n", EngineLog.folderListing(dir))
    }

    @Test fun truncatesLongListings() {
        val dir = tmp.newFolder()
        repeat(5) { File(dir, "f$it.png").writeText("x") }
        val out = EngineLog.folderListing(dir, limit = 2)
        assertTrue(out.endsWith("  ... and 3 more\n"))
    }

    @Test fun missingFolder() =
        assertTrue(EngineLog.folderListing(File(tmp.root, "nope")).startsWith("(cannot read"))

    @Test fun showsSmallConfigContents() {
        val dir = tmp.newFolder()
        File(dir, "ons.cfg").writeText("ver=1\nenglish\n")
        File(dir, "big.cfg").writeText("x".repeat(2000))
        val out = EngineLog.folderListing(dir)
        assertTrue(out.contains("  ons.cfg  (14 bytes)\n      | ver=1\n      | english\n"))
        assertTrue(!out.contains("| xxx"))
    }
}
