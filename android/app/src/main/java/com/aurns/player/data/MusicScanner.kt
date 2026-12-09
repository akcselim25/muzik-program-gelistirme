package com.aurns.player.data

import android.content.ContentUris
import android.content.Context
import android.media.MediaMetadataRetriever
import android.net.Uri
import android.os.Environment
import android.provider.DocumentsContract
import android.provider.MediaStore
import java.io.File
import java.util.Locale

data class TrackMatchInput(
    val title: String,
    val artist: String = "",
    val ytId: String? = null,
    val path: String = ""
)

object MusicScanner {

    private val YT_ID_ANY_BRACKET_REGEX = Regex("[\\[\\(](?:_)?([A-Za-z0-9_-]{11})(?:_)?[\\]\\)]")
    private val YT_ID_TRAILING_REGEX = Regex("\\s*[\\[\\(](?:_)?[A-Za-z0-9_-]{11}(?:_)?[\\]\\)]\\s*$")
    private val YT_URL_QUERY_REGEX = Regex("""(?:^|[?&/])v=([A-Za-z0-9_-]{11})(?:[&#?/]|$)""")
    private val YT_URL_SHORT_REGEX = Regex("""youtu\.be/([A-Za-z0-9_-]{11})(?:[&#?/]|$)""", RegexOption.IGNORE_CASE)
    private val YT_URL_PATH_REGEX = Regex("""youtube\.com/(?:shorts|embed|live)/([A-Za-z0-9_-]{11})(?:[&#?/]|$)""", RegexOption.IGNORE_CASE)
    private val NOISE_SUFFIX_REGEX = Regex(
        "\\s*[\\[(](official\\s*(music\\s*)?video|official\\s*audio|lyrics?|lyric\\s*video|hd|hq|4k|8k|1080p|720p|audio|video|visualizer|klip|resmi\\s*klip|şarkı\\s*sözleri|orjinal|orijinal)[])]",
        RegexOption.IGNORE_CASE
    )
    private val AUDIO_EXTS = setOf("mp3", "m4a", "wav", "flac", "ogg", "opus", "aac", "wma", "webm")
    private val EDITION_SKIP_WORDS = setOf(
        "feat", "ft", "ile", "ve", "official", "video", "audio", "lyric", "lyrics", "klip", "resmi", "music", "hd", "4k"
    )
    private val SOFT_JAM_EDITION_WORDS = setOf("akustik", "acoustic", "canli", "live")

    fun extractYouTubeId(textOrPath: String?): String? {
        if (textOrPath.isNullOrBlank()) return null
        val trimmed = textOrPath.trim()
        val fromUrl = YT_URL_QUERY_REGEX.find(trimmed)?.groupValues?.getOrNull(1)
            ?: YT_URL_SHORT_REGEX.find(trimmed)?.groupValues?.getOrNull(1)
            ?: YT_URL_PATH_REGEX.find(trimmed)?.groupValues?.getOrNull(1)
        if (fromUrl != null) return fromUrl

        val base = trimmed.substringAfterLast('/').substringAfterLast('\\').substringBeforeLast('.')
        // Önce köşeli parantez [ID] / [_ID_], yoksa yuvarlak parantez (ID) ara (son eşleşme tercih edilir)
        val matches = YT_ID_ANY_BRACKET_REGEX.findAll(base).toList()
        val chosen = matches.lastOrNull { m ->
            val rawInner = m.value
            val id = m.groupValues[1]
            if (rawInner.startsWith("[_") && rawInner.endsWith("_]")) {
                true
            } else {
                val isPlainWordInParens = rawInner.startsWith("(") &&
                    id.all { it.isLetter() } &&
                    (id.all { it.isLowerCase() } || (id[0].isUpperCase() && id.drop(1).all { it.isLowerCase() }))
                !isPlainWordInParens
            }
        }
        return chosen?.groupValues?.getOrNull(1)
    }

    fun cleanDisplayTitle(rawTitle: String, fallbackFileName: String = ""): String {
        var s = rawTitle.trim()
        if (s.isBlank() || s.equals("<unknown>", ignoreCase = true)) {
            s = fallbackFileName.substringBeforeLast('.')
        }
        s = s.replace(YT_ID_TRAILING_REGEX, "").trim()
        s = s.replace('_', ' ').replace(Regex("\\s+"), " ").trim()
        return s.ifEmpty { "Bilinmeyen Parça" }
    }

