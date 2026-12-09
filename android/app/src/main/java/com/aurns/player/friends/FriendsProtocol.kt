package com.aurns.player.friends

import kotlin.random.Random

object FriendsProtocol {

    const val ROOM_CODE_ALPHABET = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789"

    fun generateRoomCode(length: Int = 6, random: Random = Random.Default): String {
        val sb = StringBuilder(length)
        repeat(length) {
            sb.append(ROOM_CODE_ALPHABET[random.nextInt(ROOM_CODE_ALPHABET.length)])
        }
        return sb.toString()
    }

    // Windows src/jam.c Jam_NormalizeRoomCode ile %100 birebir: ayni kod/isim ayni MQTT odasini acar!
    fun normalizeRoomCode(rawInput: String): String {
        if (rawInput.isBlank()) return ""
        val sb = StringBuilder(32)
        for (ch in rawInput) {
            if (sb.length >= 32) break
            val mapped: Char = when (ch) {
                in 'a'..'z' -> ch
                in 'A'..'Z' -> (ch.code - 'A'.code + 'a'.code).toChar()
                in '0'..'9', '-', '_' -> ch
                'ç', 'Ç' -> 'c'
                'ğ', 'Ğ' -> 'g'
                'ı', 'İ' -> 'i'
                'ö', 'Ö' -> 'o'
                'ş', 'Ş' -> 's'
                'ü', 'Ü' -> 'u'
                else -> continue
            }
            sb.append(mapped)
        }
        return if (sb.length < 2) "" else sb.toString()
    }

    fun formatRoomDisplayCode(jamId: String): String {
        if (jamId.isBlank()) return ""
        val sb = StringBuilder(jamId.length)
        for (ch in jamId) {
            if (ch in 'a'..'z') {
                sb.append((ch.code - 'a'.code + 'A'.code).toChar())
            } else {
                sb.append(ch)
            }
        }
        return sb.toString()
    }

    // Windows src/network.c Network_TagToTopicKeyW ile %100 birebir Türkçe->ASCII katlama!
    fun tagToTopicKey(tag: String): String {
        if (tag.isBlank()) return ""
        val sb = StringBuilder(tag.length)
        for (ch in tag) {
            val mapped: Char = when (ch) {
                'ı', 'İ', 'I', 'i' -> 'i'
                'ş', 'Ş', 's', 'S' -> 's'
                'ğ', 'Ğ', 'g', 'G' -> 'g'
                'ü', 'Ü', 'u', 'U' -> 'u'
                'ö', 'Ö', 'o', 'O' -> 'o'
                'ç', 'Ç', 'c', 'C' -> 'c'
                in 'A'..'Z' -> (ch.code - 'A'.code + 'a'.code).toChar()
                in 'a'..'z', in '0'..'9', '-', '_' -> ch
                else -> '_'
            }
            sb.append(mapped)
        }
        return sb.toString()
    }

    // Windows src/network.c Network_ExtractTagIdW ile %100 birebir sabit #numara çıkarıcı!
    fun extractTagId(tag: String): String {
        if (tag.isBlank()) return ""
        val hashIdx = tag.indexOf('#')
        val src = if (hashIdx >= 0) tag.substring(hashIdx + 1) else tag
        val sb = StringBuilder(8)
        for (ch in src) {
            if (ch in '0'..'9') {
                sb.append(ch)
                if (sb.length >= 12) break
            } else if (sb.isNotEmpty()) {
                break
            }
        }
        return sb.toString()
    }

    // Windows src/friends.c Friends_SameUserTag ile %100 birebir: isim değişse de #numara aynıysa aynı kişidir!
    fun sameUserTag(tagA: String, tagB: String): Boolean {
        if (tagA.isBlank() || tagB.isBlank()) return false
        val idA = extractTagId(tagA)
        val idB = extractTagId(tagB)
        if (idA.length >= 3 && idB.length >= 3) {
            return idA == idB
        }
        return tagToTopicKey(tagA) == tagToTopicKey(tagB)
    }

