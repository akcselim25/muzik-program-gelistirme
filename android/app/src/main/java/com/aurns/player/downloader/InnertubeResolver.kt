package com.aurns.player.downloader

import com.aurns.player.PlaylistHelpers
import com.aurns.player.data.MusicScanner
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Deferred
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.async
import kotlinx.coroutines.coroutineScope
import kotlinx.coroutines.launch
import kotlinx.coroutines.suspendCancellableCoroutine
import kotlinx.coroutines.withContext
import okhttp3.Call
import okhttp3.Callback
import okhttp3.ConnectionPool
import okhttp3.MediaType.Companion.toMediaType
import okhttp3.OkHttpClient
import okhttp3.Protocol
import okhttp3.Request
import okhttp3.RequestBody.Companion.toRequestBody
import okhttp3.Response
import org.json.JSONArray
import org.json.JSONObject
import java.io.IOException
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.TimeUnit
import kotlin.coroutines.resume

data class SearchResult(
    val videoId: String,
    val title: String,
    val artist: String,
    val durationText: String,
    val thumbnailUrl: String
)

data class StreamInfo(
    val url: String,
    val mimeType: String,
    val fileExt: String,
    val bitrate: Int,
    val contentLength: Long,
    val userAgent: String
)

data class SpotifyTrackItem(
    val title: String,
    val artist: String,
    val durationSec: Int = 0
)

data class SpotifyPlaylistData(
    val name: String,
    val tracks: List<SpotifyTrackItem>
)

object InnertubeResolver {

    val sharedHttpClient: OkHttpClient = OkHttpClient.Builder()
        .dispatcher(okhttp3.Dispatcher().apply {
            maxRequests = 64
            maxRequestsPerHost = 24
        })
        .connectionPool(ConnectionPool(16, 5, TimeUnit.MINUTES))
        .connectTimeout(4, TimeUnit.SECONDS)
        .readTimeout(9, TimeUnit.SECONDS)
        .retryOnConnectionFailure(true)
        .build()

    // Her paralel range diliminin kendi ayri TCP soketinden maksimum hizda akmasi icin HTTP/1.1 istemcisi
    val downloadHttpClient: OkHttpClient = sharedHttpClient.newBuilder()
        .connectTimeout(8, TimeUnit.SECONDS)
        .readTimeout(20, TimeUnit.SECONDS)
        .protocols(listOf(Protocol.HTTP_1_1))
        .build()

    private val JSON_MEDIA = "application/json; charset=utf-8".toMediaType()

    private const val UA_DESKTOP =
        "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/126.0.0.0 Safari/537.36"
    const val UA_VISIONOS =
        "Mozilla/5.0 (Macintosh; Intel Mac OS X 15_7_3) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/26.0 Safari/605.1.15"
    const val UA_ANDROID_VR =
        "com.google.android.apps.youtube.vr.oculus/1.56.21 (Linux; U; Android 12L; eureka-user Build/SQ3A.220605.009.A1) gzip"
    const val UA_IOS =
        "com.google.ios.youtube/20.03.02 (iPhone16,2; U; CPU iOS 18_2_1 like Mac OS X;)"

    private data class CachedStream(
        val info: StreamInfo,
        val expiresAtMs: Long
    )

    private data class CachedSearch(
        val results: List<SearchResult>,
        val expiresAtMs: Long
    )

    private const val STREAM_CACHE_TTL_MS = 180_000L
    private const val SEARCH_CACHE_TTL_MS = 60_000L
    private val warmupScope = CoroutineScope(Dispatchers.IO + SupervisorJob())
    private val streamCache = ConcurrentHashMap<String, CachedStream>()
    private val searchCache = ConcurrentHashMap<String, CachedSearch>()
    private val searchIdCache = ConcurrentHashMap<String, String>()
    private val inFlightResolves = ConcurrentHashMap<String, Deferred<StreamInfo?>>()