    fun splitArtistAndTitle(cleanTitle: String, rawArtist: String?): Pair<String, String> {
        val validArtist = rawArtist?.trim()?.takeIf {
            it.isNotEmpty() && !it.equals("<unknown>", ignoreCase = true) && !it.equals("Bilinmeyen Sanatçı", ignoreCase = true)
        }
        val dashIdx = cleanTitle.indexOf(" - ")
        if (dashIdx in 1 until (cleanTitle.length - 3)) {
            val left = cleanTitle.substring(0, dashIdx).trim()
            val right = cleanTitle.substring(dashIdx + 3).trim()
            if (validArtist == null) {
                return Pair(left, cleanTitle)
            }
            if (right.isNotEmpty()) {
                return Pair(validArtist, cleanTitle)
            }
        }
        return Pair(validArtist ?: "Yerel Parça", cleanTitle)
    }

    internal fun splitArtistSongRaw(fullTitle: String): Pair<String, String> {
        val dashIdx = fullTitle.indexOf(" - ")
        if (dashIdx in 1 until (fullTitle.length - 3)) {
            return Pair(fullTitle.substring(0, dashIdx).trim(), fullTitle.substring(dashIdx + 3).trim())
        }
        return Pair("", fullTitle.trim())
    }

    // Türkçe karakter katlamalı normalize edici (Windows src/playlist.c FoldForMatchW ile %100 birebir!)
    fun normalizeForMatch(input: String?): String {
        if (input.isNullOrBlank()) return ""
        var cleaned = input.replace(YT_ID_TRAILING_REGEX, "")
        cleaned = cleaned.replace(NOISE_SUFFIX_REGEX, " ")
        val sb = StringBuilder(cleaned.length)
        var lastWasSpace = true
        for (ch in cleaned) {
            if (ch == '\u0307') continue
            val mapped: Char? = when (ch) {
                'ı', 'İ', 'I', 'î', 'Î' -> 'i'
                'ş', 'Ş' -> 's'
                'ğ', 'Ğ' -> 'g'
                'ü', 'Ü', 'û', 'Û' -> 'u'
                'ö', 'Ö', 'ô', 'Ô' -> 'o'
                'ç', 'Ç' -> 'c'
                'â', 'Â', 'ä', 'Ä', 'á', 'Á', 'à', 'À' -> 'a'
                'é', 'É', 'è', 'È', 'ê', 'Ê' -> 'e'
                in 'A'..'Z' -> ch.lowercaseChar()
                in 'a'..'z', in '0'..'9' -> ch
                else -> ' '
            }
            if (mapped == ' ') {
                if (!lastWasSpace) {
                    sb.append(' ')
                    lastWasSpace = true
                }
            } else if (mapped != null) {
                sb.append(mapped)
                lastWasSpace = false
            }
        }
        return sb.toString().trim()
    }

    private fun splitFoldedTokens(folded: String): List<String> {
        if (folded.isBlank()) return emptyList()
        return folded.split(' ').filter { it.isNotEmpty() && it !in EDITION_SKIP_WORDS }
    }

    private fun songTokensEquivalentStrict(songA: String, songB: String): Boolean {
        if (songA.isEmpty() || songB.isEmpty()) return false
        if (songA == songB) return true
        val tokA = splitFoldedTokens(songA)
        val tokB = splitFoldedTokens(songB)
        if (tokA.isEmpty() || tokB.isEmpty()) return false
        if (tokA.size != tokB.size) return false
        return tokA.toHashSet() == tokB.toHashSet()
    }

    private fun songTokensEquivalent(songA: String, songB: String): Boolean {
        if (songTokensEquivalentStrict(songA, songB)) return true
        val tokA = splitFoldedTokens(songA).filterNot { it in SOFT_JAM_EDITION_WORDS }
        val tokB = splitFoldedTokens(songB).filterNot { it in SOFT_JAM_EDITION_WORDS }
        if (tokA.isEmpty() || tokB.isEmpty()) return false
        if (tokA.size != tokB.size) return false
        return tokA.toHashSet() == tokB.toHashSet()
    }

    private fun artistTokensShareIdentity(artA: String, artB: String): Boolean {
        if (artA.isEmpty() || artB.isEmpty()) return false
        if (artA == artB) return true
        val tokA = splitFoldedTokens(artA)
        val tokB = splitFoldedTokens(artB).toHashSet()
        return tokA.any { it.length >= 3 && it in tokB }
    }

