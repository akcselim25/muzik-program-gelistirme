package com.aurns.player.downloader

import kotlinx.coroutines.Dispatchers
import okhttp3.OkHttpClient
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.BufferedInputStream
import java.io.File
import java.net.InetAddress
import java.net.ServerSocket
import java.net.Socket
import java.util.Collections
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.CountDownLatch
import java.util.concurrent.TimeUnit
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicInteger
import java.util.concurrent.atomic.AtomicReference

class AudioDownloadManagerTest {

    @get:Rule
    val tempFolder = TemporaryFolder()

    private class LoopbackRangeServer(
        private val payloadsByPath: Map<String, ByteArray>,
        private val throttlePath: String? = null,
        private val stallAfterBytes: Int = -1
    ) : AutoCloseable {
        val serverSocket = ServerSocket(0, 50, InetAddress.getByName("127.0.0.1"))
        val port: Int get() = serverSocket.localPort
        val activeConnections = AtomicInteger(0)
        val receivedRangeHeaders = Collections.synchronizedList(ArrayList<String>())
        val receivedUrls = Collections.synchronizedList(ArrayList<String>())
        val stalledLatch = CountDownLatch(1)
        val stallEnabled = AtomicBoolean(stallAfterBytes > 0)
        private val running = AtomicBoolean(true)
        private val openSockets = Collections.synchronizedSet(HashSet<Socket>())

        private val acceptThread = Thread {
            while (running.get()) {
                try {
                    val client = serverSocket.accept()
                    openSockets.add(client)
                    Thread { handleClient(client) }.apply { isDaemon = true }.start()
                } catch (_: Exception) {
                    if (!running.get()) break
                }
            }
        }.apply {
            isDaemon = true
            start()
        }

        fun baseUrl(path: String): String = "http://127.0.0.1:$port$path"

        private fun handleClient(socket: Socket) {
            activeConnections.incrementAndGet()
            try {
                socket.soTimeout = 5000
                val input = BufferedInputStream(socket.getInputStream())
                val headerBytes = ArrayList<Byte>(512)
                var prev3 = 0; var prev2 = 0; var prev1 = 0
                while (true) {
                    val b = input.read()
                    if (b == -1) return
                    headerBytes.add(b.toByte())
                    if (prev3 == '\r'.code && prev2 == '\n'.code && prev1 == '\r'.code && b == '\n'.code) break
                    prev3 = prev2; prev2 = prev1; prev1 = b
                }
                val headerText = String(headerBytes.toByteArray(), Charsets.ISO_8859_1)
                val lines = headerText.split("\r\n")
                val reqLine = lines.firstOrNull().orEmpty()
                val rawTarget = reqLine.split(' ').getOrNull(1).orEmpty()
                receivedUrls.add(rawTarget)
                val path = rawTarget.substringBefore('?')
                val query = rawTarget.substringAfter('?', "")

                val payload = payloadsByPath[path]
                val out = socket.getOutputStream()
                if (payload == null) {
                    out.write("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n".toByteArray())
                    out.flush()
                    return
                }

                var rangeStart = 0
                var rangeEnd = payload.size - 1
                var isPartial = false

                // ?range=start-end kontrolü
                val queryRange = query.split('&')
                    .firstOrNull { it.startsWith("range=") }
                    ?.removePrefix("range=")
                if (!queryRange.isNullOrBlank()) {
                    val parts = queryRange.split('-')
                    val s = parts.getOrNull(0)?.toIntOrNull()
                    val e = parts.getOrNull(1)?.toIntOrNull()
                    if (s != null && e != null && s >= 0 && e >= s && e < payload.size) {
                        rangeStart = s
                        rangeEnd = e
                        isPartial = true
                    }
                }

                // HTTP Range: bytes=start-end kontrolü
                val rangeHeader = lines.drop(1)
                    .firstOrNull { it.startsWith("Range:", ignoreCase = true) }
                    ?.substringAfter(':')
                    ?.trim()
                if (!rangeHeader.isNullOrBlank()) {
                    receivedRangeHeaders.add(rangeHeader)
                    if (rangeHeader.startsWith("bytes=", ignoreCase = true)) {
                        val spec = rangeHeader.substring(6).trim()
                        val parts = spec.split('-', limit = 2)
                        val s = parts.getOrNull(0)?.toIntOrNull() ?: 0
                        val e = parts.getOrNull(1)?.takeIf { it.isNotBlank() }?.toIntOrNull() ?: (payload.size - 1)
                        if (s in 0 until payload.size && e >= s) {
                            rangeStart = s
                            rangeEnd = minOf(e, payload.size - 1)
                            isPartial = true
                        }
                    }
                }

                val sliceLen = (rangeEnd - rangeStart) + 1
                val statusLine = if (isPartial) "HTTP/1.1 206 Partial Content" else "HTTP/1.1 200 OK"
                val hdr = buildString {
                    append(statusLine).append("\r\n")
                    append("Content-Length: ").append(sliceLen).append("\r\n")
                    if (isPartial) {
                        append("Content-Range: bytes ").append(rangeStart).append('-').append(rangeEnd)
                            .append('/').append(payload.size).append("\r\n")
                    }
                    append("Connection: close\r\n\r\n")
                }
                out.write(hdr.toByteArray(Charsets.ISO_8859_1))
                out.flush()

                val shouldStallThisRequest = (throttlePath == null || throttlePath == path) &&
                    stallEnabled.compareAndSet(true, false) &&
                    stallAfterBytes in 1 until sliceLen

                if (shouldStallThisRequest) {
                    out.write(payload, rangeStart, stallAfterBytes)
                    out.flush()
                    stalledLatch.countDown()
                    // İstemci duraklatma/iptalle soketi kesene kadar bekle (kilitli akış simülasyonu)
                    var remaining = sliceLen - stallAfterBytes
                    var pos = rangeStart + stallAfterBytes
                    while (running.get() && remaining > 0) {
                        Thread.sleep(250)
                        val step = minOf(512, remaining)
                        out.write(payload, pos, step)
                        out.flush()
                        pos += step
                        remaining -= step
                    }
                } else {
                    var pos = rangeStart
                    var remaining = sliceLen
                    while (running.get() && remaining > 0) {
                        val chunk = minOf(8192, remaining)
                        out.write(payload, pos, chunk)
                        pos += chunk
                        remaining -= chunk
                    }
                    out.flush()
                }
            } catch (_: Exception) {
            } finally {
                openSockets.remove(socket)
                runCatching { socket.close() }
                activeConnections.decrementAndGet()
            }
        }

        override fun close() {
            running.set(false)
            runCatching { serverSocket.close() }
            synchronized(openSockets) {
                openSockets.forEach { runCatching { it.close() } }
                openSockets.clear()
            }
            acceptThread.interrupt()
        }
    }