    @Volatile private var cachedVisitorId: String? = null
    @Volatile private var visitorIdTimestamp: Long = 0L

    fun warmUpAsync() {
        warmupScope.launch {
            try {
                getFastVisitorId()
            } catch (_: Exception) {}
        }
    }

    fun prefetchAudioStream(videoId: String) {
        if (videoId.isBlank()) return
        val cacheKey = "$videoId:false"
        val cached = streamCache[cacheKey]
        if (cached != null && System.currentTimeMillis() < cached.expiresAtMs) return
        warmupScope.launch {
            try {
                resolveAudioStream(videoId, preferIosFirst = false)
            } catch (_: Exception) {}
        }
    }

    fun invalidateCachedStream(videoId: String) {
        if (videoId.isBlank()) return
        streamCache.remove("$videoId:false")
        streamCache.remove("$videoId:true")
    }

    private suspend fun getFastVisitorId(): String? = withContext(Dispatchers.IO) {
        val now = System.currentTimeMillis()
        if (!cachedVisitorId.isNullOrEmpty() && (now - visitorIdTimestamp) < 6 * 3600 * 1000L) {
            return@withContext cachedVisitorId
        }

        try {
            val reqBody = JSONObject().apply {
                put("context", JSONObject().apply {
                    put("client", JSONObject().apply {
                        put("clientName", "WEB")
                        put("clientVersion", "2.20250101.00.00")
                        put("hl", "tr")
                        put("gl", "TR")
                    })
                })
            }

            val req = Request.Builder()
                .url("https://www.youtube.com/youtubei/v1/visitor_id")
                .header("User-Agent", UA_DESKTOP)
                .header("Content-Type", "application/json")
                .post(reqBody.toString().toRequestBody(JSON_MEDIA))
                .build()

            sharedHttpClient.newCall(req).execute().use { resp ->
                val bodyStr = resp.body?.string().orEmpty()
                val json = JSONObject(bodyStr)
                val vis = json.optJSONObject("responseContext")?.optString("visitorData")
                if (!vis.isNullOrEmpty()) {
                    cachedVisitorId = vis
                    visitorIdTimestamp = now
                    return@withContext vis
                }
            }
        } catch (_: Exception) {}
        return@withContext cachedVisitorId
    }