    fun sanitizeField(s: String): String {
        return s.replace('|', '-').replace('\r', '-').replace('\n', '-')
    }

    fun sanitizeTopic(topic: String): String {
        val out = StringBuilder(topic.length)
        for (i in topic.indices) {
            val c = topic[i]
            out.append(
                when (c) {
                    '#' -> '_'
                    '+' -> {
                        val isWildcard = i > 0 && topic[i - 1] == '/' &&
                            (i + 1 == topic.length || topic[i + 1] == '/')
                        if (isWildcard) '+' else '_'
                    }
                    else -> c
                }
            )
        }
        return out.toString()
    }

    fun buildJamStatePayload(
        myTag: String,
        jamId: String,
        title: String,
        ytId: String,
        isPlaying: Boolean,
        posMs: Long
    ): String {
        val cleanTag = sanitizeField(myTag)
        val cleanYt = sanitizeField(ytId)
        val cleanTitle = sanitizeField(title)
        val safePos = posMs.coerceAtLeast(0L)
        return "JAM_STATE|$cleanTag|$jamId|${if (isPlaying) 1 else 0}|$safePos|$cleanYt|$cleanTitle"
    }

    fun buildJamPosPayload(
        myTag: String,
        jamId: String,
        playFlag: Int,
        posMs: Long
    ): String {
        val cleanTag = sanitizeField(myTag)
        val safePos = posMs.coerceAtLeast(0L)
        return "JAM_POS|$cleanTag|$jamId|$playFlag|$safePos"
    }

    fun encodeRemainingLength(len: Int): ByteArray {
        val out = ArrayList<Byte>(4)
        var x = len.coerceAtLeast(0)
        do {
            var b = (x % 128).toByte()
            x /= 128
            if (x > 0) b = (b.toInt() or 0x80).toByte()
            out.add(b)
        } while (x > 0)
        return out.toByteArray()
    }

    fun encodeMqttConnect(clientId: String, keepAliveSec: Int = 30): ByteArray {
        val cidBytes = clientId.toByteArray(Charsets.UTF_8)
        val remLen = 10 + 2 + cidBytes.size
        val remHdr = encodeRemainingLength(remLen)
        val pkt = ByteArray(1 + remHdr.size + remLen)
        var i = 0
        pkt[i++] = 0x10.toByte()
        for (b in remHdr) pkt[i++] = b
        pkt[i++] = 0x00.toByte(); pkt[i++] = 0x04.toByte()
        pkt[i++] = 'M'.code.toByte(); pkt[i++] = 'Q'.code.toByte()
        pkt[i++] = 'T'.code.toByte(); pkt[i++] = 'T'.code.toByte()
        pkt[i++] = 0x04.toByte()
        pkt[i++] = 0x02.toByte()
        pkt[i++] = ((keepAliveSec shr 8) and 0xFF).toByte()
        pkt[i++] = (keepAliveSec and 0xFF).toByte()
        pkt[i++] = (cidBytes.size shr 8).toByte()
        pkt[i++] = (cidBytes.size and 0xFF).toByte()
        System.arraycopy(cidBytes, 0, pkt, i, cidBytes.size)
        return pkt
    }

    fun encodeMqttSubscribe(packetId: Int, topic: String): ByteArray? {
        if (topic.isBlank()) return null
        val topBytes = topic.toByteArray(Charsets.UTF_8)
        val remLen = 2 + 2 + topBytes.size + 1
        val remHdr = encodeRemainingLength(remLen)
        val pkt = ByteArray(1 + remHdr.size + remLen)
        var i = 0
        pkt[i++] = 0x82.toByte()
        for (b in remHdr) pkt[i++] = b
        pkt[i++] = ((packetId shr 8) and 0xFF).toByte()
        pkt[i++] = (packetId and 0xFF).toByte()
        pkt[i++] = ((topBytes.size shr 8) and 0xFF).toByte()
        pkt[i++] = (topBytes.size and 0xFF).toByte()
        System.arraycopy(topBytes, 0, pkt, i, topBytes.size)
        pkt[pkt.size - 1] = 0x00.toByte()
        return pkt
    }

