package com.aurns.player.data

import android.net.Uri
import org.json.JSONArray
import org.json.JSONObject
import kotlin.math.abs

data class UserPlaylist(
    val id: String,
    val name: String,
    val trackKeys: List<String> = emptyList()
)

object UserPlaylistStore {

    fun isOnlineKey(key: String?): Boolean {
        if (key.isNullOrBlank()) return false
        return key.startsWith("aurns://yt/") || key.startsWith("aurns://sp/")
    }

    private fun cleanOnlinePart(raw: String, maxLen: Int): String {
        return raw.replace("|", " ").replace("\r", " ").replace("\n", " ").trim().take(maxLen)
    }

    fun formatOnlineYtKey(videoId: String, title: String, artist: String = ""): String {
        val id = videoId.trim()
        if (id.length != 11) return ""
        val cleanTitle = cleanOnlinePart(title.ifBlank { id }, 160)
        val cleanArtist = cleanOnlinePart(artist, 80)
        val full = if (cleanArtist.isNotEmpty() && !cleanTitle.contains(" - ") &&
            !cleanArtist.equals("YouTube", ignoreCase = true)
        ) "$cleanArtist - $cleanTitle" else cleanTitle
        return "aurns://yt/$id|$full"
    }

    fun formatOnlineSpKey(artist: String, title: String): String {
        val a = cleanOnlinePart(artist, 90)
        val t = cleanOnlinePart(title, 150)
        if (t.isEmpty() && a.isEmpty()) return ""
        val full = if (a.isNotEmpty() && t.isNotEmpty()) "$a - $t" else t.ifEmpty { a }
        return "aurns://sp/$full"
    }

    fun parseOnlineKey(key: String): Pair<String?, String>? {
        if (key.startsWith("aurns://yt/")) {
            val rest = key.removePrefix("aurns://yt/")
            val sep = rest.indexOf('|')
            if (sep == 11) {
                val id = rest.substring(0, 11)
                val title = rest.substring(12).trim().ifEmpty { id }
                return id to title
            }
            return null
        }
        if (key.startsWith("aurns://sp/")) {
            val title = key.removePrefix("aurns://sp/").trim()
            if (title.isNotEmpty()) return null to title
        }
        return null
    }

    fun buildOnlineTrackFromKey(key: String): Track? {
        val (ytId, fullTitle) = parseOnlineKey(key) ?: return null
        val dashIdx = fullTitle.indexOf(" - ")
        val artist = if (dashIdx > 0) fullTitle.substring(0, dashIdx).trim() else "Çevrimiçi"
        val stableId = -abs(key.hashCode().toLong()).let { if (it == 0L) 1L else it }
        val artUri = ytId?.let { Uri.parse("https://i.ytimg.com/vi/$it/mqdefault.jpg") }
        val dispArtist = if (artist.contains("Çevrimiçi")) artist else "$artist • Çevrimiçi"
        return Track(
            id = stableId,
            title = fullTitle,
            artist = dispArtist,
            durationSec = 0,
            path = key,
            uri = Uri.parse(key),
            albumArtUri = artUri,
            ytId = ytId
        )
    }

    fun buildOnlineYoutubeTrack(videoId: String, title: String, artist: String = ""): Track? {
        val key = formatOnlineYtKey(videoId, title, artist)
        return if (key.isNotEmpty()) buildOnlineTrackFromKey(key) else null
    }

    fun createPlaylist(
        lists: List<UserPlaylist>,
        rawName: String,
        explicitId: String? = null
    ): Pair<List<UserPlaylist>, UserPlaylist?> {
        val clean = rawName.trim().take(80)
        if (clean.isEmpty()) return lists to null

        val id = explicitId?.takeIf { it.isNotBlank() }
            ?: run {
                var idx = lists.size + 1
                var cand: String
                do {
                    cand = "pl_${System.currentTimeMillis()}_${idx++}"
                } while (lists.any { it.id == cand })
                cand
            }

        val created = UserPlaylist(id = id, name = clean, trackKeys = emptyList())
        return (lists + created) to created
    }

    fun renamePlaylist(lists: List<UserPlaylist>, id: String, newName: String): List<UserPlaylist> {
        val clean = newName.trim().take(80)
        if (clean.isEmpty()) return lists
        return lists.map { if (it.id == id) it.copy(name = clean) else it }
    }

    fun deletePlaylist(lists: List<UserPlaylist>, id: String): List<UserPlaylist> {
        return lists.filterNot { it.id == id }
    }