    suspend fun search(query: String): List<SearchResult> = withContext(Dispatchers.IO) {
        val rawTrimmed = query.trim()
        if (rawTrimmed.isEmpty()) return@withContext emptyList()
        val effectiveQuery = MusicScanner.extractYouTubeId(rawTrimmed) ?: rawTrimmed
        val cacheKey = effectiveQuery.lowercase()
        val now = System.currentTimeMillis()
        searchCache[cacheKey]?.let { cached ->
            if (now < cached.expiresAtMs) return@withContext cached.results
        }

        val results = mutableListOf<SearchResult>()
        val seenIds = HashSet<String>()
        try {
            val reqBody = JSONObject().apply {
                put("query", effectiveQuery)
                // Yalnizca video sonuclari (Shorts/Karisim/Kanal kalabaligi olmadan daha kucuk JSON ve yuksek isabet)
                put("params", "EgIQAQ==")
                put("context", JSONObject().apply {
                    put("client", JSONObject().apply {
                        put("clientName", "WEB")
                        put("clientVersion", "2.20250101.00.00")
                        put("hl", "tr")
                        put("gl", "TR")
                    })
                })
            }

            val request = Request.Builder()
                .url("https://www.youtube.com/youtubei/v1/search?prettyPrint=false")
                .header("User-Agent", UA_DESKTOP)
                .header("Content-Type", "application/json")
                .header("Origin", "https://www.youtube.com")
                .post(reqBody.toString().toRequestBody(JSON_MEDIA))
                .build()

            val bodyStr = suspendCancellableCoroutine<String?> { cont ->
                val call = sharedHttpClient.newCall(request)
                cont.invokeOnCancellation { call.cancel() }
                call.enqueue(object : Callback {
                    override fun onFailure(call: Call, e: IOException) {
                        if (cont.isActive) cont.resume(null)
                    }
                    override fun onResponse(call: Call, response: Response) {
                        val txt = try { response.use { it.body?.string() } } catch (_: Exception) { null }
                        if (cont.isActive) cont.resume(txt)
                    }
                })
            } ?: return@withContext emptyList()

            val json = JSONObject(bodyStr)
            val renderers = mutableListOf<JSONObject>()
            findVideoRenderers(json, renderers)

            for (vr in renderers) {
                val videoId = vr.optString("videoId")
                if (videoId.length != 11 || !seenIds.add(videoId)) continue

                val titleObj = vr.optJSONObject("title")
                val title = titleObj?.optJSONArray("runs")?.optJSONObject(0)?.optString("text")
                    ?: titleObj?.optString("simpleText") ?: continue

                val lengthObj = vr.optJSONObject("lengthText")
                val duration = lengthObj?.optString("simpleText")
                    ?: lengthObj?.optJSONArray("runs")?.optJSONObject(0)?.optString("text") ?: ""
                if (duration.isBlank() || duration.contains("CANLI", ignoreCase = true) || duration.contains("LIVE", ignoreCase = true)) {
                    continue
                }

                val ownerObj = vr.optJSONObject("ownerText")
                    ?: vr.optJSONObject("shortBylineText")
                    ?: vr.optJSONObject("longBylineText")
                val artist = ownerObj?.optJSONArray("runs")?.optJSONObject(0)?.optString("text") ?: "YouTube"

                // PC (search.c mqdefault) ile %100 uyumlu, siyah ust/alt seritsiz tam 16:9 kapak
                val thumbUrl = "https://i.ytimg.com/vi/$videoId/mqdefault.jpg"

                results.add(SearchResult(videoId, title, artist, duration, thumbUrl))
                if (results.size >= 30) break
            }
            if (results.isNotEmpty()) {
                if (searchCache.size > 24) {
                    val cut = System.currentTimeMillis()
                    searchCache.entries.removeIf { it.value.expiresAtMs <= cut }
                    if (searchCache.size > 24) searchCache.clear()
                }
                searchCache[cacheKey] = CachedSearch(results.toList(), System.currentTimeMillis() + SEARCH_CACHE_TTL_MS)
            }
        } catch (_: Exception) {}
        return@withContext results
    }

    suspend fun resolveAudioStream(
        videoId: String,
        preferIosFirst: Boolean = false,
        bypassCache: Boolean = false
    ): StreamInfo? {
        if (videoId.isBlank()) return null
        val cacheKey = "$videoId:$preferIosFirst"
        val now = System.currentTimeMillis()
        if (!bypassCache) {
            val cached = streamCache[cacheKey]
            if (cached != null && now < cached.expiresAtMs) {
                return cached.info
            }
        } else {
            streamCache.remove(cacheKey)
        }

        val existing = if (!bypassCache) inFlightResolves[cacheKey] else null
        if (existing != null && existing.isActive) {
            return try {
                existing.await()
            } catch (_: Exception) {
                null
            }
        }

        val deferred = warmupScope.async {
            // VISIONOS + visitorData tum byte araliklarinda 403'suz tek kararli istemci (~280ms);
            // IOS/ANDROID_VR yalnizca VISIONOS basarisiz olursa son yedek olarak denenir!
            var resolved = tryResolveWithVisionOs(videoId)
            if (resolved == null && bypassCache) {
                cachedVisitorId = null
                visitorIdTimestamp = 0L
                resolved = tryResolveWithVisionOs(videoId)
            }
            if (resolved == null) {
                resolved = if (preferIosFirst) {
                    tryResolveWithIos(videoId) ?: tryResolveWithAndroidVr(videoId)
                } else {
                    tryResolveWithAndroidVr(videoId) ?: tryResolveWithIos(videoId)
                }
            }
            if (resolved != null) {
                if (streamCache.size > 64) {
                    val t = System.currentTimeMillis()
                    streamCache.entries.removeIf { it.value.expiresAtMs <= t }
                    if (streamCache.size > 64) streamCache.clear()
                }
                streamCache[cacheKey] = CachedStream(resolved, System.currentTimeMillis() + STREAM_CACHE_TTL_MS)
            }
            resolved
        }
        inFlightResolves[cacheKey] = deferred
        return try {
            deferred.await()
        } finally {
            inFlightResolves.remove(cacheKey, deferred)
        }
    }