    fun encodeMqttUnsubscribe(packetId: Int, topic: String): ByteArray? {
        if (topic.isBlank()) return null
        val topBytes = topic.toByteArray(Charsets.UTF_8)
        val remLen = 2 + 2 + topBytes.size
        val remHdr = encodeRemainingLength(remLen)
        val pkt = ByteArray(1 + remHdr.size + remLen)
        var i = 0
        pkt[i++] = 0xA2.toByte()
        for (b in remHdr) pkt[i++] = b
        pkt[i++] = ((packetId shr 8) and 0xFF).toByte()
        pkt[i++] = (packetId and 0xFF).toByte()
        pkt[i++] = ((topBytes.size shr 8) and 0xFF).toByte()
        pkt[i++] = (topBytes.size and 0xFF).toByte()
        System.arraycopy(topBytes, 0, pkt, i, topBytes.size)
        return pkt
    }

    fun encodeMqttPublish(topic: String, payload: String, retain: Boolean = false): ByteArray? {
        if (topic.isBlank()) return null
        val topBytes = topic.toByteArray(Charsets.UTF_8)
        val payBytes = payload.toByteArray(Charsets.UTF_8)
        val remLen = 2 + topBytes.size + payBytes.size
        val remHdr = encodeRemainingLength(remLen)
        val pkt = ByteArray(1 + remHdr.size + remLen)
        var idx = 0
        pkt[idx++] = (if (retain) 0x31 else 0x30).toByte()
        for (b in remHdr) pkt[idx++] = b
        pkt[idx++] = ((topBytes.size shr 8) and 0xFF).toByte()
        pkt[idx++] = (topBytes.size and 0xFF).toByte()
        System.arraycopy(topBytes, 0, pkt, idx, topBytes.size)
        idx += topBytes.size
        if (payBytes.isNotEmpty()) {
            System.arraycopy(payBytes, 0, pkt, idx, payBytes.size)
        }
        return pkt
    }

    fun decodeMqttPublishPacket(packet: ByteArray): Pair<String, String>? {
        if (packet.size < 4) return null
        val header = packet[0].toInt() and 0xF0
        if (header != 0x30) return null

        var multiplier = 1
        var remLen = 0
        var idx = 1
        while (idx < packet.size) {
            val encodedByte = packet[idx++].toInt() and 0xFF
            remLen += (encodedByte and 127) * multiplier
            if ((encodedByte and 128) == 0) break
            multiplier *= 128
            if (multiplier > 128 * 128 * 128) return null
        }
        if (idx + remLen > packet.size || idx + 2 > packet.size) return null

        val topicLen = ((packet[idx].toInt() and 0xFF) shl 8) or (packet[idx + 1].toInt() and 0xFF)
        idx += 2
        if (idx + topicLen > packet.size) return null
        val topic = String(packet, idx, topicLen, Charsets.UTF_8)
        idx += topicLen

        val qos = (packet[0].toInt() and 0x06) shr 1
        if (qos > 0) {
            if (idx + 2 > packet.size) return null
            idx += 2
        }

        val payloadEnd = (idx + (remLen - (2 + topicLen + if (qos > 0) 2 else 0))).coerceAtMost(packet.size)
        if (payloadEnd < idx) return null
        val payload = String(packet, idx, payloadEnd - idx, Charsets.UTF_8)
        return Pair(topic, payload)
    }

    // ==================== CİHAZ SENKRONİZASYONU PROTOKOLÜ (DSYNC1) ====================

    data class DeviceSyncWireEntry(
        val tsSec: Long,
        val ytId: String,
        val title: String
    )

    data class ParsedDeviceSyncMessage(
        val senderDevId: String,
        val senderPlatform: String,
        val senderName: String,
        val partnerLabel: String,
        val entries: List<DeviceSyncWireEntry>
    )

