package com.vnplayer.library

import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File

class EngineDetectorTest {
    @get:Rule val tmp = TemporaryFolder()

    private fun game(vararg files: String): File {
        val dir = tmp.newFolder()
        files.forEach { File(dir, it).apply { parentFile.mkdirs(); writeBytes(ByteArray(4)) } }
        return dir
    }

    private fun engineOf(dir: File) = (EngineDetector.detect(dir) as EngineDetector.Result.Found).engine

    @Test fun renpyWithRpa() = assertEquals(Engine.RENPY, engineOf(game("game/archive.rpa", "MyGame.exe")))
    @Test fun renpyWithRuntime() = assertEquals(Engine.RENPY, engineOf(game("renpy/main.py", "game/options.rpyc")))
    @Test fun renpyWithTxtFilesIsStillRenpy() =
        assertEquals(Engine.RENPY, engineOf(game("game/script.rpyc", "README.txt", "0.txt")))
    @Test fun kirikiriXp3() = assertEquals(Engine.KIRIKIRI, engineOf(game("data.xp3", "patch.xp3", "game.exe")))
    @Test fun hunexHfa() = assertEquals(Engine.HUNEX, engineOf(game("data00000.hfa", "mahoyo.exe")))
    @Test fun hunexWithTxtIsStillHunex() =
        assertEquals(Engine.HUNEX, engineOf(game("data00100.hfa", "0.txt")))
    @Test fun nscripterDat() = assertEquals(Engine.NSCRIPTER, engineOf(game("nscript.dat", "arc.nsa")))
    @Test fun nscripterTxt() = assertEquals(Engine.NSCRIPTER, engineOf(game("00.txt", "default.ttf")))
    @Test fun nscripterOnlyArchive() = assertEquals(Engine.NSCRIPTER, engineOf(game("arc1.nsa")))

    @Test fun higurashiGameFolder() {
        val dir = game("HigurashiEp01.exe", "HigurashiEp01_Data/StreamingAssets/Update/flow.txt",
            "HigurashiEp01_Data/StreamingAssets/CG/black.png", "HigurashiEp01_Data/tips.json")
        val r = EngineDetector.detect(dir) as EngineDetector.Result.Found
        assertEquals(Engine.MANGAGAMER, r.engine)
        assertEquals("StreamingAssets", r.gameDir.name)
        assertEquals("Higurashi Ch.1 Onikakushi", GameTitle.fromFolder(r.gameDir))
    }

    @Test fun higurashiStreamingAssetsOnly() {
        val dir = game("Update/init.txt", "Update/onik_000.txt", "CG/black.png")
        val r = EngineDetector.detect(dir) as EngineDetector.Result.Found
        assertEquals(Engine.MANGAGAMER, r.engine)
        assertEquals(dir, r.gameDir)
    }

    @Test fun steamReleaseWithCompiledScriptsOnly() {
        val dir = game("HigurashiEp01.exe", "HigurashiEp01_Data/StreamingAssets/CompiledScripts/flow.mg",
            "HigurashiEp01_Data/StreamingAssets/CompiledScripts/onik_000.mg",
            "HigurashiEp01_Data/StreamingAssets/Update/readme.txt", "HigurashiEp01_Data/StreamingAssets/CG/black.png")
        val r = EngineDetector.detect(dir) as EngineDetector.Result.Found
        assertEquals(Engine.MANGAGAMER, r.engine)
        assertEquals("StreamingAssets", r.gameDir.name)
    }

    @Test fun steamReleaseWithCompiledUpdateScripts() {
        val dir = game("HigurashiEp01_Data/StreamingAssets/CompiledUpdateScripts/FLOW.MG")
        assertEquals(Engine.MANGAGAMER, engineOf(dir))
    }

    @Test fun unityGameWithoutScriptsExplainsWhatItFound() {
        val dir = game("HigurashiEp01.exe", "HigurashiEp01_Data/StreamingAssets/BGM/a.ogg")
        val r = EngineDetector.detect(dir) as EngineDetector.Result.NotFound
        assertTrue(r.reason, r.reason.contains("StreamingAssets") && r.reason.contains("BGM"))
    }

    @Test fun updateFolderWithoutFlowIsNotHigurashi() =
        assertTrue(EngineDetector.detect(game("Update/readme.txt")) is EngineDetector.Result.NotFound)

    @Test fun gameOneLevelDown() {
        val parent = tmp.newFolder()
        File(parent, "Inner/data.xp3").apply { parentFile.mkdirs(); writeText("x") }
        val r = EngineDetector.detect(parent) as EngineDetector.Result.Found
        assertEquals(Engine.KIRIKIRI, r.engine)
        assertEquals("Inner", r.gameDir.name)
    }

    @Test fun unknownFolder() =
        assertTrue(EngineDetector.detect(game("photo.jpg", "notes.doc")) is EngineDetector.Result.NotFound)

    @Test fun japaneseScriptIsSjis() {
        val dir = tmp.newFolder()
        File(dir, "0.txt").writeBytes("*define\nこんにちは世界\n".repeat(50).toByteArray(charset("Shift_JIS")))
        assertEquals(TextEncoding.SJIS, EngineDetector.detectNscripterEncoding(dir))
    }

    @Test fun encryptedJapaneseScriptIsSjis() {
        val dir = tmp.newFolder()
        val plain = "ありがとうカタカナ\n".repeat(50).toByteArray(charset("Shift_JIS"))
        File(dir, "nscript.dat").writeBytes(ByteArray(plain.size) { (plain[it].toInt() xor 0x84).toByte() })
        assertEquals(TextEncoding.SJIS, EngineDetector.detectNscripterEncoding(dir))
    }

    @Test fun chineseScriptIsGbk() {
        val dir = tmp.newFolder()
        File(dir, "0.txt").writeBytes("*define\n你好世界欢迎光临\n".repeat(50).toByteArray(charset("GBK")))
        assertEquals(TextEncoding.GBK, EngineDetector.detectNscripterEncoding(dir))
    }

    @Test fun englishScriptIsSjis() {
        val dir = tmp.newFolder()
        File(dir, "0.txt").writeText("*define\nHello world, this is an English game.\n".repeat(50))
        assertEquals(TextEncoding.SJIS, EngineDetector.detectNscripterEncoding(dir))
    }
}