    private fun buildCleanSpotifyQueries(raw: String): Pair<String, String> {
        val dashIdx = raw.indexOf(" - ")
        var artist = if (dashIdx > 0) raw.substring(0, dashIdx).trim() else ""
        val songRaw = if (dashIdx > 0) raw.substring(dashIdx + 3).trim() else raw.trim()
        val commaIdx = artist.indexOf(',')
        if (commaIdx > 0) artist = artist.substring(0, commaIdx).trim()
        val cleanSong = songRaw
            .replace(Regex("""\([^)]*\)"""), " ")
            .replace(Regex("""\[[^\]]*\]"""), " ")
            .replace(Regex("""\s{2,}"""), " ")
            .trim()
            .ifEmpty { songRaw }
        val primary = if (artist.isNotEmpty()) "$artist $cleanSong" else cleanSong
        return primary to cleanSong
    }

    private fun parseDurationTextSec(dur: String): Int {
        val parts = dur.trim().split(":").mapNotNull { it.toIntOrNull() }
        return when (parts.size) {
            2 -> parts[0] * 60 + parts[1]
            3 -> parts[0] * 3600 + parts[1] * 60 + parts[2]
            else -> 0
        }
    }

    suspend fun resolveSearchToVideoId(query: String): String? {
        val clean = query.trim()
        if (clean.isEmpty()) return null
        MusicScanner.extractYouTubeId(clean)?.let { return it }
        val key = clean.lowercase()
        searchIdCache[key]?.let { return it }
        val (qPrimary, qSong) = buildCleanSpotifyQueries(clean)
        var hits = search(qPrimary.ifEmpty { clean })
        if (hits.isEmpty() && qSong.isNotEmpty() && !qSong.equals(qPrimary, ignoreCase = true)) {
            hits = search(qSong)
        }
        val picked = hits.firstOrNull { parseDurationTextSec(it.durationText) in 45..900 } ?: hits.firstOrNull()
        val vid = picked?.videoId?.takeIf { it.length == 11 } ?: return null
        if (searchIdCache.size > 64) searchIdCache.clear()
        searchIdCache[key] = vid
        return vid
    }

    suspend fun resolvePlayableStreamForQuery(query: String): Pair<String, StreamInfo>? {
        val clean = query.trim()
        if (clean.isEmpty()) return null
        val key = clean.lowercase()
        searchIdCache[key]?.let { cachedVid ->
            val st = resolveAudioStream(cachedVid, preferIosFirst = false)
            if (st != null && st.url.isNotBlank()) return cachedVid to st
            invalidateCachedStream(cachedVid)
            searchIdCache.remove(key)
        }
        val (qPrimary, qSong) = buildCleanSpotifyQueries(clean)
        var hits = search(qPrimary.ifEmpty { clean })
        if (hits.isEmpty() && qSong.isNotEmpty() && !qSong.equals(qPrimary, ignoreCase = true)) {
            hits = search(qSong)
        }
        if (hits.isEmpty()) return null
        val ordered = hits.filter { parseDurationTextSec(it.durationText) in 45..900 } +
            hits.filterNot { parseDurationTextSec(it.durationText) in 45..900 }
        for (cand in ordered.take(4)) {
            if (cand.videoId.length != 11) continue
            val st = resolveAudioStream(cand.videoId, preferIosFirst = false)
            if (st != null && st.url.isNotBlank()) {
                if (searchIdCache.size > 64) searchIdCache.clear()
                searchIdCache[key] = cand.videoId
                return cand.videoId to st
            }
        }
        return null
    }