    private fun deterministicBytes(size: Int, seed: Int): ByteArray {
        return ByteArray(size) { i -> ((i * 31 + seed) and 0xFF).toByte() }
    }

    private fun waitUntil(timeoutMs: Long = 5000L, condition: () -> Boolean): Boolean {
        val deadline = System.currentTimeMillis() + timeoutMs
        while (System.currentTimeMillis() < deadline) {
            if (condition()) return true
            Thread.sleep(15)
        }
        return condition()
    }

    @Test
    fun downloadProgressDefaults_preserveBackwardCompatibility() {
        val legacyIdle = DownloadProgress("Parça", 0, isRunning = false)
        assertFalse(legacyIdle.isPaused)
        assertEquals(DownloadStatus.IDLE, legacyIdle.status)

        val legacyRunning = DownloadProgress("Parça", 45, isRunning = true)
        assertFalse(legacyRunning.isPaused)
        assertEquals(DownloadStatus.DOWNLOADING, legacyRunning.status)

        val paused = DownloadProgress("Parça", 45, isRunning = false, isPaused = true)
        assertTrue(paused.isPaused)
        assertEquals(DownloadStatus.PAUSED, paused.status)
    }

    @Test
    fun pauseAndResumeSingleStream_cutsNetworkImmediatelyAndResumesWithHttpRange() {
        val payload = deterministicBytes(size = 48 * 1024, seed = 7) // <= 64KB tekil akış + Range
        val savedFiles = ConcurrentHashMap<String, ByteArray>()
        val cacheDir = File(tempFolder.root, "cache_single").apply { mkdirs() }
        val finishedIds = Collections.synchronizedList(ArrayList<String>())
        val finishedLatch = CountDownLatch(1)

        LoopbackRangeServer(
            payloadsByPath = mapOf("/track1.m4a" to payload),
            throttlePath = "/track1.m4a",
            stallAfterBytes = 16 * 1024
        ).use { server ->
            val manager = AudioDownloadManager(
                context = null,
                cacheDirProvider = { cacheDir },
                streamResolver = { id, _, _ ->
                    StreamInfo(
                        url = server.baseUrl("/track1.m4a"),
                        mimeType = "audio/mp4",
                        fileExt = "m4a",
                        bitrate = 128000,
                        contentLength = payload.size.toLong(),
                        userAgent = "AurnsTest/1.0"
                    )
                },
                searchResolver = { null },
                prefetcher = {},
                fileSaver = { tmp, safeName, _, _, _ ->
                    savedFiles[safeName] = tmp.readBytes()
                    true
                },
                httpClient = OkHttpClient.Builder()
                    .connectTimeout(3, TimeUnit.SECONDS)
                    .readTimeout(3, TimeUnit.SECONDS)
                    .build(),
                mainDispatcher = Dispatchers.Unconfined,
                ioDispatcher = Dispatchers.IO
            )
            manager.onDownloadFinishedListener = { id ->
                finishedIds.add(id)
                finishedLatch.countDown()
            }

            manager.startDownload("vid12345678", "Sanatçı - Parça 1", "Sanatçı")
            assertTrue("Sunucu ilk 16KB veriyi göndermeli", server.stalledLatch.await(4, TimeUnit.SECONDS))
            assertTrue(waitUntil { (cacheDir.listFiles()?.firstOrNull()?.length() ?: 0L) >= 8 * 1024L })

            manager.pauseDownloads()
            val pausedProgress = manager.currentProgress.value
            assertEquals(DownloadStatus.PAUSED, pausedProgress.status)
            assertTrue(pausedProgress.isPaused)
            assertFalse(pausedProgress.isRunning)

            // Duraklatınca aktif TCP/HTTP bağlantısı kapanmalı ve .tmp korunmalı
            assertTrue("Aktif bağlantılar sıfırlanmalı", waitUntil { server.activeConnections.get() == 0 })
            val tmpFilesWhilePaused = cacheDir.listFiles()?.filter { it.name.endsWith(".tmp") }.orEmpty()
            assertEquals(1, tmpFilesWhilePaused.size)
            val pausedByteCount = tmpFilesWhilePaused.first().length()
            assertTrue(pausedByteCount in 1L until payload.size.toLong())

            // Devam et -> kaldığı byte'tan Range header'ı ile devam edip byte-for-byte tamamlanmalı
            manager.resumeDownloads()
            assertTrue("İndirme resume sonrası bitmeli", finishedLatch.await(6, TimeUnit.SECONDS))
            assertEquals(listOf("vid12345678"), finishedIds)
            assertEquals(DownloadStatus.IDLE, manager.currentProgress.value.status)
            assertTrue(manager.currentProgress.value.isDone)
            assertTrue(
                "Resume sırasında Range: bytes=$pausedByteCount- başlığı gönderilmeli",
                server.receivedRangeHeaders.any { it.startsWith("bytes=$pausedByteCount-") }
            )
            assertEquals(1, savedFiles.size)
            assertArrayEquals(payload, savedFiles.values.first())
        }
    }