    private fun canonicalMetaTitle(item: TrackMatchInput): String {
        val rawTitle = item.title.trim()
        val artist = item.artist.trim()
        val hasGenericArtist = artist.isEmpty() ||
            artist.equals("Yerel Parça", ignoreCase = true) ||
            artist.equals("İndirilen Parça", ignoreCase = true) ||
            artist.equals("YouTube", ignoreCase = true)
        return if (!rawTitle.contains(" - ") && !hasGenericArtist) {
            "$artist - $rawTitle"
        } else {
            rawTitle
        }
    }

    fun isSameTrackMeta(track: TrackMatchInput, remoteTitle: String, remoteYtId: String?): Boolean {
        val localYtId = track.ytId ?: extractYouTubeId(track.path)
        if (!remoteYtId.isNullOrBlank() && remoteYtId.length == 11 && !localYtId.isNullOrBlank()) {
            if (localYtId == remoteYtId) return true
        }
        val normRemote = normalizeForMatch(remoteTitle)
        if (normRemote.isEmpty()) return false

        val normTitleOnly = normalizeForMatch(track.title)
        val normCombined = normalizeForMatch(canonicalMetaTitle(track))
        if (normTitleOnly == normRemote || normCombined == normRemote) return true

        return findBestTrackMatchMeta(listOf(track), remoteTitle, remoteYtId) == 0
    }

    fun findBestTrackMatchMeta(tracks: List<TrackMatchInput>, remoteTitle: String, remoteYtId: String?): Int {
        if (tracks.isEmpty()) return -1

        // 1. Katman: YouTube 11 haneli Video ID tam eşleşmesi (%100 kesinlik)
        if (!remoteYtId.isNullOrBlank() && remoteYtId.length == 11) {
            val ytIdx = tracks.indexOfFirst { item ->
                val itemYt = item.ytId ?: extractYouTubeId(item.path)
                !itemYt.isNullOrBlank() && itemYt == remoteYtId
            }
            if (ytIdx != -1) return ytIdx
        }

        val normRemote = normalizeForMatch(remoteTitle)
        if (normRemote.isEmpty()) return -1

        // 2. Katman: Birebir normalize başlık eşleşmesi
        tracks.forEachIndexed { idx, t ->
            if (t.title.equals(remoteTitle, ignoreCase = true)) return idx
        }
        tracks.forEachIndexed { idx, t ->
            val fTitle = normalizeForMatch(t.title)
            val fComb = normalizeForMatch(canonicalMetaTitle(t))
            if (fTitle == normRemote || fComb == normRemote) return idx
        }

        // 3. Katman: Sanatçı + Şarkı yapısal kelime eşleşmesi (Windows src/playlist.c ile %100 birebir!)
        val (tArtRaw, tSongRaw) = splitArtistSongRaw(remoteTitle)
        val tArt = normalizeForMatch(tArtRaw)
        val tSong = normalizeForMatch(tSongRaw)

        var bestIdx = -1
        var bestScore = 0

        tracks.forEachIndexed { idx, t ->
            val candidateTitle = canonicalMetaTitle(t)
            val (cArtRaw, cSongRaw) = splitArtistSongRaw(candidateTitle)
            val cArt = normalizeForMatch(cArtRaw)
            val cSong = normalizeForMatch(cSongRaw)

            var score = 0
            if (tArt.isNotEmpty() && cArt.isNotEmpty()) {
                if (songTokensEquivalent(tSong, cSong) && artistTokensShareIdentity(tArt, cArt)) {
                    score = if (tSong == cSong) 920 else 880
                } else if (songTokensEquivalent(tSong, cArt) && artistTokensShareIdentity(tArt, cSong)) {
                    score = 870
                }
            } else if (tArt.isNotEmpty() && cArt.isEmpty()) {
                if (cSong.length >= 5 && tSong == cSong) score = 820
            } else if (tArt.isEmpty() && cArt.isNotEmpty()) {
                if (tSong.length >= 5 && tSong == cSong) score = 820
            }

            if (score > bestScore) {
                bestScore = score
                bestIdx = idx
            }
        }
        return if (bestScore >= 800) bestIdx else -1
    }