    fun prefetchSearchTitle(query: String) {
        val clean = query.trim()
        if (clean.isEmpty()) return
        warmupScope.launch {
            try {
                resolvePlayableStreamForQuery(clean)
            } catch (_: Exception) {}
        }
    }

    fun parseSpotifyUrl(rawUrl: String): Pair<String, String>? {
        val s = rawUrl.trim()
        if (s.isEmpty()) return null
        val rxWeb = Regex("""(?:spotify\.com/(?:intl-[a-z-]+/)?|spotify:)(playlist|album|track)[/:]([A-Za-z0-9]{16,32})""", RegexOption.IGNORE_CASE)
        val m = rxWeb.find(s) ?: return null
        return m.groupValues[1].lowercase() to m.groupValues[2]
    }

    fun parseSpotifyEmbedHtml(html: String): SpotifyPlaylistData? {
        val idx = html.indexOf("__NEXT_DATA__")
        if (idx < 0) return null
        val gt = html.indexOf('>', idx)
        if (gt < 0) return null
        val endTag = html.indexOf("</script>", gt + 1)
        val jsonStr = (if (endTag > gt) html.substring(gt + 1, endTag) else html.substring(gt + 1)).trim()
        return try {
            val root = JSONObject(jsonStr)
            val entity = root.optJSONObject("props")
                ?.optJSONObject("pageProps")
                ?.optJSONObject("state")
                ?.optJSONObject("data")
                ?.optJSONObject("entity") ?: return null
            val name = entity.optString("name", "").replace('\u00A0', ' ').trim()
            val arr = entity.optJSONArray("trackList")
            val tracks = mutableListOf<SpotifyTrackItem>()
            if (arr != null) {
                for (i in 0 until arr.length()) {
                    val obj = arr.optJSONObject(i) ?: continue
                    val title = obj.optString("title", "").replace('\u00A0', ' ').trim()
                    if (title.isEmpty()) continue
                    val artist = obj.optString("subtitle", "").replace('\u00A0', ' ').trim()
                    val durMs = obj.optLong("duration", 0L)
                    tracks.add(SpotifyTrackItem(title = title, artist = artist, durationSec = (durMs / 1000L).toInt().coerceAtLeast(0)))
                }
            }
            if (tracks.isEmpty() && name.isNotEmpty()) {
                val sub = entity.optString("subtitle", "").replace('\u00A0', ' ').trim()
                tracks.add(SpotifyTrackItem(title = name, artist = sub, durationSec = 0))
            }
            if (tracks.isEmpty()) null else SpotifyPlaylistData(name.ifEmpty { "Spotify Listesi" }, tracks)
        } catch (_: Exception) {
            null
        }
    }

    suspend fun fetchSpotifyPlaylist(rawUrl: String): SpotifyPlaylistData? = withContext(Dispatchers.IO) {
        val trimmed = rawUrl.trim()
        if (trimmed.isEmpty()) return@withContext null
        var parsed = parseSpotifyUrl(trimmed)
        if (parsed == null && (trimmed.contains("spotify.link", ignoreCase = true) || trimmed.contains("spoti.fi", ignoreCase = true))) {
            try {
                val req = Request.Builder().url(trimmed).header("User-Agent", UA_DESKTOP).get().build()
                sharedHttpClient.newCall(req).execute().use { resp ->
                    parsed = parseSpotifyUrl(resp.request.url.toString())
                }
            } catch (_: Exception) {}
        }
        val (spType, spId) = parsed ?: return@withContext null
        val embedUrl = "https://open.spotify.com/embed/$spType/$spId"
        return@withContext try {
            val req = Request.Builder().url(embedUrl).header("User-Agent", UA_DESKTOP).get().build()
            sharedHttpClient.newCall(req).execute().use { resp ->
                if (!resp.isSuccessful) return@use null
                val html = resp.body?.string().orEmpty()
                parseSpotifyEmbedHtml(html)
            }
        } catch (_: Exception) {
            null
        }
    }