    @Test
    fun pauseAndResumeMultiChannelAndQueue_preservesQueueOrderAndByteIntegrity() {
        val payload1 = deterministicBytes(size = 200 * 1024, seed = 11) // > 64KB -> 2 kanallı paralel indirme
        val payload2 = deterministicBytes(size = 32 * 1024, seed = 23)
        val payload3 = deterministicBytes(size = 24 * 1024, seed = 37)
        val savedFiles = ConcurrentHashMap<String, ByteArray>()
        val cacheDir = File(tempFolder.root, "cache_multi").apply { mkdirs() }
        val finishedIds = Collections.synchronizedList(ArrayList<String>())
        val allDoneLatch = CountDownLatch(3)

        LoopbackRangeServer(
            payloadsByPath = mapOf(
                "/p1.m4a" to payload1,
                "/p2.m4a" to payload2,
                "/p3.m4a" to payload3
            ),
            throttlePath = "/p1.m4a",
            stallAfterBytes = 12 * 1024
        ).use { server ->
            val manager = AudioDownloadManager(
                context = null,
                cacheDirProvider = { cacheDir },
                streamResolver = { id, _, _ ->
                    val (path, len) = when (id) {
                        "vidAAAAAAAA" -> "/p1.m4a" to payload1.size.toLong()
                        "vidBBBBBBBB" -> "/p2.m4a" to payload2.size.toLong()
                        else -> "/p3.m4a" to payload3.size.toLong()
                    }
                    StreamInfo(
                        url = server.baseUrl(path),
                        mimeType = "audio/mp4",
                        fileExt = "m4a",
                        bitrate = 128000,
                        contentLength = len,
                        userAgent = "AurnsTest/1.0"
                    )
                },
                searchResolver = { null },
                prefetcher = {},
                fileSaver = { tmp, safeName, _, _, _ ->
                    savedFiles[safeName] = tmp.readBytes()
                    true
                },
                httpClient = OkHttpClient.Builder()
                    .connectTimeout(3, TimeUnit.SECONDS)
                    .readTimeout(3, TimeUnit.SECONDS)
                    .build(),
                mainDispatcher = Dispatchers.Unconfined,
                ioDispatcher = Dispatchers.IO
            )
            manager.onDownloadFinishedListener = { id ->
                finishedIds.add(id)
                allDoneLatch.countDown()
            }

            manager.startDownload("vidAAAAAAAA", "Birinci", "A")
            manager.startDownload("vidBBBBBBBB", "İkinci", "B")
            // Duplicate videoId kuyruğa eklenmemeli
            manager.startDownload("vidBBBBBBBB", "İkinci", "B")

            assertTrue(server.stalledLatch.await(4, TimeUnit.SECONDS))
            manager.pauseDownloads()
            assertEquals(DownloadStatus.PAUSED, manager.currentProgress.value.status)
            assertEquals(setOf("vidBBBBBBBB"), manager.currentProgress.value.queuedVideoIds)
            assertEquals(1, manager.currentProgress.value.queueCount)
            assertTrue(waitUntil { server.activeConnections.get() == 0 })

            // PAUSED durumundayken yeni şarkı eklenirse duraklatılmış durumu bozmadan kuyruğa alınmalı
            manager.startDownload("vidCCCCCCCC", "Üçüncü", "C")
            // Duraklatılmış aktif parça tekrar eklenememeli
            manager.startDownload("vidAAAAAAAA", "Birinci", "A")
            assertEquals(DownloadStatus.PAUSED, manager.currentProgress.value.status)
            assertEquals(setOf("vidBBBBBBBB", "vidCCCCCCCC"), manager.currentProgress.value.queuedVideoIds)
            assertEquals(2, manager.currentProgress.value.queueCount)

            // PAUSED banner clearFinishedBanner ile temizlenmemeli
            manager.clearFinishedBanner()
            assertTrue(manager.currentProgress.value.isPaused)

            manager.resumeDownloads()
            assertTrue("Tüm kuyruk parçaları tamamlanmalı", allDoneLatch.await(8, TimeUnit.SECONDS))
            assertEquals(listOf("vidAAAAAAAA", "vidBBBBBBBB", "vidCCCCCCCC"), finishedIds)
            assertArrayEquals(payload1, savedFiles["Birinci [vidAAAAAAAA].m4a"])
            assertArrayEquals(payload2, savedFiles["İkinci [vidBBBBBBBB].m4a"])
            assertArrayEquals(payload3, savedFiles["Üçüncü [vidCCCCCCCC].m4a"])

            // Tamamlandı banner'ı clearFinishedBanner ile temizlenebilmeli
            assertTrue(manager.currentProgress.value.isDone)
            manager.clearFinishedBanner()
            assertFalse(manager.currentProgress.value.isDone)
            assertEquals(DownloadStatus.IDLE, manager.currentProgress.value.status)
        }
    }

