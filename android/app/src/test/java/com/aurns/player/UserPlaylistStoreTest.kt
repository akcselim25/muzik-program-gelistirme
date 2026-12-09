package com.aurns.player

import com.aurns.player.data.TrackMatchInput
import com.aurns.player.data.UserPlaylistStore
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class UserPlaylistStoreTest {

    @Test
    fun unlimitedCreateRenameDelete_worksWithoutCap() {
        var lists = emptyList<com.aurns.player.data.UserPlaylist>()
        for (i in 1..25) {
            val (next, created) = UserPlaylistStore.createPlaylist(lists, "Liste #$i")
            assertNotNull(created)
            lists = next
        }
        assertEquals(25, lists.size)

        val (unchanged, blankCreated) = UserPlaylistStore.createPlaylist(lists, "   ")
        assertNull(blankCreated)
        assertEquals(25, unchanged.size)

        val firstId = lists.first().id
        val renamed = UserPlaylistStore.renamePlaylist(lists, firstId, "Gece Sürüşü")
        assertEquals("Gece Sürüşü", renamed.first().name)

        val deleted = UserPlaylistStore.deletePlaylist(renamed, lists.last().id)
        assertEquals(24, deleted.size)
        assertFalse(deleted.any { it.id == lists.last().id })
    }

    @Test
    fun addMoveRemoveAndJsonRoundTrip_preservesOrderAndDeduplicates() {
        val (l1, pl1) = UserPlaylistStore.createPlaylist(emptyList(), "Favoriler", explicitId = "pl_fav")
        val (l2, pl2) = UserPlaylistStore.createPlaylist(l1, "Antrenman", explicitId = "pl_gym")
        assertNotNull(pl1)
        assertNotNull(pl2)

        var lists = UserPlaylistStore.addTracksToPlaylist(
            l2,
            "pl_fav",
            listOf("/music/a.m4a", "/music/b.mp3", "/music/a.m4a", "/music/c.flac")
        )
        lists = UserPlaylistStore.addTracksToPlaylist(lists, "pl_gym", listOf("/music/b.mp3"))

        assertEquals(listOf("/music/a.m4a", "/music/b.mp3", "/music/c.flac"), lists[0].trackKeys)

        lists = UserPlaylistStore.moveTrackInPlaylist(lists, "pl_fav", 2, 0)
        assertEquals(listOf("/music/c.flac", "/music/a.m4a", "/music/b.mp3"), lists[0].trackKeys)

        val json = UserPlaylistStore.toJsonString(lists)
        val parsed = UserPlaylistStore.fromJsonString(json)
        assertEquals(2, parsed.size)
        assertEquals("Favoriler", parsed[0].name)
        assertEquals(listOf("/music/c.flac", "/music/a.m4a", "/music/b.mp3"), parsed[0].trackKeys)

        val cleaned = UserPlaylistStore.removeTrackEverywhere(parsed, "/music/b.mp3")
        assertEquals(listOf("/music/c.flac", "/music/a.m4a"), cleaned[0].trackKeys)
        assertTrue(cleaned[1].trackKeys.isEmpty())
    }

    @Test
    fun resolvePlaylistItems_mapsPathsAndFallbacksInOrder() {
        data class StubTrack(val id: Long, val path: String, val uri: String)
        val library = listOf(
            StubTrack(1L, "/music/one.m4a", "content://media/1"),
            StubTrack(2L, "", "content://media/2"),
            StubTrack(3L, "/music/three.mp3", "content://media/3")
        )
        val (lists, pl) = UserPlaylistStore.createPlaylist(emptyList(), "Yol", explicitId = "pl_road")
        assertNotNull(pl)
        val updated = UserPlaylistStore.addTracksToPlaylist(
            lists,
            "pl_road",
            listOf("/music/three.mp3", "content://media/2", "/music/missing.mp3", "/music/one.m4a")
        )
        val resolved = UserPlaylistStore.resolvePlaylistItems(
            playlist = updated.first(),
            items = library,
            primaryKey = { it.path },
            fallbackKey = { it.uri }
        )
        assertEquals(listOf(3L, 2L, 1L), resolved.map { it.id })
    }

    @Test
    fun onlinePlaylistKeysAndSpotifyParser_roundtripCleanly() {
        val ytKey = UserPlaylistStore.formatOnlineYtKey("dQw4w9WgXcQ", "Halbuki", "Yalın")
        assertTrue(UserPlaylistStore.isOnlineKey(ytKey))
        val parsedYt = UserPlaylistStore.parseOnlineKey(ytKey)
        assertEquals("dQw4w9WgXcQ", parsedYt?.first)
        assertEquals("Yalın - Halbuki", parsedYt?.second)

        val spKey = UserPlaylistStore.formatOnlineSpKey("Tate McRae", "Housewife")
        assertTrue(UserPlaylistStore.isOnlineKey(spKey))
        val parsedSp = UserPlaylistStore.parseOnlineKey(spKey)
        assertNull(parsedSp?.first)
        assertEquals("Tate McRae - Housewife", parsedSp?.second)

        val spUrl = com.aurns.player.downloader.InnertubeResolver.parseSpotifyUrl(
            "https://open.spotify.com/intl-tr/playlist/37i9dQZF1DXcBWIGoYBM5M?si=xyz"
        )
        assertEquals("playlist" to "37i9dQZF1DXcBWIGoYBM5M", spUrl)

        val html = """
            <html><body><script id="__NEXT_DATA__" type="application/json">
            {"props":{"pageProps":{"state":{"data":{"entity":{"name":"Gece Modu","trackList":[
            {"title":"Işıklı Yol","subtitle":"İzel,\u00A0Ercan","duration":259000},
            {"title":"Halbuki","subtitle":"Yalın","duration":203000}]}}}}}}
            </script></body></html>
        """.trimIndent()
        val parsedHtml = com.aurns.player.downloader.InnertubeResolver.parseSpotifyEmbedHtml(html)
        assertNotNull(parsedHtml)
        assertEquals("Gece Modu", parsedHtml!!.name)
        assertEquals(2, parsedHtml.tracks.size)
        assertEquals("İzel, Ercan", parsedHtml.tracks[0].artist)
        assertEquals(259, parsedHtml.tracks[0].durationSec)
    }

    @Test
    fun replaceTrackAtAndPromoteOnlineTracks_replacesInPlaceAndDeduplicates() {
        val spKey1 = UserPlaylistStore.formatOnlineSpKey("MTT17", "SONBAHAR 2.0")
        val spKey2 = UserPlaylistStore.formatOnlineSpKey("Teoman", "Papatya")
        val ytKey = UserPlaylistStore.formatOnlineYtKey("dQw4w9WgXcQ", "Halbuki", "Yalın")

        val (l1, _) = UserPlaylistStore.createPlaylist(emptyList(), "Karma", explicitId = "pl_mix")
        var lists = UserPlaylistStore.addTracksToPlaylist(
            l1,
            "pl_mix",
            listOf("/music/first.mp3", spKey1, ytKey, spKey2, "/music/existing.mp3")
        )

        // replaceTrackAt sınır dışı indekste veya boş anahtarda listeyi bozmaz
        assertEquals(lists, UserPlaylistStore.replaceTrackAt(lists, "pl_mix", 99, "/music/x.mp3"))
        assertEquals(lists, UserPlaylistStore.replaceTrackAt(lists, "pl_mix", 1, "   "))

        // Var olan bir yerel yolu daha erken indekse koyduğumuzda duplicate temizlenir, yeni konum korunur
        val movedByReplace = UserPlaylistStore.replaceTrackAt(lists, "pl_mix", 1, "/music/existing.mp3")
        assertEquals(
            listOf("/music/first.mp3", "/music/existing.mp3", ytKey, spKey2),
            movedByReplace.first().trackKeys
        )

        // promoteOnlineTrack belirli online anahtarı kendi indeksinde yerel dosyaya dönüştürür
        val promotedSingle = UserPlaylistStore.promoteOnlineTrack(
            lists = lists,
            playlistId = "pl_mix",
            onlineKey = spKey1,
            localTrackKey = "/storage/Music/Aurns/MTT17 - SONBAHAR 2.0.m4a"
        )
        assertEquals(
            listOf("/music/first.mp3", "/storage/Music/Aurns/MTT17 - SONBAHAR 2.0.m4a", ytKey, spKey2, "/music/existing.mp3"),
            promotedSingle.first().trackKeys
        )

        // promoteMatchingOnlineTracks saf JVM TrackMatchInput ile eşleşen aurns:// kaydını yerinde dönüştürür
        lists = UserPlaylistStore.promoteMatchingOnlineTracks(
            lists = promotedSingle,
            localTrackKey = "/storage/Music/Aurns/Yalın - Halbuki [dQw4w9WgXcQ].m4a",
            localMatch = TrackMatchInput(
                title = "Yalın - Halbuki",
                artist = "Yalın",
                ytId = "dQw4w9WgXcQ",
                path = "/storage/Music/Aurns/Yalın - Halbuki [dQw4w9WgXcQ].m4a"
            )
        )
        assertEquals(
            listOf(
                "/music/first.mp3",
                "/storage/Music/Aurns/MTT17 - SONBAHAR 2.0.m4a",
                "/storage/Music/Aurns/Yalın - Halbuki [dQw4w9WgXcQ].m4a",
                spKey2,
                "/music/existing.mp3"
            ),
            lists.first().trackKeys
        )
    }
}