    fun sanitizeSyncField(raw: String, maxLen: Int): String {
        val sb = StringBuilder(minOf(raw.length, maxLen))
        for (ch in raw) {
            if (sb.length >= maxLen) break
            sb.append(
                if (ch == '|' || ch == '~' || ch == ';' || ch == '\r' || ch == '\n' || ch == '\t') ' '
                else ch
            )
        }
        return sb.toString().trim()
    }

    fun normalizeDeviceSyncCode(raw: String): String? {
        val clean = buildString {
            for (ch in raw.uppercase()) {
                if ((ch in 'A'..'Z' || ch in '0'..'9') && length < 12) append(ch)
            }
        }
        return if (clean.length >= 6) clean else null
    }

    fun generateDeviceSyncCode(length: Int = 8): String {
        val rnd = java.security.SecureRandom()
        return buildString(length) {
            repeat(length) { append(ROOM_CODE_ALPHABET[rnd.nextInt(ROOM_CODE_ALPHABET.length)]) }
        }
    }

    fun deviceSyncWildcardTopic(syncCode: String): String =
        "aurns/sync/${syncCode.lowercase()}/dev/+"

    fun deviceSyncPublishTopic(syncCode: String, devId: String): String =
        "aurns/sync/${syncCode.lowercase()}/dev/$devId"

    fun deviceSyncFullWildcardTopic(syncCode: String): String =
        "aurns/sync/${syncCode.lowercase()}/full/+/+"

    fun deviceSyncFullChunkTopic(syncCode: String, devId: String, chunkIdx: Int): String =
        "aurns/sync/${syncCode.lowercase()}/full/$devId/$chunkIdx"

    data class DeviceSyncFullItem(
        val ytId: String,
        val title: String
    )

    data class ParsedDeviceSyncFullMessage(
        val senderDevId: String,
        val senderPlatform: String,
        val senderName: String,
        val partnerLabel: String,
        val chunkIdx: Int,
        val totalChunks: Int,
        val items: List<DeviceSyncFullItem>
    )

    fun encodeDeviceSyncFullChunks(
        devId: String,
        platform: String,
        displayName: String,
        items: List<DeviceSyncFullItem>,
        maxListBytes: Int = 740,
        maxChunks: Int = 32
    ): List<String> {
        if (items.isEmpty()) return emptyList()
        val safeName = sanitizeSyncField(displayName.ifBlank { "Telefon" }, 32).ifBlank { "Telefon" }
        val chunkBodies = ArrayList<String>()
        val cur = StringBuilder(maxListBytes)
        var curBytes = 0

        for (it in items) {
            if (chunkBodies.size >= maxChunks) break
            val idPart = if (it.ytId.length == 11) it.ytId else "-"
            val titleSafe = sanitizeSyncField(it.title, 34)
            if (titleSafe.isBlank()) continue
            val one = "$idPart~$titleSafe"
            val oneBytes = one.toByteArray(Charsets.UTF_8).size
            val sepBytes = if (cur.isNotEmpty()) 1 else 0
            if (cur.isNotEmpty() && curBytes + sepBytes + oneBytes > maxListBytes) {
                chunkBodies.add(cur.toString())
                cur.setLength(0)
                curBytes = 0
                if (chunkBodies.size >= maxChunks) break
            }
            if (cur.isNotEmpty()) {
                cur.append(';')
                curBytes += 1
            }
            cur.append(one)
            curBytes += oneBytes
        }
        if (cur.isNotEmpty() && chunkBodies.size < maxChunks) {
            chunkBodies.add(cur.toString())
        }
        val total = chunkBodies.size
        return chunkBodies.mapIndexed { idx, body ->
            "DFULL1|$devId|$platform|$safeName|$idx|$total|$body"
        }
    }

