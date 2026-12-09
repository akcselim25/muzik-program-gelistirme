package com.aurns.player.data

import com.aurns.player.PlaylistHelpers
import org.json.JSONArray
import org.json.JSONObject
import org.json.JSONTokener

data class LocalLibraryCandidate(
    val trackKey: String,
    val matchInput: TrackMatchInput
)

data class ParsedJsonPlaylist(
    val id: String?,
    val name: String,
    val rawEntries: List<String>
)

data class ExtractedTrackMeta(
    val artist: String,
    val songTitle: String,
    val fullTitle: String,
    val ytId: String?,
    val isOnlineKey: Boolean,
    val originalEntry: String
)

data class PlaylistJsonMissingItem(
    val title: String,
    val artist: String,
    val songTitle: String,
    val ytId: String,
    val onlineKey: String,
    val originalEntry: String
)

data class ImportedJsonPlaylist(
    val id: String?,
    val name: String,
    val trackKeys: List<String>,
    val matchedLocalCount: Int,
    val onlineCount: Int,
    val missingDownloads: List<PlaylistJsonMissingItem>
)

/**
 * Aurns (.json) ve masaüstü kaynaklı Windows yolları içeren çalma listelerini
 * Android kütüphanesine uyarlayan, saf JVM üzerinde test edilebilir içe aktarıcı.
 */
object PlaylistJsonImporter {

    private val AUDIO_EXT_SUFFIX_REGEX = Regex(
        "\\.(mp3|m4a|ogg|flac|wav|opus|aac|wma|webm)$",
        RegexOption.IGNORE_CASE
    )
    private val TRACK_NUM_PREFIX_REGEX = Regex("^\\d{1,3}\\s*(?:[.)_]|-(?=\\s))\\s*")
    private val TRACK_NUM_SPACE_PREFIX_REGEX = Regex("^\\d{1,3}\\s+(?=.+\\s-\\s)")

    fun parseJsonPlaylists(
        rawJson: String,
        fallbackName: String = "İçe Aktarılan Liste"
    ): List<ParsedJsonPlaylist> {
        val cleaned = rawJson.removePrefix("\uFEFF").trim()
        if (cleaned.isEmpty()) return emptyList()
        val safeFallback = fallbackName.trim().ifEmpty { "İçe Aktarılan Liste" }.take(80)

        return try {
            when (val parsed = JSONTokener(cleaned).nextValue()) {
                is JSONObject -> {
                    val out = mutableListOf<ParsedJsonPlaylist>()
                    val playlistsArr = parsed.optJSONArray("playlists")
                    if (playlistsArr != null) {
                        for (i in 0 until playlistsArr.length()) {
                            val obj = playlistsArr.optJSONObject(i) ?: continue
                            val item = parsePlaylistObject(obj, safeFallback) ?: continue
                            out.add(item)
                        }
                    } else if (parsed.has("tracks")) {
                        parsePlaylistObject(parsed, safeFallback)?.let { out.add(it) }
                    }
                    out
                }
                is JSONArray -> {
                    val entries = extractTrackStrings(parsed)
                    if (entries.isEmpty()) emptyList()
                    else listOf(ParsedJsonPlaylist(id = null, name = safeFallback, rawEntries = entries))
                }
                else -> emptyList()
            }
        } catch (_: Exception) {
            emptyList()
        }
    }

    private fun parsePlaylistObject(obj: JSONObject, fallbackName: String): ParsedJsonPlaylist? {
        val rawId = obj.optString("id", "").trim().ifEmpty { null }
        val rawName = obj.optString("name", "").trim()
        val tracksArr = obj.optJSONArray("tracks")
        val entries = extractTrackStrings(tracksArr)
        if (rawName.isEmpty() && entries.isEmpty()) return null
        return ParsedJsonPlaylist(
            id = rawId,
            name = rawName.ifEmpty { fallbackName }.take(80),
            rawEntries = entries
        )
    }

