package com.aurns.player.data

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class MusicScannerTest {

    @Test
    fun normalizeForMatch_foldsTurkishCharsAndStripsNoise() {
        assertEquals(
            "sezen aksu gulunce",
            MusicScanner.normalizeForMatch("ŞEzen Aksu - Gülünce (Official Video) [dQw4w9WgXcQ]")
        )
        assertEquals(
            "cilekli isik",
            MusicScanner.normalizeForMatch("Çilekli IŞIK (Resmi Klip) [4K]")
        )
        assertEquals(
            "istanbul un sarkisi",
            MusicScanner.normalizeForMatch("İSTANBUL'un Şarkısı (Lyrics)")
        )
    }

    @Test
    fun extractYouTubeId_supportsBracketFormatsAndSkipsPlainWords() {
        assertEquals(
            "dQw4w9WgXcQ",
            MusicScanner.extractYouTubeId("/storage/Music/Rick Astley - Never Gonna Give You Up [dQw4w9WgXcQ].m4a")
        )
        assertEquals(
            "9bZkp7q19f0",
            MusicScanner.extractYouTubeId("C:\\Users\\test\\Music\\Gangnam Style [_9bZkp7q19f0_].mp3")
        )
        assertEquals(
            "kJQP7kiw5Fk",
            MusicScanner.extractYouTubeId("Luis Fonsi - Despacito (kJQP7kiw5Fk).opus")
        )
        assertNull(
            MusicScanner.extractYouTubeId("Tarkan - Kuzu Kuzu (Celebration).mp3")
        )
        assertNull(
            MusicScanner.extractYouTubeId("No Id At All (2024 Remix).wav")
        )
    }

    @Test
    fun extractYouTubeId_supportsUrlsAndRejectsInvalidUrls() {
        assertEquals(
            "dQw4w9WgXcQ",
            MusicScanner.extractYouTubeId("https://www.youtube.com/watch?v=dQw4w9WgXcQ&list=PL123")
        )
        assertEquals(
            "9bZkp7q19f0",
            MusicScanner.extractYouTubeId("https://youtu.be/9bZkp7q19f0?si=abc")
        )
        assertEquals(
            "kJQP7kiw5Fk",
            MusicScanner.extractYouTubeId("https://youtube.com/shorts/kJQP7kiw5Fk?feature=share")
        )
        assertNull(
            MusicScanner.extractYouTubeId("https://example.com/?inv=12345678901")
        )
    }

    @Test
    fun cleanDisplayTitle_removesYouTubeSuffixAndUnderscores() {
        assertEquals(
            "Tarkan - Şımarık",
            MusicScanner.cleanDisplayTitle("Tarkan_-_Şımarık [abcDEF12345]")
        )
        assertEquals(
            "Barış Manço - Dağlar Dağlar",
            MusicScanner.cleanDisplayTitle("<unknown>", "Barış_Manço_-_Dağlar_Dağlar [_9bZkp7q19f0_].m4a")
        )
        assertEquals("Bilinmeyen Parça", MusicScanner.cleanDisplayTitle("", ""))
    }

    @Test
    fun splitArtistAndTitle_handlesHyphenatedTitlesAndGenericFallback() {
        val (artist1, title1) = MusicScanner.splitArtistAndTitle("Duman - Senden Daha Güzel", null)
        assertEquals("Duman", artist1)
        assertEquals("Duman - Senden Daha Güzel", title1)

        val (artist2, title2) = MusicScanner.splitArtistAndTitle("Senden Daha Güzel", "<unknown>")
        assertEquals("Yerel Parça", artist2)
        assertEquals("Senden Daha Güzel", title2)
    }

    @Test
    fun isSameTrackMeta_prefersYouTubeIdAndNormalizedMatch() {
        val track = TrackMatchInput(
            title = "Mor ve Ötesi - Bir Derdim Var",
            artist = "Mor ve Ötesi",
            ytId = null,
            path = "/music/Mor ve Ötesi - Bir Derdim Var [abc123XYZ_9].m4a"
        )
        assertTrue(MusicScanner.isSameTrackMeta(track, "Bambaşka Başlık", "abc123XYZ_9"))
        assertTrue(MusicScanner.isSameTrackMeta(track, "MOR VE ÖTESİ - BİR DERDİM VAR (Official Audio)", null))
        assertFalse(MusicScanner.isSameTrackMeta(track, "Mor ve Ötesi - Cambaz", null))
    }

    @Test
    fun findBestTrackMatchMeta_handlesArtistSongSwapAndRejectsFalseSubstrings() {
        val catalog = listOf(
            TrackMatchInput(title = "Tarkan - Dudu", artist = "Tarkan"),
            TrackMatchInput(title = "Bir Aşk Hikayesi (Akustik)", artist = "Kayahan"),
            TrackMatchInput(title = "Love Story", artist = "Taylor Swift")
        )

        // Ters Artist/Song sırası ("Şarkı - Sanatçı" vs "Sanatçı - Şarkı")
        assertEquals(0, MusicScanner.findBestTrackMatchMeta(catalog, "Dudu - Tarkan", null))

        // Akustik/Canlı token farkı ama Artist kimliği ortak
        assertEquals(1, MusicScanner.findBestTrackMatchMeta(catalog, "Kayahan - Bir Aşk Hikayesi", null))

        // Eski 5+ char substring bug'ı "Love Story"yi başka şarkıyla karıştırmamalı
        assertEquals(-1, MusicScanner.findBestTrackMatchMeta(catalog, "Storyteller - Unknown", null))
        assertEquals(-1, MusicScanner.findBestTrackMatchMeta(catalog, "Tarkan - Kuzu Kuzu", null))
    }

    @Test
    fun findExactLocalTrackForYoutubeMeta_rejectsRemixesAndDifferentVideoIds() {
        val catalog = listOf(
            TrackMatchInput(
                title = "Yalın - Halbuki",
                artist = "Yalın",
                ytId = "aBcDeF12345",
                path = "/music/Yalin - Halbuki [aBcDeF12345].m4a"
            ),
            TrackMatchInput(
                title = "Tarkan - Kuzu Kuzu",
                artist = "Tarkan",
                ytId = null,
                path = "/music/Tarkan - Kuzu Kuzu.mp3"
            )
        )

        assertEquals(0, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Yalın - Halbuki", "aBcDeF12345"))
        assertEquals(-1, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Yalın x Yung Ouzo - HALBUKİ X GODBLESS", "bCdEfG23456"))
        assertEquals(-1, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Motive x Yalın - YÜCE AŞK X HALBUKİ", "cDeFgH34567"))
        assertEquals(-1, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Yalın - Halbuki (Milli Versiyon)", "dEfGhI45678"))
        assertEquals(-1, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Yalın - Halbuki", "eFgHiJ56789"))

        // YouTube ID'siz yerel MP3 birebir eşleşir ama remix eşleşmez
        assertEquals(1, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Tarkan - Kuzu Kuzu (Official Video)", "fGhIjK67890"))
        assertEquals(-1, MusicScanner.findExactLocalTrackForYoutubeMeta(catalog, "Tarkan - Kuzu Kuzu Remix", "gHiJkL78901"))
    }
}
