package com.aurns.player.downloader

/**
 * Windows (src/dl_speed.c) ve Android (AudioDownloadManager.kt) arasinda
 * birebir uyumlu, saf JVM test edilebilir indirme hizi yardimcilari.
 */
object DownloadSpeedHelpers {

    data class ByteRange(val start: Long, val end: Long) {
        val length: Long get() = (end - start) + 1L
    }

    fun computeByteRanges(totalBytes: Long, maxChannels: Int = 8): List<ByteRange> {
        if (totalBytes <= 0L) return emptyList()

        val targetChannels = when {
            totalBytes > 1_200_000L -> 8
            totalBytes > 250_000L -> 6
            totalBytes > 65_536L -> 2
            else -> 1
        }
        val channels = targetChannels
            .coerceAtMost(maxChannels.coerceAtLeast(1))
            .coerceAtMost(totalBytes.toInt().coerceAtLeast(1))

        val chunk = totalBytes / channels
        val out = ArrayList<ByteRange>(channels)
        for (i in 0 until channels) {
            val start = i * chunk
            val end = if (i == channels - 1) totalBytes - 1L else ((i + 1) * chunk) - 1L
            out.add(ByteRange(start, end))
        }
        return out
    }

    fun buildFastChunkUrl(baseUrl: String, start: Long, end: Long): String {
        if (baseUrl.isBlank() || start < 0L || end < start) return baseUrl
        if (baseUrl.contains("&range=") || baseUrl.contains("?range=")) {
            return baseUrl
        }
        val sep = if (baseUrl.contains('?')) '&' else '?'
        return "${baseUrl}${sep}range=$start-$end"
    }
}