    fun isSameTrack(track: Track, remoteTitle: String, remoteYtId: String?): Boolean {
        return isSameTrackMeta(TrackMatchInput(track.title, track.artist, track.ytId, track.path), remoteTitle, remoteYtId)
    }

    fun findExactLocalTrackForYoutubeMeta(
        tracks: List<TrackMatchInput>,
        remoteTitle: String,
        remoteYtId: String?
    ): Int {
        if (tracks.isEmpty()) return -1
        val hasTargetYt = !remoteYtId.isNullOrBlank() && remoteYtId.length == 11

        // 1. Katman: 11 haneli YouTube ID tam eşleşmesi
        if (hasTargetYt) {
            val ytIdx = tracks.indexOfFirst { item ->
                val itemYt = item.ytId ?: extractYouTubeId(item.path)
                !itemYt.isNullOrBlank() && itemYt.equals(remoteYtId, ignoreCase = true)
            }
            if (ytIdx != -1) return ytIdx
        }

        val normRemote = normalizeForMatch(remoteTitle)
        if (normRemote.isEmpty()) return -1

        val (tArtRaw, tSongRaw) = splitArtistSongRaw(remoteTitle)
        val tArt = normalizeForMatch(tArtRaw)
        val tSong = normalizeForMatch(tSongRaw)

        // 2. Katman: Yalnızca YouTube ID etiketi olmayan yerel dosyalar için katı tam eşleşme.
        // Farklı YouTube video ID'si olan yerel parça ASLA başka remix/versiyonla eşleştirilmez!
        tracks.forEachIndexed { idx, t ->
            if (hasTargetYt) {
                val itemYt = t.ytId ?: extractYouTubeId(t.path)
                if (!itemYt.isNullOrBlank() && itemYt.length == 11) return@forEachIndexed
            }

            val fTitle = normalizeForMatch(t.title)
            val fComb = normalizeForMatch(canonicalMetaTitle(t))
            if (fTitle == normRemote || fComb == normRemote) return idx

            val (cArtRaw, cSongRaw) = splitArtistSongRaw(canonicalMetaTitle(t))
            val cArt = normalizeForMatch(cArtRaw)
            val cSong = normalizeForMatch(cSongRaw)
            if (tArt.isNotEmpty() && cArt.isNotEmpty() &&
                songTokensEquivalentStrict(tSong, cSong) && songTokensEquivalentStrict(tArt, cArt)
            ) {
                return idx
            }
        }
        return -1
    }

    fun findExactLocalTrackForYoutube(tracks: List<Track>, remoteTitle: String, remoteYtId: String?): Int {
        return findExactLocalTrackForYoutubeMeta(
            tracks.map { TrackMatchInput(it.title, it.artist, it.ytId, it.path) },
            remoteTitle,
            remoteYtId
        )
    }

    fun matchesSearchTokens(title: String, artist: String, query: String): Boolean {
        val rawQ = query.trim()
        if (rawQ.isEmpty()) return true
        val normQuery = normalizeForMatch(rawQ)
        if (normQuery.isEmpty()) {
            return title.contains(rawQ, ignoreCase = true) || artist.contains(rawQ, ignoreCase = true)
        }
        val combined = normalizeForMatch("$artist $title")
        if (combined.contains(normQuery)) return true
        val tokens = normQuery.split(' ').filter { it.isNotEmpty() }
        return tokens.isNotEmpty() && tokens.all { combined.contains(it) }
    }

    fun findBestTrackMatch(tracks: List<Track>, remoteTitle: String, remoteYtId: String?): Int {
        val inputs = tracks.map { TrackMatchInput(it.title, it.artist, it.ytId, it.path) }
        return findBestTrackMatchMeta(inputs, remoteTitle, remoteYtId)
    }

    private fun dedupKeyForTrack(ytId: String?, finalTitle: String, fallbackName: String): String {
        return ytId?.lowercase(Locale.ROOT)
            ?: normalizeForMatch(finalTitle).ifEmpty { normalizeForMatch(fallbackName) }
    }

    private fun extractDurationSec(configureSource: (MediaMetadataRetriever) -> Unit): Int {
        val mmr = MediaMetadataRetriever()
        return try {
            configureSource(mmr)
            ((mmr.extractMetadata(MediaMetadataRetriever.METADATA_KEY_DURATION)?.toLongOrNull() ?: 0L) / 1000L)
                .toInt()
                .coerceAtLeast(0)
        } catch (_: Exception) {
            0
        } finally {
            try { mmr.release() } catch (_: Exception) {}
        }
    }

