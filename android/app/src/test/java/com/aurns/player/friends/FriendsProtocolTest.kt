package com.aurns.player.friends

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class FriendsProtocolTest {

    @Test
    fun tagToTopicKey_foldsTurkishCharactersIdenticallyToWindows() {
        assertEquals("selim_1234", FriendsProtocol.tagToTopicKey("Şelim#1234"))
        assertEquals("cigdem_ozgur_0077", FriendsProtocol.tagToTopicKey("ÇİĞDEM ÖZGÜR#0077"))
        assertEquals("ali-veli_9999", FriendsProtocol.tagToTopicKey("Ali-Veli#9999"))
        assertEquals("", FriendsProtocol.tagToTopicKey("   "))
    }

    @Test
    fun extractTagId_parsesNumericSuffixSafely() {
        assertEquals("4829", FriendsProtocol.extractTagId("Selim#4829"))
        assertEquals("123456", FriendsProtocol.extractTagId("Kullanıcı#123456"))
        assertEquals("777", FriendsProtocol.extractTagId("#777"))
        assertEquals("", FriendsProtocol.extractTagId("Isimsiz"))
    }

    @Test
    fun sameUserTag_matchesRenamedUserWithSameNumericId() {
        assertTrue(FriendsProtocol.sameUserTag("Selim#4829", "YeniSelim#4829"))
        assertFalse(FriendsProtocol.sameUserTag("Selim#4829", "Selim#4830"))
        assertTrue(FriendsProtocol.sameUserTag("SadeAd", "sadead"))
        assertFalse(FriendsProtocol.sameUserTag("", "Selim#4829"))
    }

    @Test
    fun sanitizeFieldAndTopic_neutralizesDelimitersAndWildcardsCorrectly() {
        assertEquals("A-B-C-D", FriendsProtocol.sanitizeField("A|B\rC\nD"))
        assertEquals("seloplayer/id/1234/_", FriendsProtocol.sanitizeTopic("seloplayer/id/1234/#"))
        assertEquals("seloplayer/room/+/msg", FriendsProtocol.sanitizeTopic("seloplayer/room/+/msg"))
        assertEquals("seloplayer/u/a_b", FriendsProtocol.sanitizeTopic("seloplayer/u/a+b"))
    }

    @Test
    fun jamRoomState_tracksHostRoleParticipationAndHeadline() {
        val hostRoom = JamRoomState(
            isActive = true,
            isHost = true,
            jamId = "jam_selim_12",
            members = listOf(JamMember("Arkadas#9001", "Arka"))
        )
        assertTrue(hostRoom.isHost)
        assertEquals(2, hostRoom.totalParticipantCount)
        assertTrue(hostRoom.isFriendInRoom("DegismisAd#9001"))
        assertFalse(hostRoom.isFriendInRoom("Baskasi#1111"))
        assertTrue(hostRoom.formatHeadline().contains("2 Kişi"))

        val guestRoom = JamRoomState(
            isActive = true,
            isHost = false,
            jamId = "jam_host_99",
            members = listOf(JamMember("Host#1001", "Host"))
        )
        assertFalse(guestRoom.isHost)
    }

    @Test
    fun mqttEncodeAndDecode_handlesMultiByteRemainingLengthAndRetainFlag() {
        assertArrayEquals(byteArrayOf(0x00), FriendsProtocol.encodeRemainingLength(0))
        assertArrayEquals(byteArrayOf(0x7F), FriendsProtocol.encodeRemainingLength(127))
        assertArrayEquals(byteArrayOf(0x80.toByte(), 0x01), FriendsProtocol.encodeRemainingLength(128))

        val conn = FriendsProtocol.encodeMqttConnect("aurns_pc_1234")
        assertEquals(0x10.toByte(), conn[0])

        val sub = FriendsProtocol.encodeMqttSubscribe(42, "seloplayer/id/4829")
        assertNotNull(sub)
        assertEquals(0x82.toByte(), sub!![0])
        assertNull(FriendsProtocol.encodeMqttSubscribe(1, "   "))

        val longTitle = "Şarkı ".repeat(40)
        val payload = FriendsProtocol.buildJamStatePayload("Selim#4829", "jam_1", longTitle, "dQw4w9WgXcQ", true, 54321L)
        assertFalse(payload.contains("\n"))
        val pubPacket = FriendsProtocol.encodeMqttPublish("seloplayer/room/jam_1", payload, retain = true)!!
        assertEquals(0x31.toByte(), pubPacket[0])

        val decoded = FriendsProtocol.decodeMqttPublishPacket(pubPacket)
        assertEquals(Pair("seloplayer/room/jam_1", payload), decoded)
    }

    @Test
    fun roomCodeGenerationAndNormalization_matchWindowsProtocolExactly() {
        repeat(20) {
            val code = FriendsProtocol.generateRoomCode()
            assertEquals(6, code.length)
            assertFalse(code.contains('0') || code.contains('O') || code.contains('1') || code.contains('I'))
            val norm = FriendsProtocol.normalizeRoomCode(code)
            assertEquals(6, norm.length)
            assertEquals(code, FriendsProtocol.formatRoomDisplayCode(norm))
        }

        assertEquals("k7m9p2", FriendsProtocol.normalizeRoomCode("  K7M 9P2 "))
        assertEquals("sarki_odasi-1", FriendsProtocol.normalizeRoomCode("Şarkı_Odası-1"))
        assertEquals("cgiosu", FriendsProtocol.normalizeRoomCode("ÇĞİÖŞÜ"))
        assertEquals("", FriendsProtocol.normalizeRoomCode("A"))
        assertEquals("", FriendsProtocol.normalizeRoomCode("  #  "))
        assertEquals("ODA-77", FriendsProtocol.formatRoomDisplayCode("oda-77"))

        val codedRoom = JamRoomState(isActive = true, isHost = true, jamId = "k7m9p2")
        assertEquals("K7M9P2", codedRoom.roomDisplayCode)
        assertTrue(codedRoom.formatHeadline().contains("[K7M9P2]"))
    }

    @Test
    fun deviceSyncCodec_roundTripsPcAndAndroidPayloadAndSanitizesDelimiters() {
        assertEquals("ABCD1234", FriendsProtocol.normalizeDeviceSyncCode(" abcd-1234 "))
        assertNull(FriendsProtocol.normalizeDeviceSyncCode("AB12"))
        assertEquals("A B C D", FriendsProtocol.sanitizeSyncField("A|B~C;D\n", 32))

        val genCode = FriendsProtocol.generateDeviceSyncCode()
        assertEquals(8, genCode.length)
        assertEquals(genCode, FriendsProtocol.normalizeDeviceSyncCode(genCode))

        val entries = listOf(
            FriendsProtocol.DeviceSyncWireEntry(1700000100L, "dQw4w9WgXcQ", "Rick|Astley~Never;Gonna"),
            FriendsProtocol.DeviceSyncWireEntry(1700000200L, "abc123XYZ09", "Yalın - Halbuki")
        )
        val payload = FriendsProtocol.encodeDeviceSyncPayload("pc_1234", "PC", "Selim|PC", entries)
        assertTrue(payload.startsWith("DSYNC1|pc_1234|PC|Selim PC|2|"))

        val topic = FriendsProtocol.deviceSyncPublishTopic("ABCD1234", "pc_1234")
        val parsed = FriendsProtocol.parseDeviceSyncMessage("ABCD1234", topic, payload)
        assertNotNull(parsed)
        assertEquals("pc_1234", parsed!!.senderDevId)
        assertEquals("PC (Selim PC)", parsed.partnerLabel)
        assertEquals(2, parsed.entries.size)
        assertEquals("dQw4w9WgXcQ", parsed.entries[0].ytId)
        assertEquals("Rick Astley Never Gonna", parsed.entries[0].title)
        assertEquals("abc123XYZ09", parsed.entries[1].ytId)

        // Yanlış eşleme kodu veya bozuk yük reddedilmeli
        assertNull(FriendsProtocol.parseDeviceSyncMessage("ZZZZ9999", topic, payload))
        assertNull(FriendsProtocol.parseDeviceSyncMessage("ABCD1234", topic, "BROKEN|payload"))
    }

    @Test
    fun deviceSyncFullChunks_roundTripsAndHandlesMissingVideoIds() {
        val items = listOf(
            FriendsProtocol.DeviceSyncFullItem("dQw4w9WgXcQ", "Rick Astley - Never Gonna"),
            FriendsProtocol.DeviceSyncFullItem("", "Sezen Aksu - Gulumse"),
            FriendsProtocol.DeviceSyncFullItem("abc123XYZ09", "Yalın - Halbuki")
        )
        val chunks = FriendsProtocol.encodeDeviceSyncFullChunks("mob_77", "MOB", "SelimTel", items)
        assertEquals(1, chunks.size)
        assertTrue(chunks[0].startsWith("DFULL1|mob_77|MOB|SelimTel|0|1|"))

        val topic = FriendsProtocol.deviceSyncFullChunkTopic("K7M9X2P4", "mob_77", 0)
        val parsed = FriendsProtocol.parseDeviceSyncFullMessage("K7M9X2P4", topic, chunks[0])
        assertNotNull(parsed)
        assertEquals("Telefon (SelimTel)", parsed!!.partnerLabel)
        assertEquals(3, parsed.items.size)
        assertEquals("dQw4w9WgXcQ", parsed.items[0].ytId)
        assertEquals("", parsed.items[1].ytId)
        assertEquals("Sezen Aksu - Gulumse", parsed.items[1].title)
        assertEquals("abc123XYZ09", parsed.items[2].ytId)

        assertNull(FriendsProtocol.parseDeviceSyncFullMessage("OTHER999", topic, chunks[0]))
    }
}
