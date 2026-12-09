package com.aurns.player

import com.aurns.player.data.TrackMatchInput
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder

class UpdateAndPlaylistHelpersTest {

    @Rule
    @JvmField
    val tempFolder = TemporaryFolder()

    @Test
    fun compareSemVer_handlesPrefixesAndMultiDigitSegments() {
        assertTrue(UpdateHelpers.compareSemVer("1.4.5", "1.4.4") > 0)
        assertTrue(UpdateHelpers.compareSemVer("v1.4.10", "1.4.4") > 0)
        assertTrue(UpdateHelpers.compareSemVer("V2.0.0", "1.9.9") > 0)
        assertEquals(0, UpdateHelpers.compareSemVer("v1.4.4-rc1", "1.4.4"))
        assertTrue(UpdateHelpers.compareSemVer("1.4.3", "1.4.4") < 0)
    }

    @Test
    fun parseVersionManifest_parsesValidAndRejectsHtmlPortal() {
        val manifest = "\uFEFFv1.4.5\nhttps://aurns.pages.dev/Aurns.apk\n• Jam host kilidi düzeltildi\n• Testler eklendi"
        val parsed = UpdateHelpers.parseVersionManifest(manifest, "1.4.4")
        assertNotNull(parsed)
        assertEquals("1.4.5", parsed!!.version)
        assertEquals("https://aurns.pages.dev/Aurns.apk", parsed.downloadUrl)
        assertTrue(parsed.hasUpdate)
        assertFalse(parsed.changelog.contains("https://"))
        assertTrue(parsed.changelog.contains("Jam host kilidi"))

        val sameVer = UpdateHelpers.parseVersionManifest("1.4.4\nNotlar", "1.4.4")
        assertNotNull(sameVer)
        assertFalse(sameVer!!.hasUpdate)

        assertNull(UpdateHelpers.parseVersionManifest("<!DOCTYPE html><html><body>Cloudflare</body></html>", "1.4.4"))
        assertNull(UpdateHelpers.parseVersionManifest("   \n  ", "1.4.4"))
    }

    @Test
    fun hasValidApkHeader_validatesMagicBytesAndMinimumSize() {
        val validApk = tempFolder.newFile("valid.apk")
        validApk.outputStream().use { out ->
            out.write(byteArrayOf(0x50, 0x4B, 0x03, 0x04))
            out.write(ByteArray(500_050))
        }
        assertTrue(UpdateHelpers.hasValidApkHeader(validApk))

        val htmlOver500K = tempFolder.newFile("portal.apk")
        htmlOver500K.outputStream().use { out ->
            out.write("<!DOCTYPE html>".toByteArray())
            out.write(ByteArray(510_000))
        }
        assertFalse(UpdateHelpers.hasValidApkHeader(htmlOver500K))

        val truncatedZip = tempFolder.newFile("truncated.apk")
        truncatedZip.writeBytes(byteArrayOf(0x50, 0x4B, 0x03, 0x04, 0x00))
        assertFalse(UpdateHelpers.hasValidApkHeader(truncatedZip))
    }

    @Test
    fun playlistHelpers_extractsYouTubeIdsFromUrlsSafely() {
        assertEquals(
            "dQw4w9WgXcQ",
            PlaylistHelpers.extractYouTubeId("https://www.youtube.com/watch?v=dQw4w9WgXcQ&list=PL123")
        )
        assertEquals(
            "9bZkp7q19f0",
            PlaylistHelpers.extractYouTubeId("https://youtu.be/9bZkp7q19f0?si=abc")
        )
        assertEquals(
            "kJQP7kiw5Fk",
            PlaylistHelpers.extractYouTubeId("https://youtube.com/shorts/kJQP7kiw5Fk?feature=share")
        )
        assertNull(PlaylistHelpers.extractYouTubeId("https://example.com/?inv=12345678901"))
    }

    @Test
    fun playlistHelpers_roundTripsSmartM3u8ExportAndImport() {
        val exportedText = PlaylistHelpers.buildM3u8Content(
            listOf(
                M3uTrackEntry("Tarkan - Şımarık", "/music/Tarkan - Simarik [abcDEF12345].m4a", "abcDEF12345"),
                M3uTrackEntry("Sezen Aksu - Gülümse", "https://www.youtube.com/watch?v=xYz98765432", "xYz98765432"),
                M3uTrackEntry("Sezen Aksu - Gülümse", "https://www.youtube.com/watch?v=xYz98765432", "xYz98765432")
            ),
            playlistName = "Gece Arabası"
        )
        assertTrue(exportedText.startsWith("#EXTM3U\n"))
        assertTrue(exportedText.contains("#PLAYLIST:Gece Arabası\n"))
        assertTrue(exportedText.contains("#EXTAURNS:YTID=abcDEF12345"))

        val localLibrary = listOf(
            TrackMatchInput("Şımarık", "Tarkan", ytId = "abcDEF12345", path = "/sdcard/simarik.m4a")
        )
        val imported = PlaylistHelpers.parseM3u8Lines(exportedText.lines(), localLibrary)
        assertEquals("Gece Arabası", imported.playlistName)
        assertEquals(1, imported.matchedCount)
        assertEquals(listOf(0), imported.matchedIndices)
        assertEquals(1, imported.missingTracks.size) // yinelenen Sezen Aksu bir kez sayılmalı
        assertEquals("xYz98765432", imported.missingTracks[0].ytId)
    }

    @Test
    fun playlistHelpers_mergePreservingOrderAppliesReorderAndFiltersHidden() {
        data class Item(val id: Long, val path: String)

        val scanned = listOf(
            Item(1L, "/a.mp3"),
            Item(2L, "/b.mp3"),
            Item(3L, "/c.mp3"),
            Item(4L, "/d.mp3")
        )
        val merged = PlaylistHelpers.mergePreservingOrder(
            scanned = scanned,
            preferredKeys = listOf("/c.mp3", "/a.mp3"),
            keySelector = { it.path },
            idSelector = { it.id },
            hiddenIds = setOf(2L)
        )
        assertEquals(listOf(3L, 1L, 4L), merged.map { it.id })

        val mergedTop = PlaylistHelpers.mergePreservingOrder(
            scanned = scanned,
            preferredKeys = listOf("/c.mp3", "/a.mp3"),
            keySelector = { it.path },
            idSelector = { it.id },
            hiddenIds = setOf(2L),
            newItemsFirst = true
        )
        assertEquals(listOf(4L, 3L, 1L), mergedTop.map { it.id })
    }

    @Test
    fun musicScanner_matchesSearchTokensHandlesTurkishAndReversedWords() {
        assertTrue(com.aurns.player.data.MusicScanner.matchesSearchTokens("Şımarık", "Tarkan", "tarkan simarik"))
        assertTrue(com.aurns.player.data.MusicScanner.matchesSearchTokens("Bir Derdim Var", "Mor ve Ötesi", "derdim otesi"))
        assertFalse(com.aurns.player.data.MusicScanner.matchesSearchTokens("Şımarık", "Tarkan", "tarkan gulumse"))
    }
}
