package com.aurns.player

import com.aurns.player.downloader.DownloadSpeedHelpers
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Test

class DownloadSpeedHelpersTest {

    private fun assertContiguousCoverage(totalBytes: Long, maxChannels: Int, expectedParts: Int) {
        val ranges = DownloadSpeedHelpers.computeByteRanges(totalBytes, maxChannels)
        assertEquals(expectedParts, ranges.size)
        var cursor = 0L
        var sum = 0L
        for (r in ranges) {
            assertEquals(cursor, r.start)
            assertTrue(r.end >= r.start)
            sum += r.length
            cursor = r.end + 1L
        }
        assertEquals(totalBytes, cursor)
        assertEquals(totalBytes, sum)
    }

    @Test
    fun computeByteRanges_selectsOptimalChannelsAndContiguousBoundaries() {
        assertTrue(DownloadSpeedHelpers.computeByteRanges(0L).isEmpty())
        assertTrue(DownloadSpeedHelpers.computeByteRanges(-10L).isEmpty())

        assertContiguousCoverage(50_000L, 8, 1)
        assertContiguousCoverage(150_000L, 8, 2)
        assertContiguousCoverage(500_000L, 8, 6)
        assertContiguousCoverage(4_812_345L, 8, 8)
        assertContiguousCoverage(4_812_345L, 4, 4)
    }

    @Test
    fun buildFastChunkUrl_appendsOrPreservesRangeSafely() {
        assertEquals(
            "https://rr1.googlevideo.com/videoplayback?range=0-999",
            DownloadSpeedHelpers.buildFastChunkUrl("https://rr1.googlevideo.com/videoplayback", 0L, 999L)
        )
        assertEquals(
            "https://rr1.googlevideo.com/videoplayback?itag=140&range=500-1499",
            DownloadSpeedHelpers.buildFastChunkUrl("https://rr1.googlevideo.com/videoplayback?itag=140", 500L, 1499L)
        )
        assertEquals(
            "https://rr1.googlevideo.com/videoplayback?range=10-20",
            DownloadSpeedHelpers.buildFastChunkUrl("https://rr1.googlevideo.com/videoplayback?range=10-20", 0L, 99L)
        )
    }
}
