package com.aurns.player

import com.aurns.player.data.MusicScanner
import com.aurns.player.data.TrackMatchInput
import java.io.File
import java.io.RandomAccessFile

data class RemoteUpdateMetadata(
    val version: String,
    val changelog: String,
    val hasUpdate: Boolean,
    val downloadUrl: String = ""
)

data class M3uTrackEntry(
    val title: String,
    val pathOrUri: String,
    val ytId: String? = null
)

data class ParsedM3uEntry(
    val title: String,
    val ytId: String
)

data class M3uImportResult(
    val playlistName: String = "",
    val matchedCount: Int,
    val matchedIndices: List<Int> = emptyList(),
    val missingTracks: List<ParsedM3uEntry>
)

object UpdateHelpers {
    private val VERSION_PATTERN = Regex("^[vV]?(\\d+(?:\\.\\d+){1,3})(?:[-+].*)?$")

    fun compareSemVer(remoteVer: String, localVer: String): Int {
        fun parseParts(raw: String): List<Int> {
            val cleaned = raw.trim()
                .removePrefix("v")
                .removePrefix("V")
                .substringBefore('-')
                .substringBefore('+')
            return cleaned.split('.').map { part ->
                part.trim().takeWhile { it.isDigit() }.toIntOrNull() ?: 0
            }
        }

        val r = parseParts(remoteVer)
        val l = parseParts(localVer)
        val count = maxOf(3, r.size, l.size)
        for (i in 0 until count) {
            val rv = r.getOrElse(i) { 0 }
            val lv = l.getOrElse(i) { 0 }
            if (rv != lv) return rv - lv
        }
        return 0
    }

    fun parseVersionManifest(bodyText: String, currentVersion: String): RemoteUpdateMetadata? {
        val lines = bodyText.lines()
            .map { it.removePrefix("\uFEFF").trim() }
            .filter { it.isNotEmpty() }
        if (lines.isEmpty()) return null

        val rawFirst = lines[0]
        if (rawFirst.contains('<') || rawFirst.startsWith("html", ignoreCase = true)) {
            return null
        }
        val match = VERSION_PATTERN.matchEntire(rawFirst) ?: return null
        val normalizedVersion = match.groupValues[1]

        val urlLine = lines.drop(1).firstOrNull {
            it.startsWith("http://", ignoreCase = true) ||
            it.startsWith("https://", ignoreCase = true)
        } ?: ""

        val changelogLines = lines.drop(1).filterNot {
            it.startsWith("http://", ignoreCase = true) ||
            it.startsWith("https://", ignoreCase = true)
        }

        return RemoteUpdateMetadata(
            version = normalizedVersion,
            changelog = changelogLines.joinToString("\n"),
            hasUpdate = compareSemVer(normalizedVersion, currentVersion) > 0,
            downloadUrl = urlLine
        )
    }

    fun hasValidApkHeader(file: File, minSizeBytes: Long = 500_000L): Boolean {
        if (!file.exists() || !file.isFile || file.length() <= minSizeBytes) return false
        return try {
            RandomAccessFile(file, "r").use { raf ->
                val header = ByteArray(4)
                if (raf.read(header) != 4) return false
                header[0] == 0x50.toByte() &&
                    header[1] == 0x4B.toByte() &&
                    header[2] == 0x03.toByte() &&
                    header[3] == 0x04.toByte()
            }
        } catch (_: Exception) {
            false
        }
    }
}

object PlaylistHelpers {
    fun extractYouTubeId(url: String): String? {
        return MusicScanner.extractYouTubeId(url)
    }

    fun formatTrackFullTitle(title: String, artist: String): String {
        return if (
            title.contains(" - ") ||
            artist.isBlank() ||
            artist == "Yerel Parça" ||
            artist == "İndirilen Parça"
        ) {
            title
        } else {
            "$artist - $title"
        }
    }

    fun buildM3u8Content(entries: List<M3uTrackEntry>, playlistName: String = ""): String = buildString {
        append("#EXTM3U\n")
        val cleanPlName = playlistName.replace('\r', ' ').replace('\n', ' ').trim()
        if (cleanPlName.isNotEmpty()) {
            append("#PLAYLIST:").append(cleanPlName).append('\n')
        }
        for (entry in entries) {
            val yt = entry.ytId?.takeIf { it.length == 11 }
                ?: MusicScanner.extractYouTubeId(entry.pathOrUri)
            if (!yt.isNullOrBlank() && yt.length == 11) {
                append("#EXTAURNS:YTID=").append(yt).append('\n')
            }
            append("#EXTINF:-1,").append(entry.title).append('\n')
            append(entry.pathOrUri).append('\n')
        }
    }