    private fun extractTrackStrings(arr: JSONArray?): List<String> {
        if (arr == null) return emptyList()
        val out = ArrayList<String>(arr.length())
        val seen = HashSet<String>()
        for (i in 0 until arr.length()) {
            val s = (arr.opt(i) as? String)?.trim().orEmpty()
            if (s.isNotEmpty() && seen.add(s)) {
                out.add(s)
            }
        }
        return out
    }

    fun extractTrackMeta(rawEntry: String): ExtractedTrackMeta? {
        val s = rawEntry.trim()
        if (s.isEmpty()) return null

        if (UserPlaylistStore.isOnlineKey(s)) {
            val (ytId, fullTitle) = UserPlaylistStore.parseOnlineKey(s) ?: return null
            val (artist, songTitle) = MusicScanner.splitArtistSongRaw(fullTitle)
            return ExtractedTrackMeta(
                artist = artist,
                songTitle = songTitle.ifEmpty { fullTitle },
                fullTitle = fullTitle,
                ytId = ytId,
                isOnlineKey = true,
                originalEntry = s
            )
        }

        if (s.startsWith("http://", ignoreCase = true) || s.startsWith("https://", ignoreCase = true)) {
            val ytId = MusicScanner.extractYouTubeId(s)
            val fullTitle = if (!ytId.isNullOrBlank()) "YouTube Parçası ($ytId)" else s
            return ExtractedTrackMeta(
                artist = "",
                songTitle = fullTitle,
                fullTitle = fullTitle,
                ytId = ytId,
                isOnlineKey = false,
                originalEntry = s
            )
        }

        val ytId = MusicScanner.extractYouTubeId(s)
        val fileName = s.substringAfterLast('\\').substringAfterLast('/').trim()
        val withoutExt = fileName.replace(AUDIO_EXT_SUFFIX_REGEX, "").trim()
        val baseTitle = MusicScanner.cleanDisplayTitle(withoutExt.ifEmpty { fileName }, fileName)
        val strippedDashNum = baseTitle.replace(TRACK_NUM_PREFIX_REGEX, "").trim()
        val cleaned = if (strippedDashNum != baseTitle && strippedDashNum.isNotEmpty()) {
            strippedDashNum
        } else {
            baseTitle.replace(TRACK_NUM_SPACE_PREFIX_REGEX, "").trim().ifEmpty { baseTitle }
        }

        val (artist, songTitle) = MusicScanner.splitArtistSongRaw(cleaned)
        val fullTitle = if (artist.isNotEmpty() && songTitle.isNotEmpty()) {
            "$artist - $songTitle"
        } else {
            cleaned
        }
        return ExtractedTrackMeta(
            artist = artist,
            songTitle = songTitle.ifEmpty { cleaned },
            fullTitle = fullTitle,
            ytId = ytId,
            isOnlineKey = false,
            originalEntry = s
        )
    }

