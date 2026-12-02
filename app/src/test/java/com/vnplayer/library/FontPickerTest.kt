package com.vnplayer.library

import org.junit.Assert.assertEquals
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class FontPickerTest {
    @get:Rule val tmp = TemporaryFolder()

    private fun font(f: File, magic: ByteArray, size: Int = 8192) = f.apply { writeBytes(magic + ByteArray(size - 4)) }
    private val ttf = byteArrayOf(0, 1, 0, 0)

    @Test fun usesGameFontAsAbsolutePath() {
        val dir = tmp.newFolder()
        val f = font(File(dir, "DEFAULT.TTF"), ttf)
        val sys = font(File(tmp.root, "sys.ttf"), ttf)
        assertEquals(f.absolutePath, FontPicker.pick(dir, listOf(sys)))
    }

    @Test fun badMagicFallsBackToSystem() {
        val dir = tmp.newFolder()
        File(dir, "default.ttf").writeBytes(ByteArray(8192) { 'x'.code.toByte() })
        val sys = font(File(tmp.root, "sys.ttf"), ttf)
        assertEquals(sys.absolutePath, FontPicker.pick(dir, listOf(File("/nope.ttf"), sys)))
    }

    @Test fun tinyFileFallsBackToSystem() {
        val dir = tmp.newFolder()
        font(File(dir, "default.ttf"), ttf, size = 100)
        val sys = font(File(tmp.root, "sys.ttf"), "OTTO".toByteArray())
        assertEquals(sys.absolutePath, FontPicker.pick(dir, listOf(sys)))
    }

    @Test fun missingGameFontUsesSystem() {
        val sys = font(File(tmp.root, "sys.ttc"), "ttcf".toByteArray())
        assertEquals(sys.absolutePath, FontPicker.pick(tmp.newFolder(), listOf(sys)))
    }
}