    fun addTracksToPlaylist(
        lists: List<UserPlaylist>,
        playlistId: String,
        keysToAdd: List<String>
    ): List<UserPlaylist> {
        val cleanKeys = keysToAdd.map { it.trim() }.filter { it.isNotEmpty() }
        if (cleanKeys.isEmpty()) return lists
        return lists.map { pl ->
            if (pl.id != playlistId) {
                pl
            } else {
                val existing = pl.trackKeys.toHashSet()
                val appended = pl.trackKeys.toMutableList()
                for (k in cleanKeys) {
                    if (existing.add(k)) {
                        appended.add(k)
                    }
                }
                pl.copy(trackKeys = appended)
            }
        }
    }

    fun removeTrackFromPlaylist(
        lists: List<UserPlaylist>,
        playlistId: String,
        trackKey: String
    ): List<UserPlaylist> {
        return lists.map { pl ->
            if (pl.id != playlistId) pl else pl.copy(trackKeys = pl.trackKeys.filterNot { it == trackKey })
        }
    }

    fun moveTrackInPlaylist(
        lists: List<UserPlaylist>,
        playlistId: String,
        fromIdx: Int,
        toIdx: Int
    ): List<UserPlaylist> {
        return lists.map { pl ->
            if (pl.id != playlistId ||
                fromIdx !in pl.trackKeys.indices ||
                toIdx !in pl.trackKeys.indices ||
                fromIdx == toIdx
            ) {
                pl
            } else {
                val mutable = pl.trackKeys.toMutableList()
                val moved = mutable.removeAt(fromIdx)
                mutable.add(toIdx, moved)
                pl.copy(trackKeys = mutable)
            }
        }
    }

    fun removeTrackEverywhere(lists: List<UserPlaylist>, trackKey: String): List<UserPlaylist> {
        if (trackKey.isBlank()) return lists
        return lists.map { pl ->
            if (trackKey in pl.trackKeys) {
                pl.copy(trackKeys = pl.trackKeys.filterNot { it == trackKey })
            } else {
                pl
            }
        }
    }

    fun replaceTrackAt(
        lists: List<UserPlaylist>,
        playlistId: String,
        index: Int,
        newKey: String
    ): List<UserPlaylist> {
        val cleanKey = newKey.trim()
        if (cleanKey.isEmpty()) return lists
        return lists.map { pl ->
            if (pl.id != playlistId || index !in pl.trackKeys.indices) {
                pl
            } else {
                val updated = ArrayList<String>(pl.trackKeys.size)
                for (i in pl.trackKeys.indices) {
                    if (i == index) {
                        updated.add(cleanKey)
                    } else if (pl.trackKeys[i] != cleanKey) {
                        updated.add(pl.trackKeys[i])
                    }
                }
                pl.copy(trackKeys = updated)
            }
        }
    }

    fun promoteOnlineTrack(
        lists: List<UserPlaylist>,
        playlistId: String,
        onlineKey: String,
        localTrackKey: String
    ): List<UserPlaylist> {
        if (onlineKey.isBlank() || localTrackKey.isBlank()) return lists
        val pl = lists.firstOrNull { it.id == playlistId } ?: return lists
        val idx = pl.trackKeys.indexOfFirst { it == onlineKey }
        if (idx < 0) return lists
        return replaceTrackAt(lists, playlistId, idx, localTrackKey)
    }

    fun promoteMatchingOnlineTracks(
        lists: List<UserPlaylist>,
        localTrackKey: String,
        localMatch: TrackMatchInput,
        playlistId: String? = null
    ): List<UserPlaylist> {
        val cleanLocalKey = localTrackKey.trim()
        if (cleanLocalKey.isEmpty()) return lists
        val singleMatchList = listOf(localMatch)
        return lists.map { pl ->
            if (playlistId != null && pl.id != playlistId) {
                pl
            } else {
                var changed = false
                var insertedLocal = false
                val updated = ArrayList<String>(pl.trackKeys.size)
                for (key in pl.trackKeys) {
                    if (isOnlineKey(key)) {
                        val parsed = parseOnlineKey(key)
                        val isMatch = if (parsed != null) {
                            val (ytId, title) = parsed
                            if (!ytId.isNullOrBlank()) {
                                MusicScanner.findExactLocalTrackForYoutubeMeta(singleMatchList, title, ytId) == 0
                            } else {
                                MusicScanner.isSameTrackMeta(localMatch, title, null)
                            }
                        } else {
                            false
                        }
                        if (isMatch) {
                            changed = true
                            if (!insertedLocal) {
                                updated.add(cleanLocalKey)
                                insertedLocal = true
                            }
                            continue
                        }
                    }
                    updated.add(key)
                }
                if (!changed) {
                    pl
                } else {
                    val deduped = ArrayList<String>(updated.size)
                    var seenLocal = false
                    for (k in updated) {
                        if (k == cleanLocalKey) {
                            if (!seenLocal) {
                                deduped.add(k)
                                seenLocal = true
                            }
                        } else {
                            deduped.add(k)
                        }
                    }
                    pl.copy(trackKeys = deduped)
                }
            }
        }
    }