    fun parseM3u8Lines(lines: List<String>, existingTracks: List<TrackMatchInput>): M3uImportResult {
        var parsedPlaylistName = ""
        var pendingTitle = ""
        var pendingYtId = ""
        var matchedLocalCount = 0
        val matchedIndices = ArrayList<Int>()
        val matchedIndexSet = HashSet<Int>()
        val missing = ArrayList<ParsedM3uEntry>()

        for (rawLine in lines) {
            val s = rawLine.removePrefix("\uFEFF").trim()
            if (s.isEmpty()) continue

            if (s.startsWith("#")) {
                if (parsedPlaylistName.isEmpty() && s.startsWith("#PLAYLIST:", ignoreCase = true)) {
                    parsedPlaylistName = s.substring(10).trim()
                } else if (parsedPlaylistName.isEmpty() && s.startsWith("#EXTAURNS:NAME=", ignoreCase = true)) {
                    parsedPlaylistName = s.substring(15).trim()
                } else if (s.startsWith("#EXTAURNS:YTID=", ignoreCase = true)) {
                    val idCandidate = s.substring(15).trim()
                    if (idCandidate.length == 11) pendingYtId = idCandidate
                } else if (s.startsWith("#EXTINF:", ignoreCase = true)) {
                    val comma = s.indexOf(',')
                    if (comma >= 0 && comma + 1 < s.length) {
                        pendingTitle = s.substring(comma + 1).trim()
                    }
                }
                continue
            }

            val isUrl = s.startsWith("http://", ignoreCase = true) ||
                s.startsWith("https://", ignoreCase = true)
            if (pendingYtId.isEmpty()) {
                pendingYtId = MusicScanner.extractYouTubeId(s) ?: ""
            }
            if (pendingTitle.isEmpty() && !isUrl) {
                val fileName = s.substringAfterLast('/').substringAfterLast('\\')
                pendingTitle = MusicScanner.cleanDisplayTitle(fileName.substringBeforeLast('.'), fileName)
            }
            if (pendingTitle.isEmpty() && pendingYtId.isNotEmpty()) {
                pendingTitle = "YouTube Parçası ($pendingYtId)"
            }

            val existingIdx = MusicScanner.findBestTrackMatchMeta(existingTracks, pendingTitle, pendingYtId)
            if (existingIdx >= 0) {
                matchedLocalCount++
                if (matchedIndexSet.add(existingIdx)) {
                    matchedIndices.add(existingIdx)
                }
            } else if (pendingTitle.isNotEmpty() || pendingYtId.isNotEmpty()) {
                val isDup = missing.any { m ->
                    (pendingYtId.isNotEmpty() && m.ytId.equals(pendingYtId, ignoreCase = true)) ||
                    (pendingTitle.isNotEmpty() && m.title.equals(pendingTitle, ignoreCase = true))
                }
                if (!isDup) {
                    missing.add(ParsedM3uEntry(pendingTitle, pendingYtId))
                }
            }

            pendingTitle = ""
            pendingYtId = ""
        }

        return M3uImportResult(
            playlistName = parsedPlaylistName,
            matchedCount = matchedLocalCount,
            matchedIndices = matchedIndices,
            missingTracks = missing
        )
    }

    fun <T> mergePreservingOrder(
        scanned: List<T>,
        preferredKeys: List<String>,
        keySelector: (T) -> String,
        idSelector: (T) -> Long,
        hiddenIds: Set<Long> = emptySet(),
        newItemsFirst: Boolean = false
    ): List<T> {
        if (preferredKeys.isEmpty()) return scanned
        val keyMap = HashMap<String, T>(scanned.size)
        for (item in scanned) {
            val k = keySelector(item)
            if (k.isNotBlank() && !keyMap.containsKey(k)) {
                keyMap[k] = item
            }
        }
        val ordered = ArrayList<T>(scanned.size)
        val usedIds = HashSet<Long>(scanned.size)
        for (key in preferredKeys) {
            val item = keyMap[key] ?: continue
            val itemId = idSelector(item)
            if (itemId !in hiddenIds && usedIds.add(itemId)) {
                ordered.add(item)
            }
        }
        val newItems = ArrayList<T>()
        for (item in scanned) {
            val itemId = idSelector(item)
            if (itemId !in hiddenIds && usedIds.add(itemId)) {
                newItems.add(item)
            }
        }
        if (newItemsFirst && newItems.isNotEmpty()) {
            val combined = ArrayList<T>(newItems.size + ordered.size)
            combined.addAll(newItems)
            combined.addAll(ordered)
            return combined
        }
        ordered.addAll(newItems)
        return ordered
    }
}