    private suspend fun tryResolveWithVisionOs(videoId: String): StreamInfo? {
        val visitorId = getFastVisitorId()
        return try {
            val reqBody = JSONObject().apply {
                put("videoId", videoId)
                put("contentCheckOk", true)
                put("racyCheckOk", true)
                put("playbackContext", JSONObject().apply {
                    put("contentPlaybackContext", JSONObject().apply {
                        put("html5Preference", "HTML5_PREF_WANTS")
                        put("signatureTimestamp", 20753)
                    })
                })
                put("context", JSONObject().apply {
                    put("client", JSONObject().apply {
                        put("clientName", "VISIONOS")
                        put("clientVersion", "1.02")
                        put("deviceMake", "Apple")
                        put("deviceModel", "RealityDevice17,1")
                        put("userAgent", UA_VISIONOS)
                        put("osName", "visionOS")
                        put("osVersion", "26.5.23O471")
                        put("hl", "en")
                        put("gl", "US")
                        if (!visitorId.isNullOrEmpty()) {
                            put("visitorData", visitorId)
                        }
                    })
                })
            }

            val reqBuilder = Request.Builder()
                .url("https://www.youtube.com/youtubei/v1/player?prettyPrint=false")
                .header("User-Agent", UA_VISIONOS)
                .header("Content-Type", "application/json")
                .header("X-YouTube-Client-Name", "101")
                .header("X-YouTube-Client-Version", "1.02")

            if (!visitorId.isNullOrEmpty()) {
                reqBuilder.header("X-Goog-Visitor-Id", visitorId)
            }

            sharedHttpClient.newCall(reqBuilder.post(reqBody.toString().toRequestBody(JSON_MEDIA)).build()).execute().use { resp ->
                if (!resp.isSuccessful) return null
                val bodyStr = resp.body?.string() ?: return null
                extractBestAudio(JSONObject(bodyStr), UA_VISIONOS)
            }
        } catch (_: Exception) {
            null
        }
    }

    private fun tryResolveWithIos(videoId: String): StreamInfo? {
        return try {
            val reqBody = JSONObject().apply {
                put("videoId", videoId)
                put("contentCheckOk", true)
                put("racyCheckOk", true)
                put("context", JSONObject().apply {
                    put("client", JSONObject().apply {
                        put("clientName", "IOS")
                        put("clientVersion", "20.03.02")
                        put("deviceMake", "Apple")
                        put("deviceModel", "iPhone16,2")
                        put("userAgent", UA_IOS)
                        put("osName", "iPhone")
                        put("osVersion", "18.2.1.22C161")
                        put("hl", "en")
                        put("gl", "US")
                    })
                })
            }

            val req = Request.Builder()
                .url("https://www.youtube.com/youtubei/v1/player?prettyPrint=false")
                .header("User-Agent", UA_IOS)
                .header("Content-Type", "application/json")
                .header("X-YouTube-Client-Name", "5")
                .header("X-YouTube-Client-Version", "20.03.02")
                .post(reqBody.toString().toRequestBody(JSON_MEDIA))
                .build()

            sharedHttpClient.newCall(req).execute().use { resp ->
                if (!resp.isSuccessful) return null
                val bodyStr = resp.body?.string() ?: return null
                extractBestAudio(JSONObject(bodyStr), UA_IOS)
            }
        } catch (_: Exception) {
            null
        }
    }