    fun scanLocalTracks(context: Context, customTreeUriString: String? = null): List<Track> {
        val trackList = mutableListOf<Track>()
        val seenKeys = HashSet<String>()

        if (!customTreeUriString.isNullOrBlank()) {
            val treeTracks = scanFolderTreeUri(context, Uri.parse(customTreeUriString), seenKeys)
            if (treeTracks.isNotEmpty()) {
                trackList.addAll(treeTracks)
                scanFallbackAurnsFolder(context, trackList, seenKeys)
                return trackList
            }
        }
        val uri = MediaStore.Audio.Media.EXTERNAL_CONTENT_URI
        val projection = arrayOf(
            MediaStore.Audio.Media._ID,
            MediaStore.Audio.Media.TITLE,
            MediaStore.Audio.Media.DISPLAY_NAME,
            MediaStore.Audio.Media.ARTIST,
            MediaStore.Audio.Media.ALBUM,
            MediaStore.Audio.Media.DURATION,
            MediaStore.Audio.Media.DATA,
            MediaStore.Audio.Media.ALBUM_ID
        )
        val selection = "${MediaStore.Audio.Media.IS_MUSIC} != 0"
        val sortOrder = "${MediaStore.Audio.Media.DATE_ADDED} DESC"

        try {
            context.contentResolver.query(uri, projection, selection, null, sortOrder)?.use { cursor ->
                val idCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media._ID)
                val titleCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.TITLE)
                val dispCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.DISPLAY_NAME)
                val artistCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.ARTIST)
                val albumCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.ALBUM)
                val durationCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.DURATION)
                val dataCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.DATA)
                val albumIdCol = cursor.getColumnIndexOrThrow(MediaStore.Audio.Media.ALBUM_ID)

                while (cursor.moveToNext()) {
                    val id = cursor.getLong(idCol)
                    val rawTitle = cursor.getString(titleCol) ?: ""
                    val dispName = cursor.getString(dispCol) ?: ""
                    val rawArtist = cursor.getString(artistCol)
                    val rawAlbum = cursor.getString(albumCol).orEmpty().trim()
                    val durationMs = cursor.getInt(durationCol)
                    val path = cursor.getString(dataCol) ?: ""
                    val albumId = cursor.getLong(albumIdCol)

                    val ytId = extractYouTubeId(dispName) ?: extractYouTubeId(path) ?: extractYouTubeId(rawTitle)
                    val cleanedTitle = cleanDisplayTitle(rawTitle, dispName.ifEmpty { path.substringAfterLast('/') })
                    val (artist, finalTitle) = splitArtistAndTitle(cleanedTitle, rawArtist)

                    val dedupKey = dedupKeyForTrack(ytId, finalTitle, cleanedTitle)
                    if (dedupKey.isNotEmpty() && !seenKeys.add(dedupKey)) continue

                    val contentUri = ContentUris.withAppendedId(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, id)
                    // Klasör bazlı yanlış ALBUM_ID çakışmalarını (Aurns/Download/Music) ve YouTube parçalarını paylaşımlı albüm kapağına bağlama!
                    val isGenericAlbum = rawAlbum.isEmpty() ||
                        rawAlbum.equals("Aurns", ignoreCase = true) ||
                        rawAlbum.equals("Music", ignoreCase = true) ||
                        rawAlbum.equals("Download", ignoreCase = true) ||
                        rawAlbum.equals("Downloads", ignoreCase = true) ||
                        rawAlbum.equals("<unknown>", ignoreCase = true)
                    val albumArtUri = if (ytId == null && !isGenericAlbum && albumId > 0L) {
                        ContentUris.withAppendedId(Uri.parse("content://media/external/audio/albumart"), albumId)
                    } else {
                        null
                    }

                    trackList.add(
                        Track(
                            id = id,
                            title = finalTitle,
                            artist = artist,
                            durationSec = (durationMs / 1000).coerceAtLeast(0),
                            path = path,
                            uri = contentUri,
                            albumArtUri = albumArtUri,
                            ytId = ytId
                        )
                    )
                }
            }
        } catch (e: Exception) {
            e.printStackTrace()
        }

        scanFallbackAurnsFolder(context, trackList, seenKeys)

        return trackList
    }

    private fun scanFallbackAurnsFolder(
        context: Context,
        trackList: MutableList<Track>,
        seenKeys: MutableSet<String>
    ) {
        // Uygulamanın Dahili/Harici Yedek Klasöründeki İndirilen Parçaları da Tara
        try {
            val fallbackDir = context.getExternalFilesDir(Environment.DIRECTORY_MUSIC)
            val aurnsDir = fallbackDir?.let { File(it, "Aurns") }
            if (aurnsDir != null && aurnsDir.exists() && aurnsDir.isDirectory) {
                aurnsDir.listFiles()
                    ?.filter { it.isFile && it.extension.lowercase(Locale.ROOT) in AUDIO_EXTS }
                    ?.sortedByDescending { it.lastModified() }
                    ?.forEach { f ->
                        val ytId = extractYouTubeId(f.name)
                        val cleanedTitle = cleanDisplayTitle(f.nameWithoutExtension, f.name)
                        val (artist, finalTitle) = splitArtistAndTitle(cleanedTitle, null)
                        val dedupKey = dedupKeyForTrack(ytId, finalTitle, cleanedTitle)
                        if (dedupKey.isNotEmpty() && seenKeys.add(dedupKey)) {
                            val durSec = extractDurationSec { mmr -> mmr.setDataSource(f.absolutePath) }

                            trackList.add(
                                Track(
                                    id = (f.absolutePath.hashCode().toLong() and 0x7FFFFFFFL) + 1_000_000_000L,
                                    title = finalTitle,
                                    artist = if (artist == "Yerel Parça") "İndirilen Parça" else artist,
                                    durationSec = durSec,
                                    path = f.absolutePath,
                                    uri = Uri.fromFile(f),
                                    albumArtUri = null,
                                    ytId = ytId
                                )
                            )
                        }
                    }
            }
        } catch (e: Exception) {
            e.printStackTrace()
        }
    }

    private fun scanFolderTreeUri(
        context: Context,
        treeUri: Uri,
        seenKeys: MutableSet<String>
    ): List<Track> {
        val result = mutableListOf<Track>()
        try {
            val rootDocId = DocumentsContract.getTreeDocumentId(treeUri)
            val childrenUri = DocumentsContract.buildChildDocumentsUriUsingTree(treeUri, rootDocId)
            val projection = arrayOf(
                DocumentsContract.Document.COLUMN_DOCUMENT_ID,
                DocumentsContract.Document.COLUMN_DISPLAY_NAME,
                DocumentsContract.Document.COLUMN_MIME_TYPE
            )
            context.contentResolver.query(childrenUri, projection, null, null, null)?.use { cursor ->
                val idCol = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_DOCUMENT_ID)
                val nameCol = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_DISPLAY_NAME)
                val mimeCol = cursor.getColumnIndexOrThrow(DocumentsContract.Document.COLUMN_MIME_TYPE)

                while (cursor.moveToNext()) {
                    val docId = cursor.getString(idCol) ?: continue
                    val name = cursor.getString(nameCol) ?: continue
                    val mime = cursor.getString(mimeCol) ?: ""
                    val ext = name.substringAfterLast('.', "").lowercase(Locale.ROOT)
                    if (!mime.startsWith("audio/") && ext !in AUDIO_EXTS) continue

                    val docUri = DocumentsContract.buildDocumentUriUsingTree(treeUri, docId)
                    val ytId = extractYouTubeId(name)
                    val cleaned = cleanDisplayTitle(name.substringBeforeLast('.'), name)
                    val (artist, finalTitle) = splitArtistAndTitle(cleaned, null)
                    val dedupKey = dedupKeyForTrack(ytId, finalTitle, cleaned)
                    if (dedupKey.isNotEmpty() && !seenKeys.add(dedupKey)) continue

                    val durSec = extractDurationSec { mmr -> mmr.setDataSource(context, docUri) }

                    result.add(
                        Track(
                            id = (docUri.toString().hashCode().toLong() and 0x7FFFFFFFL) + 2_000_000_000L,
                            title = finalTitle,
                            artist = artist,
                            durationSec = durSec,
                            path = docUri.toString(),
                            uri = docUri,
                            albumArtUri = null,
                            ytId = ytId
                        )
                    )
                }
            }
        } catch (e: Exception) {
            e.printStackTrace()
        }
        return result
    }
}
