package com.aurns.player.data

import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class PlaylistJsonImporterTest {

    @Test
    fun parseJsonPlaylists_supportsMultiSingleArrayBomAndInvalidJson() {
        val multiJson = "\uFEFF" + """
            {
              "playlists": [
                {"id": "pl_1", "name": "Playlist 🙃", "tracks": ["C:\\spotify\\BLOK3 - git.mp3", "aurns://sp/MTT17 - SONBAHAR 2.0"]},
                {"name": "", "tracks": ["D:\\Muzik\\Teoman - Papatya.m4a"]}
              ]
            }
        """.trimIndent()

        val multi = PlaylistJsonImporter.parseJsonPlaylists(multiJson, fallbackName = "Varsayılan")
        assertEquals(2, multi.size)
        assertEquals("pl_1", multi[0].id)
        assertEquals("Playlist 🙃", multi[0].name)
        assertEquals(2, multi[0].rawEntries.size)
        assertNull(multi[1].id)
        assertEquals("Varsayılan", multi[1].name)

        val singleJson = """{"name": "Gece", "tracks": ["C:\\Muzik\\01 - Tarkan - Şımarık.mp3"]}"""
        val single = PlaylistJsonImporter.parseJsonPlaylists(singleJson)
        assertEquals(1, single.size)
        assertEquals("Gece", single[0].name)

        val flatArrayJson = """["C:\\spotify\\A.mp3", "aurns://sp/B - C"]"""
        val flat = PlaylistJsonImporter.parseJsonPlaylists(flatArrayJson, fallbackName = "Düz Liste")
        assertEquals(1, flat.size)
        assertEquals("Düz Liste", flat[0].name)
        assertEquals(2, flat[0].rawEntries.size)

        assertTrue(PlaylistJsonImporter.parseJsonPlaylists("{bozuk").isEmpty())
        assertTrue(PlaylistJsonImporter.parseJsonPlaylists("   ").isEmpty())
    }

    @Test
    fun extractTrackMeta_preservesDotZeroTitlesAndStripsWindowsPathsNumbersAndYtIds() {
        val m1 = PlaylistJsonImporter.extractTrackMeta("aurns://sp/MTT17 - SONBAHAR 2.0")
        assertNotNull(m1)
        assertEquals("MTT17", m1!!.artist)
        assertEquals("SONBAHAR 2.0", m1.songTitle)
        assertEquals("MTT17 - SONBAHAR 2.0", m1.fullTitle)
        assertTrue(m1.isOnlineKey)

        val m2 = PlaylistJsonImporter.extractTrackMeta("""C:\spotify\Onur Can Özcan - İntihaşk(_ea-iYTl_teA_).m4a""")
        assertNotNull(m2)
        assertEquals("Onur Can Özcan", m2!!.artist)
        assertEquals("İntihaşk", m2.songTitle)
        assertEquals("ea-iYTl_teA", m2.ytId)

        val m3 = PlaylistJsonImporter.extractTrackMeta("""C:\spotify\Ferhat Göçer - Yıllarım Gitti - Kendimle Yüzleştim.mp3""")
        assertNotNull(m3)
        assertEquals("Ferhat Göçer", m3!!.artist)
        assertEquals("Yıllarım Gitti - Kendimle Yüzleştim", m3.songTitle)

        val m4 = PlaylistJsonImporter.extractTrackMeta("""\\NAS\Music\01 - Sezen Aksu - Gülümse.flac""")
        assertNotNull(m4)
        assertEquals("Sezen Aksu", m4!!.artist)
        assertEquals("Gülümse", m4.songTitle)

        val m5 = PlaylistJsonImporter.extractTrackMeta("""02. Duman - Senden Daha Güzel.mp3""")
        assertNotNull(m5)
        assertEquals("Duman", m5!!.artist)
        assertEquals("Senden Daha Güzel", m5.songTitle)

        val m6 = PlaylistJsonImporter.extractTrackMeta("""C:\spotify\BLOK3 - git.mp3""")
        assertNotNull(m6)
        assertEquals("BLOK3", m6!!.artist)
        assertEquals("git", m6.songTitle)

        val m7 = PlaylistJsonImporter.extractTrackMeta("""C:\spotify\rash - HA HA HA 2.0.mp3""")
        assertNotNull(m7)
        assertEquals("rash", m7!!.artist)
        assertEquals("HA HA HA 2.0", m7.songTitle)
    }

    @Test
    fun importJsonPlaylists_matchesLocalAndHandlesKeepOnlineVsDownloadMissing() {
        val rawJson = """
            {
              "playlists": [
                {
                  "id": "pl_win",
                  "name": "PC Aktarım",
                  "tracks": [
                    "C:\\spotify\\Onur Can Özcan - İntihaşk(_ea-iYTl_teA_).m4a",
                    "C:\\spotify\\Anathema - Flying - Remastered.mp3",
                    "aurns://sp/MTT17 - SONBAHAR 2.0"
                  ]
                }
              ]
            }
        """.trimIndent()

        val localLibrary = listOf(
            LocalLibraryCandidate(
                trackKey = "/storage/emulated/0/Music/Aurns/Intihask [ea-iYTl_teA].m4a",
                matchInput = TrackMatchInput(
                    title = "Onur Can Özcan - İntihaşk",
                    artist = "Onur Can Özcan",
                    ytId = "ea-iYTl_teA",
                    path = "/storage/emulated/0/Music/Aurns/Intihask [ea-iYTl_teA].m4a"
                )
            )
        )

        // Mod 1: "Sadece Ekle (İndirmeden Çal)" -> keepOnlineOnMissing = true
        val onlyAdd = PlaylistJsonImporter.importJsonPlaylists(
            rawJson = rawJson,
            localCandidates = localLibrary,
            keepOnlineOnMissing = true
        )
        assertEquals(1, onlyAdd.size)
        val resKeep = onlyAdd.first()
        assertEquals(1, resKeep.matchedLocalCount)
        assertEquals(2, resKeep.onlineCount)
        assertTrue(resKeep.missingDownloads.isEmpty())
        assertEquals(
            listOf(
                "/storage/emulated/0/Music/Aurns/Intihask [ea-iYTl_teA].m4a",
                "aurns://sp/Anathema - Flying - Remastered",
                "aurns://sp/MTT17 - SONBAHAR 2.0"
            ),
            resKeep.trackKeys
        )

        // Mod 2: "İndir ve Listeye Ekle" -> keepOnlineOnMissing = false
        val downloadMode = PlaylistJsonImporter.importJsonPlaylists(
            rawJson = rawJson,
            localCandidates = localLibrary,
            keepOnlineOnMissing = false
        )
        assertEquals(1, downloadMode.size)
        val resDl = downloadMode.first()
        assertEquals(1, resDl.matchedLocalCount)
        assertEquals(0, resDl.onlineCount)
        assertEquals(listOf("/storage/emulated/0/Music/Aurns/Intihask [ea-iYTl_teA].m4a"), resDl.trackKeys)
        assertEquals(2, resDl.missingDownloads.size)
        assertEquals("Anathema - Flying - Remastered", resDl.missingDownloads[0].title)
        assertEquals("aurns://sp/Anathema - Flying - Remastered", resDl.missingDownloads[0].onlineKey)
        assertEquals("MTT17 - SONBAHAR 2.0", resDl.missingDownloads[1].title)
    }
}