    private fun tryResolveWithAndroidVr(videoId: String): StreamInfo? {
        return try {
            val reqBody = JSONObject().apply {
                put("videoId", videoId)
                put("contentCheckOk", true)
                put("racyCheckOk", true)
                put("context", JSONObject().apply {
                    put("client", JSONObject().apply {
                        put("clientName", "ANDROID_VR")
                        put("clientVersion", "1.56.21")
                        put("deviceMake", "Oculus")
                        put("deviceModel", "Quest 3")
                        put("androidSdkVersion", 32)
                        put("userAgent", UA_ANDROID_VR)
                        put("osName", "Android")
                        put("osVersion", "12L")
                        put("hl", "en")
                        put("gl", "US")
                    })
                })
            }

            val req = Request.Builder()
                .url("https://www.youtube.com/youtubei/v1/player?prettyPrint=false")
                .header("User-Agent", UA_ANDROID_VR)
                .header("Content-Type", "application/json")
                .header("X-YouTube-Client-Name", "28")
                .header("X-YouTube-Client-Version", "1.56.21")
                .post(reqBody.toString().toRequestBody(JSON_MEDIA))
                .build()

            sharedHttpClient.newCall(req).execute().use { resp ->
                if (!resp.isSuccessful) return null
                val bodyStr = resp.body?.string() ?: return null
                extractBestAudio(JSONObject(bodyStr), UA_ANDROID_VR)
            }
        } catch (_: Exception) {
            null
        }
    }

    private fun extractBestAudio(json: JSONObject, ua: String): StreamInfo? {
        val status = json.optJSONObject("playabilityStatus")?.optString("status").orEmpty()
        if (status.equals("ERROR", ignoreCase = true) || status.equals("LOGIN_REQUIRED", ignoreCase = true)) {
            return null
        }

        val streaming = json.optJSONObject("streamingData") ?: return null
        val candidateArrays = listOfNotNull(
            streaming.optJSONArray("adaptiveFormats"),
            streaming.optJSONArray("formats")
        )
        if (candidateArrays.isEmpty()) return null

        var bestMp4: StreamInfo? = null
        var bestMp4Bitrate = 0
        var bestAny: StreamInfo? = null
        var bestAnyBitrate = 0

        for (arr in candidateArrays) {
            for (i in 0 until arr.length()) {
                val fmt = arr.getJSONObject(i)
                val mime = fmt.optString("mimeType", "")
                if (!mime.startsWith("audio/")) continue

                val url = fmt.optString("url")
                if (!url.startsWith("http")) continue

                val bitrate = fmt.optInt("bitrate", 0)
                val contentLength = fmt.optLong("contentLength", 0L)
                val isMp4 = mime.startsWith("audio/mp4")
                val cleanMime = if (isMp4) "audio/mp4" else "audio/webm"
                val ext = if (isMp4) "m4a" else "ogg"
                val info = StreamInfo(url, cleanMime, ext, bitrate, contentLength, ua)

                if (isMp4 && bitrate > bestMp4Bitrate) {
                    bestMp4Bitrate = bitrate
                    bestMp4 = info
                }
                if (bitrate > bestAnyBitrate) {
                    bestAnyBitrate = bitrate
                    bestAny = info
                }
            }
            if (bestMp4 != null) break
        }
        return bestMp4 ?: bestAny
    }

    private fun findVideoRenderers(obj: Any?, list: MutableList<JSONObject>) {
        when (obj) {
            is JSONObject -> {
                if (obj.has("videoRenderer")) {
                    obj.optJSONObject("videoRenderer")?.let { list.add(it) }
                }
                val keys = obj.keys()
                while (keys.hasNext()) {
                    val key = keys.next()
                    findVideoRenderers(obj.opt(key), list)
                }
            }
            is JSONArray -> {
                for (i in 0 until obj.length()) {
                    findVideoRenderers(obj.opt(i), list)
                }
            }
        }
    }
}
