package com.aurns.player.downloader

import android.content.ContentValues
import android.content.Context
import android.media.MediaScannerConnection
import android.os.Build
import android.os.Environment
import android.provider.MediaStore
import android.widget.Toast
import com.aurns.player.UpdateHelpers
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import okhttp3.Call
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.File
import java.io.FileOutputStream
import java.io.RandomAccessFile
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicLong
import java.util.concurrent.atomic.AtomicLongArray

enum class DownloadStatus {
    IDLE,
    DOWNLOADING,
    PAUSED
}

data class DownloadProgress(
    val title: String,
    val percent: Int,
    val isRunning: Boolean,
    val isDone: Boolean = false,
    val error: String? = null,
    val headline: String = "",
    val activeVideoId: String = "",
    val queuedVideoIds: Set<String> = emptySet(),
    val queueCount: Int = 0,
    val isPaused: Boolean = false,
    val status: DownloadStatus = when {
        isPaused -> DownloadStatus.PAUSED
        isRunning -> DownloadStatus.DOWNLOADING
        else -> DownloadStatus.IDLE
    }
)

class AudioDownloadManager internal constructor(
    private val context: Context?,
    private val cacheDirProvider: () -> File,
    private val streamResolver: suspend (videoId: String, preferIosFirst: Boolean, bypassCache: Boolean) -> StreamInfo?,
    private val searchResolver: suspend (query: String) -> String?,
    private val prefetcher: (videoId: String) -> Unit,
    private val fileSaver: (tempFile: File, safeFileName: String, title: String, artist: String, mimeType: String) -> Boolean,
    private val httpClient: OkHttpClient = InnertubeResolver.downloadHttpClient,
    private val mainDispatcher: CoroutineDispatcher = Dispatchers.Main,
    private val ioDispatcher: CoroutineDispatcher = Dispatchers.IO,
    private val toastNotifier: (String) -> Unit = {}
) {

    constructor(context: Context) : this(
        context = context,
        cacheDirProvider = { context.cacheDir },
        streamResolver = { videoId, preferIosFirst, bypassCache ->
            InnertubeResolver.resolveAudioStream(videoId, preferIosFirst = preferIosFirst, bypassCache = bypassCache)
        },
        searchResolver = { query ->
            InnertubeResolver.search(query).firstOrNull()?.videoId
        },
        prefetcher = { videoId ->
            InnertubeResolver.prefetchAudioStream(videoId)
        },
        fileSaver = { tempFile, safeFileName, title, artist, mimeType ->
            saveTrackToAndroidMediaStore(context, tempFile, safeFileName, title, artist, mimeType)
        },
        httpClient = InnertubeResolver.downloadHttpClient,
        mainDispatcher = Dispatchers.Main,
        ioDispatcher = Dispatchers.IO,
        toastNotifier = { msg ->
            Toast.makeText(context, msg, Toast.LENGTH_SHORT).show()
        }
    )

    private data class QueuedTrackDownload(
        val videoId: String,
        val title: String,
        val artist: String,
        val customHeadline: String
    )

    private data class PausedTrackState(
        val item: QueuedTrackDownload,
        val resolvedId: String,
        val tempFile: File?,
        val totalBytes: Long,
        val sliceCompleted: LongArray?,
        val lastPercent: Int,
        val headline: String,
        val streamInfo: StreamInfo?
    )

    private val scope = CoroutineScope(ioDispatcher + SupervisorJob())
    private val stateLock = Any()
    private var downloadJob: Job? = null
    private val pendingQueue = ArrayDeque<QueuedTrackDownload>()
    private val activeCalls = ConcurrentHashMap.newKeySet<Call>()
    private val pauseRequested = AtomicBoolean(false)
    private val cancelRequested = AtomicBoolean(false)
    private val sessionGen = AtomicLong(0L)

    @Volatile private var status: DownloadStatus = DownloadStatus.IDLE
    @Volatile private var activeItem: QueuedTrackDownload? = null
    @Volatile private var pausedState: PausedTrackState? = null
    @Volatile private var activeTempFile: File? = null
    @Volatile private var activeResolvedId: String = ""
    @Volatile private var activeTotalBytes: Long = 0L
    @Volatile private var activeSliceCompleted: AtomicLongArray? = null
    @Volatile private var activeHeadlineState: String = ""
    @Volatile private var activeStreamInfo: StreamInfo? = null

    @Volatile private var queuedIdsSnapshot: Set<String> = emptySet()
    @Volatile private var activeDownloadId: String = ""
    var onCancelPlaylistQueue: (() -> Unit)? = null

    private val _currentProgress = MutableStateFlow(DownloadProgress("", 0, false))
    val currentProgress: StateFlow<DownloadProgress> = _currentProgress.asStateFlow()

    var onDownloadFinishedListener: ((String) -> Unit)? = null

    private fun refreshQueueSnapshot(): Set<String> {
        val snap = synchronized(stateLock) {
            pendingQueue.mapNotNullTo(HashSet()) { it.videoId.takeIf(String::isNotBlank) }
        }
        queuedIdsSnapshot = snap
        return snap
    }

    private fun emitProgress(
        title: String,
        percent: Int,
        isRunning: Boolean,
        isDone: Boolean = false,
        error: String? = null,
        headline: String = "",
        videoId: String = activeDownloadId,
        isPaused: Boolean = false,
        explicitStatus: DownloadStatus? = null
    ) {
        val queued = queuedIdsSnapshot
        val resolvedStatus = explicitStatus ?: when {
            isPaused -> DownloadStatus.PAUSED
            isRunning -> DownloadStatus.DOWNLOADING
            else -> DownloadStatus.IDLE
        }
        _currentProgress.value = DownloadProgress(
            title = title,
            percent = percent.coerceIn(0, 100),
            isRunning = isRunning,
            isDone = isDone,
            error = error,
            headline = headline,
            activeVideoId = videoId,
            queuedVideoIds = queued,
            queueCount = queued.size,
            isPaused = isPaused,
            status = resolvedStatus
        )

        if (isRunning || isPaused) {
            context?.let { DownloadNotificationHelper.showDownloadNotification(it, title, percent, isPaused) }
        } else if (isDone || error != null) {
            context?.let { DownloadNotificationHelper.dismissNotification(it) }
        }
    }

    fun showBannerMessage(headline: String, title: String, percent: Int, isRunning: Boolean, isDone: Boolean = false) {
        emitProgress(
            title = title,
            percent = percent,
            isRunning = isRunning,
            isDone = isDone,
            headline = headline,
            videoId = activeDownloadId
        )
    }

    private fun isDuplicateItemLocked(videoId: String, title: String): Boolean {
        if (videoId.isNotBlank()) {
            if ((status != DownloadStatus.IDLE && activeItem?.videoId == videoId) ||
                pausedState?.item?.videoId == videoId ||
                pendingQueue.any { it.videoId == videoId }
            ) {
                return true
            }
        }
        if (videoId.isBlank() && title.isNotBlank()) {
            if ((status != DownloadStatus.IDLE && activeItem?.videoId.isNullOrBlank() && activeItem?.title?.equals(title, ignoreCase = true) == true) ||
                (pausedState?.item?.videoId.isNullOrBlank() && pausedState?.item?.title?.equals(title, ignoreCase = true) == true) ||
                pendingQueue.any { it.videoId.isBlank() && it.title.equals(title, ignoreCase = true) }
            ) {
                return true
            }
        }
        return false
    }

    fun startDownload(videoId: String, title: String, artist: String, customHeadline: String = "") {
        synchronized(stateLock) {
            if (isDuplicateItemLocked(videoId, title)) {
                return
            }
            pendingQueue.addLast(QueuedTrackDownload(videoId, title, artist, customHeadline))
            refreshQueueSnapshot()

            if (status == DownloadStatus.DOWNLOADING && downloadJob?.isActive == true) {
                val cur = _currentProgress.value
                if (cur.isRunning) {
                    emitProgress(
                        title = cur.title,
                        percent = cur.percent,
                        isRunning = true,
                        headline = cur.headline,
                        videoId = cur.activeVideoId
                    )
                }
                return
            }
            if (status == DownloadStatus.PAUSED) {
                val cur = _currentProgress.value
                emitProgress(
                    title = cur.title.ifBlank { pausedState?.item?.title ?: title },
                    percent = cur.percent,
                    isRunning = false,
                    isPaused = true,
                    explicitStatus = DownloadStatus.PAUSED,
                    headline = cur.headline.ifBlank { "⏸ İNDİRME DURAKLATILDI" },
                    videoId = cur.activeVideoId.ifBlank { pausedState?.item?.videoId.orEmpty() }
                )
                return
            }

            pauseRequested.set(false)
            cancelRequested.set(false)
            status = DownloadStatus.DOWNLOADING
            launchQueueWorkerLocked()
        }
    }

    private fun launchQueueWorkerLocked() {
        val myGen = sessionGen.incrementAndGet()
        downloadJob = scope.launch {
            try {
                while (isActive) {
                    val nextPair: Pair<QueuedTrackDownload, PausedTrackState?>? = synchronized(stateLock) {
                        if (sessionGen.get() != myGen || pauseRequested.get() || cancelRequested.get() || status != DownloadStatus.DOWNLOADING) {
                            null
                        } else {
                            val resumed = pausedState
                            pausedState = null
                            val nextItem = resumed?.item ?: pendingQueue.removeFirstOrNull()
                            if (nextItem == null) {
                                activeItem = null
                                activeDownloadId = ""
                                activeTempFile = null
                                activeResolvedId = ""
                                activeTotalBytes = 0L
                                activeSliceCompleted = null
                                activeStreamInfo = null
                                status = DownloadStatus.IDLE
                                refreshQueueSnapshot()
                                null
                            } else {
                                activeItem = nextItem
                                activeDownloadId = nextItem.videoId
                                activeResolvedId = resumed?.resolvedId ?: nextItem.videoId
                                activeTotalBytes = resumed?.totalBytes ?: 0L
                                activeStreamInfo = resumed?.streamInfo
                                activeTempFile = resumed?.tempFile
                                activeSliceCompleted = null
                                refreshQueueSnapshot()
                                pendingQueue.firstOrNull()?.let { upcoming ->
                                    runCatching { prefetcher(upcoming.videoId) }
                                }
                                nextItem to resumed
                            }
                        }
                    }

                    val (next, resumed) = nextPair ?: break

                    val ok = downloadTrackInternal(
                        videoId = next.videoId,
                        title = next.title,
                        artist = next.artist,
                        customHeadline = next.customHeadline,
                        showErrorToast = true,
                        resumeState = resumed,
                        ownerGen = myGen
                    )

                    val shouldNotifyFinished = synchronized(stateLock) {
                        ok && isActive && sessionGen.get() == myGen && !pauseRequested.get() && !cancelRequested.get()
                    }
                    if (shouldNotifyFinished) {
                        delay(25)
                        withContext(mainDispatcher) {
                            onDownloadFinishedListener?.invoke(next.videoId)
                        }
                    }
                }
            } finally {
                synchronized(stateLock) {
                    if (sessionGen.get() == myGen) {
                        if (!pauseRequested.get() && !cancelRequested.get()) {
                            activeItem = null
                            activeDownloadId = ""
                            activeTempFile = null
                            activeResolvedId = ""
                            activeTotalBytes = 0L
                            activeSliceCompleted = null
                            activeStreamInfo = null
                            if (status == DownloadStatus.DOWNLOADING) {
                                status = DownloadStatus.IDLE
                            }
                            downloadJob = null
                        }
                    }
                }
            }
        }
    }

    fun pauseDownloads() {
        val jobToCancel: Job?
        synchronized(stateLock) {
            if (status != DownloadStatus.DOWNLOADING) return
            pauseRequested.set(true)
            status = DownloadStatus.PAUSED
            sessionGen.incrementAndGet()

            val curItem = activeItem
            val curProg = _currentProgress.value
            if (curItem != null) {
                val sliceSnap = activeSliceCompleted?.let { arr ->
                    LongArray(arr.length()) { idx -> arr.get(idx) }
                }
                pausedState = PausedTrackState(
                    item = curItem,
                    resolvedId = activeResolvedId.ifBlank { curItem.videoId },
                    tempFile = activeTempFile,
                    totalBytes = activeTotalBytes,
                    sliceCompleted = sliceSnap,
                    lastPercent = curProg.percent,
                    headline = activeHeadlineState.ifBlank { curItem.customHeadline },
                    streamInfo = activeStreamInfo
                )
            }
            activeTempFile = null
            activeSliceCompleted = null
            jobToCancel = downloadJob
            downloadJob = null

            val activeTitle = curProg.title.ifBlank { curItem?.title.orEmpty() }
            val activeId = activeDownloadId.ifBlank { curProg.activeVideoId.ifBlank { curItem?.videoId.orEmpty() } }
            refreshQueueSnapshot()
            emitProgress(
                title = activeTitle,
                percent = curProg.percent,
                isRunning = false,
                isDone = false,
                error = null,
                headline = "⏸ İNDİRME DURAKLATILDI",
                videoId = activeId,
                isPaused = true,
                explicitStatus = DownloadStatus.PAUSED
            )
        }
        jobToCancel?.cancel()
        cancelAllActiveCalls()
    }

    fun resumeDownloads() {
        synchronized(stateLock) {
            if (status != DownloadStatus.PAUSED) return
            if (pausedState == null && pendingQueue.isEmpty()) {
                pauseRequested.set(false)
                cancelRequested.set(false)
                status = DownloadStatus.IDLE
                activeItem = null
                activeDownloadId = ""
                refreshQueueSnapshot()
                _currentProgress.value = DownloadProgress("", 0, isRunning = false, isPaused = false, status = DownloadStatus.IDLE)
                return
            }
            pauseRequested.set(false)
            cancelRequested.set(false)
            status = DownloadStatus.DOWNLOADING
            val targetItem = pausedState?.item ?: pendingQueue.firstOrNull()
            val pct = pausedState?.lastPercent ?: _currentProgress.value.percent
            val head = pausedState?.headline?.ifBlank { "PARÇA İNDİRİLİYOR (DEVAM EDİLİYOR)" } ?: "PARÇA İNDİRİLİYOR"
            emitProgress(
                title = targetItem?.title ?: _currentProgress.value.title,
                percent = pct.coerceAtLeast(2),
                isRunning = true,
                isPaused = false,
                explicitStatus = DownloadStatus.DOWNLOADING,
                headline = head,
                videoId = targetItem?.videoId.orEmpty()
            )
            launchQueueWorkerLocked()
        }
    }

    fun cancelAllDownloads() {
        val jobToCancel: Job?
        val cancelCallback = onCancelPlaylistQueue
        synchronized(stateLock) {
            cancelRequested.set(true)
            pauseRequested.set(false)
            sessionGen.incrementAndGet()
            status = DownloadStatus.IDLE

            pendingQueue.clear()
            refreshQueueSnapshot()

            pausedState?.tempFile?.let { f ->
                if (f.exists()) runCatching { f.delete() }
            }
            pausedState = null
            activeTempFile?.let { f ->
                if (f.exists()) runCatching { f.delete() }
            }
            activeTempFile = null
            activeItem = null
            activeDownloadId = ""
            activeResolvedId = ""
            activeTotalBytes = 0L
            activeSliceCompleted = null
            activeStreamInfo = null

            jobToCancel = downloadJob
            downloadJob = null
            _currentProgress.value = DownloadProgress("", 0, isRunning = false, isPaused = false, status = DownloadStatus.IDLE)
        }
        jobToCancel?.cancel()
        cancelAllActiveCalls()
        cancelCallback?.invoke()
        context?.let { DownloadNotificationHelper.dismissNotification(it) }
    }

    fun cancelActiveDownload() {
        cancelAllDownloads()
    }

    fun clearFinishedBanner() {
        synchronized(stateLock) {
            val cur = _currentProgress.value
            if (!cur.isRunning && !cur.isPaused) {
                _currentProgress.value = DownloadProgress("", 0, isRunning = false, isPaused = false, status = DownloadStatus.IDLE)
            }
        }
    }

    private inline fun <T> executeTrackedCall(req: Request, block: (okhttp3.Response) -> T): T {
        if (pauseRequested.get() || cancelRequested.get()) {
            throw CancellationException("Download paused or cancelled")
        }
        val call = httpClient.newCall(req)
        activeCalls.add(call)
        return try {
            if (pauseRequested.get() || cancelRequested.get()) {
                call.cancel()
                throw CancellationException("Download paused or cancelled")
            }
            call.execute().use(block)
        } finally {
            activeCalls.remove(call)
        }
    }

    private fun cancelAllActiveCalls() {
        for (call in activeCalls) {
            runCatching { call.cancel() }
        }
    }

    suspend fun downloadTrackSync(
        videoId: String,
        title: String,
        artist: String,
        customHeadline: String = "",
        showErrorToast: Boolean = false
    ): Boolean = downloadTrackInternal(
        videoId = videoId,
        title = title,
        artist = artist,
        customHeadline = customHeadline,
        showErrorToast = showErrorToast,
        resumeState = null,
        ownerGen = null
    )

    private suspend fun downloadTrackInternal(
        videoId: String,
        title: String,
        artist: String,
        customHeadline: String,
        showErrorToast: Boolean,
        resumeState: PausedTrackState?,
        ownerGen: Long?
    ): Boolean = withContext(ioDispatcher) {
        val activeHeadline = customHeadline.ifEmpty { "PARÇA İNDİRİLİYOR (YÜKSEK HIZ)" }
        activeHeadlineState = activeHeadline
        val initialPct = resumeState?.lastPercent?.coerceIn(2, 99) ?: 2
        emitProgress(
            title = title,
            percent = initialPct,
            isRunning = true,
            headline = activeHeadline,
            videoId = videoId,
            explicitStatus = DownloadStatus.DOWNLOADING
        )

        val resolvedId = when {
            resumeState != null && resumeState.resolvedId.length == 11 -> resumeState.resolvedId
            videoId.length == 11 -> videoId
            else -> searchResolver(title).orEmpty()
        }
        activeResolvedId = resolvedId
        activeDownloadId = resolvedId.ifBlank { videoId }

        val streamInfo = resumeState?.streamInfo
            ?: if (resolvedId.length == 11) streamResolver(resolvedId, false, false) else null
        if (streamInfo == null || streamInfo.url.isEmpty()) {
            if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                throw CancellationException("Download paused or cancelled")
            }
            if (showErrorToast) {
                withContext(mainDispatcher) {
                    toastNotifier("Ses akışı alınamadı, tekrar deneyin.")
                }
            }
            emitProgress(title, 0, isRunning = false, error = "Ses akışı alınamadı", headline = activeHeadline, videoId = "")
            return@withContext false
        }

        if (pauseRequested.get() || cancelRequested.get() || !isActive) {
            throw CancellationException("Download paused or cancelled")
        }

        activeStreamInfo = streamInfo
        activeTotalBytes = streamInfo.contentLength

        val safeBaseName = title
            .replace(Regex("\\[([A-Za-z0-9_-]{11})]\\s*$"), "")
            .replace(Regex("[^a-zA-Z0-9çğıöşüÇĞİÖŞÜ\\s-_.]"), "")
            .trim()
            .ifEmpty { "Aurns_Track_${System.currentTimeMillis()}" }
            .take(64)

        val idSuffix = if (resolvedId.length == 11) " [$resolvedId]" else ""
        val cacheDir = cacheDirProvider().apply { if (!exists()) mkdirs() }
        val tempFile = resumeState?.tempFile?.takeIf { it.exists() }
            ?: File(cacheDir, "dl_${System.nanoTime()}.tmp")
        if (!tempFile.exists()) runCatching { tempFile.createNewFile() }
        activeTempFile = tempFile

        try {
            val totalBytes = streamInfo.contentLength
            val ua = streamInfo.userAgent.ifBlank { InnertubeResolver.UA_VISIONOS }
            var downloadSuccess = false
            var activeStream = streamInfo

            // 1. 8 Kanallı Paralel Range İndirme Motoru (Slice Resume Destekli)
            if (totalBytes > 64 * 1024) {
                val parallelUrl = streamInfo.url
                try {
                    val ranges = DownloadSpeedHelpers.computeByteRanges(totalBytes, maxChannels = 8)
                    val canResumeSlices = resumeState?.sliceCompleted != null &&
                        resumeState.sliceCompleted.size == ranges.size &&
                        resumeState.totalBytes == totalBytes &&
                        tempFile.exists() &&
                        tempFile.length() == totalBytes

                    if (!canResumeSlices) {
                        RandomAccessFile(tempFile, "rw").use { raf ->
                            raf.setLength(totalBytes)
                        }
                    }

                    val sliceDone = AtomicLongArray(ranges.size)
                    var initialReadSum = 0L
                    if (canResumeSlices) {
                        val saved = resumeState!!.sliceCompleted!!
                        for (i in ranges.indices) {
                            val clamped = saved[i].coerceIn(0L, ranges[i].length)
                            sliceDone.set(i, clamped)
                            initialReadSum += clamped
                        }
                    }
                    activeSliceCompleted = sliceDone

                    val totalReadAtomic = AtomicLong(initialReadSum)
                    val lastUiUpdateMs = AtomicLong(0L)

                    coroutineScope {
                        val jobs = ranges.mapIndexed { sliceIndex, range ->
                            async(ioDispatcher) {
                                downloadSliceWithRetry(
                                    parallelUrl = parallelUrl,
                                    ua = ua,
                                    tempFile = tempFile,
                                    range = range,
                                    sliceIndex = sliceIndex,
                                    sliceDone = sliceDone,
                                    totalBytes = totalBytes,
                                    title = title,
                                    activeHeadline = activeHeadline,
                                    videoId = activeDownloadId,
                                    totalReadAtomic = totalReadAtomic,
                                    lastUiUpdateMs = lastUiUpdateMs
                                )
                            }
                        }
                        jobs.awaitAll()
                    }
                    downloadSuccess = (tempFile.length() == totalBytes && totalReadAtomic.get() == totalBytes)
                } catch (ce: CancellationException) {
                    throw ce
                } catch (_: Exception) {
                    if (pauseRequested.get() || cancelRequested.get() || !currentCoroutineContext().isActive) {
                        throw CancellationException("Download paused or cancelled")
                    }
                    downloadSuccess = false
                }
            }

            // 2. Range başarısız/eksik olursa veya küçük dosyaysa tekil akışla (Range resume destekli) indir
            if (!downloadSuccess) {
                if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                    throw CancellationException("Download paused or cancelled")
                }
                activeSliceCompleted = null
                val hadParallelSlices = (resumeState?.sliceCompleted != null)
                if (hadParallelSlices && tempFile.exists()) {
                    tempFile.delete()
                }

                val canResumeSingle = !hadParallelSlices &&
                    resumeState != null &&
                    tempFile.exists() &&
                    tempFile.length() > 0L

                val fallbackQueryId = resolvedId.ifBlank { videoId }
                val candidates = mutableListOf(activeStream)
                for (attempt in 0..1) {
                    if (downloadSuccess || !isActive || pauseRequested.get() || cancelRequested.get()) break
                    val cand = if (attempt == 0) {
                        candidates[0]
                    } else {
                        if (fallbackQueryId.isBlank()) break
                        runCatching { InnertubeResolver.invalidateCachedStream(fallbackQueryId) }
                        streamResolver(fallbackQueryId, true, true) ?: break
                    }
                    activeStream = cand
                    val candUa = cand.userAgent.ifBlank { InnertubeResolver.UA_IOS }
                    try {
                        val resumeOffset = if (attempt == 0 && canResumeSingle && tempFile.exists()) tempFile.length() else 0L
                        if (resumeOffset > 0L && cand.contentLength > 0L && resumeOffset >= cand.contentLength) {
                            downloadSuccess = true
                            break
                        }
                        if (attempt > 0 && resumeOffset == 0L && tempFile.exists()) {
                            tempFile.delete()
                        }

                        val reqBuilder = Request.Builder()
                            .url(cand.url)
                            .header("User-Agent", candUa)
                            .header("Accept", "*/*")
                        if (resumeOffset > 0L) {
                            reqBuilder.header("Range", "bytes=$resumeOffset-")
                        }

                        executeTrackedCall(reqBuilder.build()) { resp ->
                            if (resp.isSuccessful || resp.code == 206) {
                                val body = resp.body
                                if (body != null) {
                                    val isAppend = (resp.code == 206 && resumeOffset > 0L)
                                    val startOffset = if (isAppend) resumeOffset else 0L
                                    val bodyLen = body.contentLength()
                                    val streamTotal = when {
                                        cand.contentLength > 0L -> cand.contentLength
                                        bodyLen > 0L -> startOffset + bodyLen
                                        else -> -1L
                                    }
                                    var streamRead = startOffset
                                    var lastUiMs = 0L
                                    if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                                        throw CancellationException("Download paused or cancelled")
                                    }
                                    body.byteStream().use { inStream ->
                                        FileOutputStream(tempFile, isAppend).use { outStream ->
                                            val buffer = ByteArray(64 * 1024)
                                            while (isActive && !pauseRequested.get() && !cancelRequested.get()) {
                                                val read = inStream.read(buffer)
                                                if (read == -1) break
                                                outStream.write(buffer, 0, read)
                                                streamRead += read
                                                val now = System.currentTimeMillis()
                                                if (now - lastUiMs > 60 && streamTotal > 0) {
                                                    lastUiMs = now
                                                    val pct = ((streamRead.toDouble() / streamTotal) * 100).toInt().coerceIn(2, 99)
                                                    emitProgress(
                                                        title = title,
                                                        percent = pct,
                                                        isRunning = true,
                                                        headline = activeHeadline,
                                                        videoId = activeDownloadId
                                                    )
                                                }
                                            }
                                            outStream.flush()
                                        }
                                    }
                                    if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                                        throw CancellationException("Download paused or cancelled")
                                    }
                                    val exactMatch = if (streamTotal > 0) {
                                        streamRead >= streamTotal && tempFile.length() >= streamTotal
                                    } else {
                                        streamRead > 64 * 1024 && tempFile.length() > 64 * 1024
                                    }
                                    if (exactMatch) {
                                        downloadSuccess = true
                                    }
                                }
                            }
                        }
                    } catch (ce: CancellationException) {
                        throw ce
                    } catch (_: Exception) {
                        if (pauseRequested.get() || cancelRequested.get() || !currentCoroutineContext().isActive) {
                            throw CancellationException("Download paused or cancelled")
                        }
                        downloadSuccess = false
                    }
                }
            }

            if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                throw CancellationException("Download paused or cancelled")
            }

            if (!downloadSuccess) {
                emitProgress(title, 0, isRunning = false, error = "İndirme tamamlanamadı", headline = activeHeadline, videoId = "")
                return@withContext false
            }

            val safeFileName = "$safeBaseName$idSuffix.${activeStream.fileExt}"
            fileSaver(tempFile, safeFileName, title, artist, activeStream.mimeType)

            val queueEmpty = synchronized(stateLock) { pendingQueue.isEmpty() }
            if (queueEmpty) {
                emitProgress(
                    title = title,
                    percent = 100,
                    isRunning = false,
                    isDone = true,
                    headline = "✓ İNDİRME TAMAMLANDI",
                    videoId = activeDownloadId,
                    explicitStatus = DownloadStatus.IDLE
                )
            } else {
                emitProgress(
                    title = title,
                    percent = 100,
                    isRunning = true,
                    isDone = false,
                    headline = "✓ SIRADAKİ PARÇAYA GEÇİLİYOR",
                    videoId = activeDownloadId,
                    explicitStatus = DownloadStatus.DOWNLOADING
                )
            }
            return@withContext true
        } catch (ce: CancellationException) {
            throw ce
        } catch (e: Exception) {
            if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                throw CancellationException("Download paused or cancelled")
            }
            emitProgress(title, 0, isRunning = false, error = e.localizedMessage, headline = activeHeadline, videoId = "")
            return@withContext false
        } finally {
            val shouldCleanupTemp = if (ownerGen != null) {
                synchronized(stateLock) {
                    val inUseByPause = (pausedState?.tempFile == tempFile)
                    val inUseByActiveWorker = (activeTempFile == tempFile &&
                        status == DownloadStatus.DOWNLOADING &&
                        sessionGen.get() != ownerGen)
                    !inUseByPause && !inUseByActiveWorker && (
                        cancelRequested.get() ||
                            sessionGen.get() == ownerGen ||
                            activeTempFile != tempFile
                        )
                }
            } else {
                true
            }
            if (shouldCleanupTemp) {
                if (tempFile.exists()) runCatching { tempFile.delete() }
                if (activeTempFile == tempFile) {
                    activeTempFile = null
                    activeSliceCompleted = null
                }
            }
        }
    }

    private suspend fun CoroutineScope.downloadSliceWithRetry(
        parallelUrl: String,
        ua: String,
        tempFile: File,
        range: DownloadSpeedHelpers.ByteRange,
        sliceIndex: Int,
        sliceDone: AtomicLongArray,
        totalBytes: Long,
        title: String,
        activeHeadline: String,
        videoId: String,
        totalReadAtomic: AtomicLong,
        lastUiUpdateMs: AtomicLong
    ) {
        val partReadBox = longArrayOf(sliceDone.get(sliceIndex))
        val expectedLen = range.length
        if (partReadBox[0] >= expectedLen) return
        var lastError: Exception? = null

        for (retry in 0..2) {
            if (!isActive || pauseRequested.get() || cancelRequested.get()) {
                throw CancellationException("Slice paused or cancelled")
            }
            if (partReadBox[0] >= expectedLen) break
            val curStart = range.start + partReadBox[0]
            val remainingLen = expectedLen - partReadBox[0]
            val rangedUrl = DownloadSpeedHelpers.buildFastChunkUrl(parallelUrl, curStart, range.end)

            try {
                val chunkReq = Request.Builder()
                    .url(rangedUrl)
                    .header("User-Agent", ua)
                    .header("Accept", "*/*")
                    .build()

                executeTrackedCall(chunkReq) { chunkResp ->
                    val respContentLen = chunkResp.body?.contentLength() ?: -1L
                    val queryWorked = (chunkResp.isSuccessful || chunkResp.code == 206) &&
                        (respContentLen <= 0L || respContentLen == remainingLen)
                    if (!queryWorked) {
                        val fallbackReq = Request.Builder()
                            .url(parallelUrl)
                            .header("User-Agent", ua)
                            .header("Range", "bytes=$curStart-${range.end}")
                            .header("Accept", "*/*")
                            .build()
                        executeTrackedCall(fallbackReq) { fbResp ->
                            if (!fbResp.isSuccessful && fbResp.code != 206) {
                                throw Exception("Parça indirme hatası: HTTP ${fbResp.code}")
                            }
                            if (fbResp.code == 200 && curStart > 0L) {
                                throw Exception("Range desteklenmedi")
                            }
                            val fbBody = fbResp.body ?: throw Exception("Boş parça yanıtı")
                            writeStreamSlice(
                                fbBody.byteStream(), tempFile, curStart, expectedLen, sliceIndex, sliceDone,
                                totalBytes, title, activeHeadline, videoId, totalReadAtomic, lastUiUpdateMs, partReadBox
                            )
                        }
                        return@executeTrackedCall
                    }

                    val cBody = chunkResp.body ?: throw Exception("Boş parça yanıtı")
                    writeStreamSlice(
                        cBody.byteStream(), tempFile, curStart, expectedLen, sliceIndex, sliceDone,
                        totalBytes, title, activeHeadline, videoId, totalReadAtomic, lastUiUpdateMs, partReadBox
                    )
                }
                if (partReadBox[0] == expectedLen) return
            } catch (ce: CancellationException) {
                throw ce
            } catch (e: Exception) {
                if (pauseRequested.get() || cancelRequested.get() || !isActive) {
                    throw CancellationException("Slice paused or cancelled")
                }
                lastError = e
            }
            if (retry < 2) {
                delay(120L * (retry + 1))
            }
        }
        if (partReadBox[0] != expectedLen) {
            throw (lastError ?: IllegalStateException("Eksik parca: ${partReadBox[0]} / $expectedLen"))
        }
    }

    private fun CoroutineScope.writeStreamSlice(
        cStream: java.io.InputStream,
        tempFile: File,
        writeOffset: Long,
        partTargetTotal: Long,
        sliceIndex: Int,
        sliceDone: AtomicLongArray,
        totalBytes: Long,
        title: String,
        activeHeadline: String,
        videoId: String,
        totalReadAtomic: AtomicLong,
        lastUiUpdateMs: AtomicLong,
        partReadBox: LongArray
    ) {
        cStream.use { stream ->
            RandomAccessFile(tempFile, "rw").use { partRaf ->
                partRaf.seek(writeOffset)
                val buffer = ByteArray(64 * 1024)

                while (isActive && !pauseRequested.get() && !cancelRequested.get() && partReadBox[0] < partTargetTotal) {
                    val toRead = minOf(buffer.size.toLong(), partTargetTotal - partReadBox[0]).toInt()
                    val read = stream.read(buffer, 0, toRead)
                    if (read == -1) break
                    partRaf.write(buffer, 0, read)
                    partReadBox[0] += read
                    sliceDone.set(sliceIndex, partReadBox[0])
                    val curTotal = totalReadAtomic.addAndGet(read.toLong())

                    val now = System.currentTimeMillis()
                    val prev = lastUiUpdateMs.get()
                    if (now - prev > 65 && lastUiUpdateMs.compareAndSet(prev, now)) {
                        val pct = ((curTotal.toDouble() / totalBytes) * 100).toInt().coerceIn(2, 99)
                        emitProgress(
                            title = title,
                            percent = pct,
                            isRunning = true,
                            headline = activeHeadline,
                            videoId = videoId
                        )
                    }
                }
            }
        }
    }

    // Uygulama İçi Canlı APK Güncelleyici
    fun startApkUpdateDownload(
        primaryUrl: String,
        fallbackUrl: String,
        versionStr: String,
        onApkReady: (File) -> Unit
    ) {
        synchronized(stateLock) {
            pauseRequested.set(false)
            cancelRequested.set(false)
            sessionGen.incrementAndGet()
            status = DownloadStatus.DOWNLOADING
            downloadJob?.cancel()
            downloadJob = scope.launch {
                val headline = "ΛURNS GÜNCELLENİYOR"
                val title = "Yeni sürüm indiriliyor (v$versionStr)..."
                _currentProgress.value = DownloadProgress(
                    title = title,
                    percent = 2,
                    isRunning = true,
                    headline = headline,
                    status = DownloadStatus.DOWNLOADING
                )

                val apkFile = File(cacheDirProvider().apply { if (!exists()) mkdirs() }, "Aurns-update.apk")
                if (apkFile.exists()) apkFile.delete()

                suspend fun tryDownloadUrl(targetUrl: String): Boolean {
                    return try {
                        var expectedLen = -1L
                        var downloaded = 0L
                        val req = Request.Builder()
                            .url("$targetUrl?t=${System.currentTimeMillis()}")
                            .header("Accept", "*/*")
                            .build()
                        val httpOk = executeTrackedCall(req) { resp ->
                            if (!resp.isSuccessful) return@executeTrackedCall false
                            val body = resp.body ?: return@executeTrackedCall false
                            expectedLen = body.contentLength()
                            var lastPct = 2
                            body.byteStream().use { input ->
                                FileOutputStream(apkFile).use { output ->
                                    val buf = ByteArray(256 * 1024)
                                    while (isActive && !cancelRequested.get()) {
                                        val r = input.read(buf)
                                        if (r == -1) break
                                        output.write(buf, 0, r)
                                        downloaded += r
                                        val pct = if (expectedLen > 0) {
                                            ((downloaded * 99L) / expectedLen).toInt().coerceIn(2, 99)
                                        } else {
                                            ((downloaded * 95L) / 14_500_000L).toInt().coerceIn(2, 95)
                                        }
                                        if (pct > lastPct) {
                                            lastPct = pct
                                            _currentProgress.value = DownloadProgress(
                                                title = title,
                                                percent = pct,
                                                isRunning = true,
                                                headline = headline,
                                                status = DownloadStatus.DOWNLOADING
                                            )
                                        }
                                    }
                                    output.flush()
                                }
                            }
                            isActive && !cancelRequested.get()
                        }
                        val valid = httpOk &&
                            (expectedLen <= 0L || downloaded == expectedLen) &&
                            UpdateHelpers.hasValidApkHeader(apkFile)
                        if (!valid && apkFile.exists()) {
                            apkFile.delete()
                        }
                        valid
                    } catch (ce: CancellationException) {
                        throw ce
                    } catch (_: Exception) {
                        if (apkFile.exists()) apkFile.delete()
                        false
                    }
                }

                try {
                    val ok = tryDownloadUrl(primaryUrl) || tryDownloadUrl(fallbackUrl)
                    if (!isActive || cancelRequested.get()) return@launch

                    if (ok) {
                        status = DownloadStatus.IDLE
                        _currentProgress.value = DownloadProgress(
                            title = "Kurulum ekranı açılıyor...",
                            percent = 100,
                            isRunning = false,
                            isDone = true,
                            headline = "✓ GÜNCELLEME İNDİRİLDİ",
                            status = DownloadStatus.IDLE
                        )
                        withContext(mainDispatcher) {
                            onApkReady(apkFile)
                        }
                    } else {
                        status = DownloadStatus.IDLE
                        _currentProgress.value = DownloadProgress(
                            title = "Güncelleme indirilemedi",
                            percent = 0,
                            isRunning = false,
                            error = "Bağlantı hatası",
                            headline = headline,
                            status = DownloadStatus.IDLE
                        )
                        withContext(mainDispatcher) {
                            toastNotifier("Güncelleme dosyası indirilemedi. İnternet bağlantınızı kontrol edin.")
                        }
                    }
                } finally {
                    if (status == DownloadStatus.DOWNLOADING && !isActive) {
                        status = DownloadStatus.IDLE
                    }
                }
            }
        }
    }

    companion object {
        private fun saveTrackToAndroidMediaStore(
            context: Context,
            tempFile: File,
            safeFileName: String,
            title: String,
            artist: String,
            mimeType: String
        ): Boolean {
            var savedToMediaStore = false
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                try {
                    val resolver = context.contentResolver
                    try {
                        val selection = "${MediaStore.Audio.Media.DISPLAY_NAME} = ?"
                        resolver.delete(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, selection, arrayOf(safeFileName))
                    } catch (_: Exception) {}

                    val contentValues = ContentValues().apply {
                        put(MediaStore.Audio.Media.DISPLAY_NAME, safeFileName)
                        put(MediaStore.Audio.Media.TITLE, title)
                        put(MediaStore.Audio.Media.ARTIST, artist)
                        put(MediaStore.Audio.Media.MIME_TYPE, mimeType)
                        put(MediaStore.Audio.Media.IS_MUSIC, 1)
                        put(MediaStore.Audio.Media.RELATIVE_PATH, "Music/Aurns")
                        put(MediaStore.Audio.Media.IS_PENDING, 1)
                    }

                    val mediaUri = resolver.insert(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, contentValues)
                    if (mediaUri != null) {
                        resolver.openOutputStream(mediaUri)?.use { destOut ->
                            tempFile.inputStream().use { srcIn ->
                                srcIn.copyTo(destOut, 256 * 1024)
                            }
                        }
                        contentValues.clear()
                        contentValues.put(MediaStore.Audio.Media.IS_PENDING, 0)
                        resolver.update(mediaUri, contentValues, null, null)
                        savedToMediaStore = true
                    }
                } catch (_: Exception) {}
            } else {
                try {
                    val musicDir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC)
                    val aurnsDir = File(musicDir, "Aurns").apply { mkdirs() }
                    val targetFile = File(aurnsDir, safeFileName)
                    tempFile.copyTo(targetFile, overwrite = true, bufferSize = 256 * 1024)
                    MediaScannerConnection.scanFile(
                        context,
                        arrayOf(targetFile.absolutePath),
                        arrayOf(mimeType),
                        null
                    )
                    savedToMediaStore = true
                } catch (_: Exception) {}
            }

            if (!savedToMediaStore) {
                try {
                    val fallbackDir = context.getExternalFilesDir(Environment.DIRECTORY_MUSIC) ?: context.filesDir
                    val aurnsFallback = File(fallbackDir, "Aurns").apply { mkdirs() }
                    val destFile = File(aurnsFallback, safeFileName)
                    tempFile.copyTo(destFile, overwrite = true, bufferSize = 256 * 1024)
                    MediaScannerConnection.scanFile(context, arrayOf(destFile.absolutePath), arrayOf(mimeType), null)
                    savedToMediaStore = true
                } catch (_: Exception) {}
            }
            return savedToMediaStore
        }
    }
}