    fun parseDeviceSyncFullMessage(
        syncCode: String,
        topic: String,
        payload: String
    ): ParsedDeviceSyncFullMessage? {
        if (syncCode.isBlank()) return null
        val expectedPrefix = "aurns/sync/${syncCode.lowercase()}/full/"
        if (!topic.startsWith(expectedPrefix, ignoreCase = true)) return null
        if (!payload.startsWith("DFULL1|")) return null

        val parts = payload.split("|", limit = 7)
        if (parts.size < 7) return null
        val senderDev = parts[1].trim()
        val senderPlat = parts[2].trim()
        val senderName = parts[3].trim()
        val chunkIdx = parts[4].toIntOrNull() ?: return null
        val totalChunks = parts[5].toIntOrNull() ?: return null
        val listPart = parts[6]
        if (senderDev.isBlank()) return null

        val platLabel = if (senderPlat.equals("PC", ignoreCase = true)) "PC" else "Telefon"
        val partnerLabel = if (senderName.isNotBlank()) "$platLabel ($senderName)" else platLabel

        val items = ArrayList<DeviceSyncFullItem>()
        if (listPart.isNotBlank()) {
            for (rawItem in listPart.split(';')) {
                val seg = rawItem.split('~', limit = 2)
                if (seg.size < 2) continue
                val rawId = seg[0].trim()
                val ytId = if (rawId.length == 11) rawId else ""
                val title = seg[1].trim()
                if (ytId.isBlank() && title.isBlank()) continue
                items.add(DeviceSyncFullItem(ytId, title.ifBlank { ytId }))
            }
        }
        return ParsedDeviceSyncFullMessage(
            senderDevId = senderDev,
            senderPlatform = senderPlat,
            senderName = senderName,
            partnerLabel = partnerLabel,
            chunkIdx = chunkIdx,
            totalChunks = totalChunks,
            items = items
        )
    }

    fun encodeDeviceSyncPayload(
        devId: String,
        platform: String,
        displayName: String,
        entries: List<DeviceSyncWireEntry>,
        maxListChars: Int = 780
    ): String {
        val safeName = sanitizeSyncField(displayName.ifBlank { "Telefon" }, 32).ifBlank { "Telefon" }
        val entriesBuf = StringBuilder(maxListChars)
        var actualCount = 0
        for (e in entries) {
            val one = "${if (actualCount > 0) ";" else ""}${e.tsSec}~${e.ytId}~${sanitizeSyncField(e.title, 36)}"
            if (entriesBuf.length + one.length > maxListChars) break
            entriesBuf.append(one)
            actualCount++
        }
        return "DSYNC1|$devId|$platform|$safeName|$actualCount|$entriesBuf"
    }

    fun parseDeviceSyncMessage(
        syncCode: String,
        topic: String,
        payload: String
    ): ParsedDeviceSyncMessage? {
        if (syncCode.isBlank()) return null
        val expectedPrefix = "aurns/sync/${syncCode.lowercase()}/dev/"
        if (!topic.startsWith(expectedPrefix, ignoreCase = true)) return null
        if (!payload.startsWith("DSYNC1|")) return null

        val parts = payload.split("|", limit = 6)
        if (parts.size < 6) return null
        val senderDev = parts[1].trim()
        val senderPlat = parts[2].trim()
        val senderName = parts[3].trim()
        val listPart = parts[5]
        if (senderDev.isBlank()) return null

        val platLabel = if (senderPlat.equals("PC", ignoreCase = true)) "PC" else "Telefon"
        val partnerLabel = if (senderName.isNotBlank()) "$platLabel ($senderName)" else platLabel

        val entries = ArrayList<DeviceSyncWireEntry>()
        if (listPart.isNotBlank()) {
            for (rawItem in listPart.split(';')) {
                val seg = rawItem.split('~', limit = 3)
                if (seg.size < 3) continue
                val entryTs = seg[0].toLongOrNull() ?: 0L
                val ytId = seg[1].trim()
                val title = seg[2].trim().ifBlank { ytId }
                if (ytId.length != 11) continue
                entries.add(DeviceSyncWireEntry(entryTs, ytId, title))
            }
        }
        return ParsedDeviceSyncMessage(
            senderDevId = senderDev,
            senderPlatform = senderPlat,
            senderName = senderName,
            partnerLabel = partnerLabel,
            entries = entries
        )
    }
}