    fun promoteMatchingOnlineTracks(
        lists: List<UserPlaylist>,
        localTrack: Track,
        playlistId: String? = null
    ): List<UserPlaylist> {
        return promoteMatchingOnlineTracks(
            lists = lists,
            localTrackKey = trackKeyFor(localTrack),
            localMatch = TrackMatchInput(
                title = localTrack.title,
                artist = localTrack.artist,
                ytId = localTrack.ytId,
                path = localTrack.path
            ),
            playlistId = playlistId
        )
    }

    fun trackKeyFor(track: Track): String {
        return track.path.ifBlank { track.uri.toString() }
    }

    fun <T> resolvePlaylistItems(
        playlist: UserPlaylist,
        items: List<T>,
        primaryKey: (T) -> String,
        fallbackKey: (T) -> String = { "" }
    ): List<T> {
        if (playlist.trackKeys.isEmpty() || items.isEmpty()) return emptyList()
        val byKey = HashMap<String, T>(items.size * 2)
        for (item in items) {
            val fb = fallbackKey(item)
            if (fb.isNotBlank()) byKey[fb] = item
            val pk = primaryKey(item)
            if (pk.isNotBlank()) byKey[pk] = item
        }
        return playlist.trackKeys.mapNotNull { key -> byKey[key] }
    }

    fun resolvePlaylistTracks(playlist: UserPlaylist, allTracks: List<Track>): List<Track> {
        if (playlist.trackKeys.isEmpty()) return emptyList()
        val byKey = HashMap<String, Track>(allTracks.size * 2)
        for (item in allTracks) {
            val fb = item.uri.toString()
            if (fb.isNotBlank()) byKey[fb] = item
            if (item.path.isNotBlank()) byKey[item.path] = item
        }
        val out = ArrayList<Track>(playlist.trackKeys.size)
        for (key in playlist.trackKeys) {
            if (isOnlineKey(key)) {
                val (ytId, title) = parseOnlineKey(key) ?: continue
                val localIdx = if (!ytId.isNullOrBlank()) {
                    MusicScanner.findExactLocalTrackForYoutube(allTracks, title, ytId)
                } else {
                    MusicScanner.findBestTrackMatch(allTracks, title, null)
                }
                if (localIdx in allTracks.indices) {
                    out.add(allTracks[localIdx])
                } else {
                    buildOnlineTrackFromKey(key)?.let { out.add(it) }
                }
            } else {
                byKey[key]?.let { out.add(it) }
            }
        }
        return out
    }

    fun toJsonString(lists: List<UserPlaylist>): String {
        val arr = JSONArray()
        for (pl in lists) {
            val obj = JSONObject()
            obj.put("id", pl.id)
            obj.put("name", pl.name)
            val trArr = JSONArray()
            for (k in pl.trackKeys) {
                trArr.put(k)
            }
            obj.put("tracks", trArr)
            arr.put(obj)
        }
        return JSONObject().put("playlists", arr).toString()
    }

    fun fromJsonString(raw: String): List<UserPlaylist> {
        if (raw.isBlank()) return emptyList()
        return try {
            val root = JSONObject(raw)
            val arr = root.optJSONArray("playlists") ?: return emptyList()
            val out = mutableListOf<UserPlaylist>()
            val seenIds = HashSet<String>()
            for (i in 0 until arr.length()) {
                val obj = arr.optJSONObject(i) ?: continue
                val id = obj.optString("id", "").trim()
                val name = obj.optString("name", "").trim()
                if (id.isEmpty() || name.isEmpty() || !seenIds.add(id)) continue
                val trArr = obj.optJSONArray("tracks")
                val keys = mutableListOf<String>()
                val seenKeys = HashSet<String>()
                if (trArr != null) {
                    for (j in 0 until trArr.length()) {
                        val k = trArr.optString(j, "").trim()
                        if (k.isNotEmpty() && seenKeys.add(k)) {
                            keys.add(k)
                        }
                    }
                }
                out.add(UserPlaylist(id = id, name = name, trackKeys = keys))
            }
            out
        } catch (_: Exception) {
            emptyList()
        }
    }
}