    fun importParsedPlaylist(
        parsed: ParsedJsonPlaylist,
        localCandidates: List<LocalLibraryCandidate>,
        keepOnlineOnMissing: Boolean
    ): ImportedJsonPlaylist {
        val byKey = HashMap<String, LocalLibraryCandidate>(localCandidates.size * 2)
        val matchInputs = ArrayList<TrackMatchInput>(localCandidates.size)
        for (cand in localCandidates) {
            if (cand.trackKey.isNotBlank()) {
                byKey.putIfAbsent(cand.trackKey, cand)
            }
            if (cand.matchInput.path.isNotBlank()) {
                byKey.putIfAbsent(cand.matchInput.path, cand)
            }
            matchInputs.add(cand.matchInput)
        }

        val trackKeys = ArrayList<String>(parsed.rawEntries.size)
        val seenTrackKeys = HashSet<String>()
        val missing = ArrayList<PlaylistJsonMissingItem>()
        val seenMissingKeys = HashSet<String>()
        var matchedLocalCount = 0
        var onlineCount = 0

        for (rawEntry in parsed.rawEntries) {
            val direct = byKey[rawEntry]
            if (direct != null) {
                if (seenTrackKeys.add(direct.trackKey)) {
                    trackKeys.add(direct.trackKey)
                    matchedLocalCount++
                }
                continue
            }

            val meta = extractTrackMeta(rawEntry) ?: continue
            val localIdx = if (!meta.ytId.isNullOrBlank()) {
                MusicScanner.findExactLocalTrackForYoutubeMeta(matchInputs, meta.fullTitle, meta.ytId)
            } else {
                MusicScanner.findBestTrackMatchMeta(matchInputs, meta.fullTitle, null)
            }

            if (localIdx in localCandidates.indices) {
                val matchedKey = localCandidates[localIdx].trackKey
                if (matchedKey.isNotBlank() && seenTrackKeys.add(matchedKey)) {
                    trackKeys.add(matchedKey)
                    matchedLocalCount++
                }
                continue
            }

            val onlineKey = when {
                meta.isOnlineKey -> meta.originalEntry
                !meta.ytId.isNullOrBlank() -> UserPlaylistStore.formatOnlineYtKey(meta.ytId, meta.fullTitle, meta.artist)
                else -> UserPlaylistStore.formatOnlineSpKey(meta.artist, meta.songTitle)
            }
            if (onlineKey.isBlank()) continue

            if (keepOnlineOnMissing) {
                if (seenTrackKeys.add(onlineKey)) {
                    trackKeys.add(onlineKey)
                    onlineCount++
                }
            } else {
                val dedupMissing = if (!meta.ytId.isNullOrBlank()) {
                    "yt:${meta.ytId.lowercase()}"
                } else {
                    "sp:${MusicScanner.normalizeForMatch(meta.fullTitle)}"
                }
                if (seenMissingKeys.add(dedupMissing)) {
                    missing.add(
                        PlaylistJsonMissingItem(
                            title = meta.fullTitle,
                            artist = meta.artist,
                            songTitle = meta.songTitle,
                            ytId = meta.ytId.orEmpty(),
                            onlineKey = onlineKey,
                            originalEntry = meta.originalEntry
                        )
                    )
                }
            }
        }

        return ImportedJsonPlaylist(
            id = parsed.id,
            name = parsed.name,
            trackKeys = trackKeys,
            matchedLocalCount = matchedLocalCount,
            onlineCount = onlineCount,
            missingDownloads = missing
        )
    }

    fun importJsonPlaylists(
        rawJson: String,
        localCandidates: List<LocalLibraryCandidate>,
        keepOnlineOnMissing: Boolean,
        fallbackName: String = "İçe Aktarılan Liste"
    ): List<ImportedJsonPlaylist> {
        val parsedList = parseJsonPlaylists(rawJson, fallbackName)
        if (parsedList.isEmpty()) return emptyList()
        return parsedList.map { parsed ->
            importParsedPlaylist(parsed, localCandidates, keepOnlineOnMissing)
        }
    }

    fun candidatesFromTracks(tracks: List<Track>): List<LocalLibraryCandidate> {
        return tracks.map { t ->
            LocalLibraryCandidate(
                trackKey = UserPlaylistStore.trackKeyFor(t),
                matchInput = TrackMatchInput(
                    title = t.title,
                    artist = t.artist,
                    ytId = t.ytId,
                    path = t.path
                )
            )
        }
    }

    fun importJsonPlaylistsFromTracks(
        rawJson: String,
        tracks: List<Track>,
        keepOnlineOnMissing: Boolean,
        fallbackName: String = "İçe Aktarılan Liste"
    ): List<ImportedJsonPlaylist> {
        return importJsonPlaylists(
            rawJson = rawJson,
            localCandidates = candidatesFromTracks(tracks),
            keepOnlineOnMissing = keepOnlineOnMissing,
            fallbackName = fallbackName
        )
    }
}