    @Test
    fun cancelAllDownloads_clearsQueueTempFilesAndInvokesPlaylistCancel() {
        val payload = deterministicBytes(size = 48 * 1024, seed = 55)
        val cacheDir = File(tempFolder.root, "cache_cancel").apply { mkdirs() }
        val playlistCancelledCount = AtomicInteger(0)

        LoopbackRangeServer(
            payloadsByPath = mapOf("/cancel.m4a" to payload),
            throttlePath = "/cancel.m4a",
            stallAfterBytes = 10 * 1024
        ).use { server ->
            val manager = AudioDownloadManager(
                context = null,
                cacheDirProvider = { cacheDir },
                streamResolver = { _, _, _ ->
                    StreamInfo(
                        url = server.baseUrl("/cancel.m4a"),
                        mimeType = "audio/mp4",
                        fileExt = "m4a",
                        bitrate = 128000,
                        contentLength = payload.size.toLong(),
                        userAgent = "AurnsTest/1.0"
                    )
                },
                searchResolver = { null },
                prefetcher = {},
                fileSaver = { _, _, _, _, _ -> true },
                httpClient = OkHttpClient.Builder().build(),
                mainDispatcher = Dispatchers.Unconfined,
                ioDispatcher = Dispatchers.IO
            )
            manager.onCancelPlaylistQueue = { playlistCancelledCount.incrementAndGet() }

            manager.startDownload("vidCANCEL01", "İptal Parça 1", "A")
            manager.startDownload("vidCANCEL02", "İptal Parça 2", "B")
            assertTrue(server.stalledLatch.await(4, TimeUnit.SECONDS))

            manager.pauseDownloads()
            assertEquals(DownloadStatus.PAUSED, manager.currentProgress.value.status)
            assertTrue(cacheDir.listFiles()?.any { it.name.endsWith(".tmp") } == true)

            manager.cancelAllDownloads()
            val afterCancel = manager.currentProgress.value
            assertEquals(DownloadStatus.IDLE, afterCancel.status)
            assertFalse(afterCancel.isRunning)
            assertFalse(afterCancel.isPaused)
            assertEquals(0, afterCancel.queueCount)
            assertTrue(afterCancel.queuedVideoIds.isEmpty())
            assertEquals(1, playlistCancelledCount.get())
            assertTrue(waitUntil { cacheDir.listFiles()?.none { it.name.endsWith(".tmp") } ?: true })
            assertTrue(waitUntil { server.activeConnections.get() == 0 })
        }
    }
}
