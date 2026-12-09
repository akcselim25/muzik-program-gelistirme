package com.aurns.player.friends

import android.content.Context
import android.net.wifi.WifiManager
import android.os.Build
import android.os.Environment
import android.os.Looper
import android.os.PowerManager
import com.aurns.player.data.MusicScanner
import com.aurns.player.data.Track
import kotlinx.coroutines.*
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow
import java.io.DataInputStream
import java.io.File
import java.io.OutputStream
import java.net.InetSocketAddress
import java.net.Socket
import java.util.Collections
import java.util.concurrent.ConcurrentHashMap
import java.util.concurrent.atomic.AtomicInteger
import javax.net.ssl.SSLSocket
import javax.net.ssl.SSLSocketFactory

data class FriendItem(
    val tag: String,
    val name: String,
    val isOnline: Boolean = false,
    val isPlaying: Boolean = false,
    val currentTrack: String = "Çevrimdışı",
    val lastSeenTimestamp: Long = 0L,
    val jamPref: Int = SocialPreferences.DEFAULT_JAM_PREF
)

data class FriendRequest(
    val tag: String,
    val name: String
)

data class JamMember(
    val tag: String,
    val name: String
)

data class JamRoomState(
    val isActive: Boolean = false,
    val isInviting: Boolean = false,
    val isHost: Boolean = false,
    val hasIncomingInvite: Boolean = false,
    val inviterTag: String = "",
    val inviterName: String = "",
    val pendingJamId: String = "",
    val jamId: String = "",
    val members: List<JamMember> = emptyList(),
    val outgoingInviteCount: Int = 0,
    val lastInvitedTag: String = "",
    val lastInvitedName: String = "",
    val syncStatus: String = "Canlı milisaniye senkronizasyonu aktif",
    val isDownloadingTrack: Boolean = false,
    val currentTrackTitle: String = "",
    val currentYtId: String = "",
    val isPlaying: Boolean = false,
    val positionMs: Long = 0L
) {
    val totalParticipantCount: Int
        get() = members.size + 1

    val roomDisplayCode: String
        get() = FriendsProtocol.formatRoomDisplayCode(jamId)

    fun isFriendInRoom(friendTag: String): Boolean {
        if (!isActive && !isInviting) return false
        if (members.any { FriendsManager.sameUserTag(it.tag, friendTag) }) return true
        if (isInviting && FriendsManager.sameUserTag(lastInvitedTag, friendTag)) return true
        return false
    }

    fun formatHeadline(): String {
        val codeBadge = if (roomDisplayCode.isNotBlank()) "[$roomDisplayCode] " else ""
        if (isInviting && !isActive) {
            return if (outgoingInviteCount > 1) {
                "🎧 JAM ${codeBadge}KURULUYOR • $outgoingInviteCount kişiye davet gönderildi"
            } else {
                "🎧 JAM ${codeBadge}DAVETİ BEKLENİYOR • ${lastInvitedName.ifBlank { lastInvitedTag }}"
            }
        }
        val namesPreview = buildList {
            add("Sen")
            members.take(3).forEach { add(it.name.ifBlank { it.tag }) }
        }.joinToString(", ")
        val extra = if (members.size > 3) " +${members.size - 3}" else ""
        return "🎧 CANLI JAM $codeBadge($totalParticipantCount Kişi) • $namesPreview$extra"
    }
}

data class DeviceSyncState(
    val syncCode: String = "",
    val autoDownload: Boolean = true,
    val partnerLabel: String = ""
) {
    val isPaired: Boolean get() = syncCode.isNotBlank()
}

class FriendsManager(private val context: Context) {

    companion object {
        private const val DEDUP_SLOTS = 32
        private const val DEDUP_WINDOW_MS = 450L

        fun tagToTopicKey(tag: String): String = FriendsProtocol.tagToTopicKey(tag)

        fun extractTagId(tag: String): String = FriendsProtocol.extractTagId(tag)

        fun sameUserTag(tagA: String, tagB: String): Boolean = FriendsProtocol.sameUserTag(tagA, tagB)
    }

    private class BrokerConn(val host: String, val slotIndex: Int) {
        @Volatile var socket: Socket? = null
        @Volatile var output: OutputStream? = null
        @Volatile var connected: Boolean = false
    }

    private val brokers = arrayOf(
        BrokerConn("broker.emqx.io", 0),
        BrokerConn("broker.hivemq.com", 1)
    )

    private val prefs = context.getSharedPreferences("aurns_friends_prefs", Context.MODE_PRIVATE)
    private val socialStore = SocialPreferencesStore(context)
    private val jamPrefsLock = Any()
    private val jamPrefsMap = LinkedHashMap<String, Int>()
    private val scope = CoroutineScope(Dispatchers.IO + SupervisorJob())
    private val packetIdGen = AtomicInteger(1)

    private val dedupHashes = LongArray(DEDUP_SLOTS)
    private val dedupTimes = LongArray(DEDUP_SLOTS)
    private var dedupCursor = 0
    private val dedupLock = Any()

    private var myFixedId: String = ""

    private val _myTag = MutableStateFlow("")
    val myTag: StateFlow<String> = _myTag.asStateFlow()

    private val _myName = MutableStateFlow("")
    val myName: StateFlow<String> = _myName.asStateFlow()

    private val _friends = MutableStateFlow<List<FriendItem>>(emptyList())
    val friends: StateFlow<List<FriendItem>> = _friends.asStateFlow()

    private val _pendingRequests = MutableStateFlow<List<FriendRequest>>(emptyList())
    val pendingRequests: StateFlow<List<FriendRequest>> = _pendingRequests.asStateFlow()

    private val _jamState = MutableStateFlow(JamRoomState())
    val jamState: StateFlow<JamRoomState> = _jamState.asStateFlow()

    private val _isConnected = MutableStateFlow(false)
    val isConnected: StateFlow<Boolean> = _isConnected.asStateFlow()

    private val _deviceSyncState = MutableStateFlow(DeviceSyncState())
    val deviceSyncState: StateFlow<DeviceSyncState> = _deviceSyncState.asStateFlow()
    var onDeviceSyncTracksReceived: ((List<Pair<String, String>>) -> Unit)? = null

    private val syncLock = Any()
    private var syncPairedAtSec: Long = 0L
    private var syncInitialEnabled: Boolean = false
    private var syncPublishedFullChunks: Int = 0
    private val syncOutLog = ArrayList<FriendsProtocol.DeviceSyncWireEntry>()
    private val syncSeenYtIds = LinkedHashSet<String>()
    private val syncLastFullItems = ArrayList<FriendsProtocol.DeviceSyncFullItem>()
    @Volatile private var lastPeerSyncTopic: String = ""
    @Volatile private var lastPeerSyncPayload: String = ""

    @Volatile private var isRunning = false
    private val subscribedTopics = Collections.synchronizedSet(LinkedHashSet<String>())

    private var localIsPlaying = false
    private var localTrackTitle = ""
    private var inviteSentAtMs = 0L
    private var incomingInviteAtMs = 0L
    private var lastStateSenderTag = ""

    private var jamWakeLock: PowerManager.WakeLock? = null
    private var jamWifiLock: WifiManager.WifiLock? = null

    // Milisaniye hassasiyetli Jam olay dinleyicileri (Windows src/jam.c ile %100 birebir)
    var onRemoteJamStateRequest: ((title: String, ytId: String, isPlaying: Boolean, posMs: Long, recvTimeMs: Long) -> Unit)? = null
    var onRemoteJamPosRequest: ((playFlag: Int, posMs: Long, recvTimeMs: Long) -> Unit)? = null
    var onRemoteJamAskRequest: ((requesterTag: String) -> Unit)? = null
    var onJamRoomClosed: (() -> Unit)? = null

    private val pendingUserQueries = ConcurrentHashMap<String, CompletableDeferred<String>>()

    init {
        loadFromPrefs()
        loadDeviceSyncFromPrefs()
        startDualBrokerNetwork()
        startKeepAliveAndTimeoutLoop()
    }

    private fun sanitizeField(s: String): String = FriendsProtocol.sanitizeField(s)

    private fun sanitizeTopic(topic: String): String = FriendsProtocol.sanitizeTopic(topic)

    private fun cleanDisplayName(raw: String): String {
        val sb = StringBuilder(24)
        for (ch in raw) {
            if (ch.code >= 32 && ch != '#' && ch != '"' && ch != '|' && ch != '\\') {
                if (ch == ' ' && sb.isEmpty()) continue
                sb.append(ch)
                if (sb.length >= 24) break
            }
        }
        return sb.toString().trim()
    }

    private fun getDeterministicTagNumber(): Int {
        val androidId = try {
            android.provider.Settings.Secure.getString(
                context.contentResolver,
                android.provider.Settings.Secure.ANDROID_ID
            ) ?: ""
        } catch (_: Exception) { "" }

        val seedSource = if (androidId.isNotBlank() && androidId != "9774d56d682e549c") {
            androidId
        } else {
            "${Build.BOARD}_${Build.BRAND}_${Build.DEVICE}_${Build.MODEL}_${Build.MANUFACTURER}"
        }
        var h = 0x5E1100
        for (ch in seedSource) {
            h = h * 31 + ch.code
        }
        val positive = h and 0x7FFFFFFF
        return 1000 + (positive % 9000)
    }

    private fun getExternalIdentityBackupFile(): File? {
        return try {
            val musicDir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC)
            val aurnsDir = File(musicDir, "Aurns")
            if (!aurnsDir.exists()) aurnsDir.mkdirs()
            File(aurnsDir, ".aurns_identity.tag")
        } catch (_: Exception) {
            null
        }
    }

    private fun getExternalFriendsBackupFile(): File? {
        return try {
            val musicDir = Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC)
            val aurnsDir = File(musicDir, "Aurns")
            if (!aurnsDir.exists()) aurnsDir.mkdirs()
            File(aurnsDir, ".aurns_friends.json")
        } catch (_: Exception) {
            null
        }
    }

    private fun readIdentityTriple(file: File?): Triple<String, String, String>? {
        if (file == null || !file.exists()) return null
        return try {
            val lines = file.readLines().map { it.trim() }.filter { it.isNotEmpty() }
            when {
                lines.size >= 3 && lines[0].all { it.isDigit() } -> {
                    Triple(lines[0], lines[1], lines[2])
                }
                lines.isNotEmpty() && lines[0].contains("#") -> {
                    val fTag = lines[0]
                    val fId = extractTagId(fTag)
                    val fName = if (lines.size >= 2) lines[1] else fTag.substringBefore("#")
                    Triple(fId, fName, fTag)
                }
                else -> null
            }
        } catch (_: Exception) {
            null
        }
    }

    private fun persistIdentityEverywhere(fixedId: String, name: String, fullTag: String) {
        prefs.edit()
            .putString("my_fixed_id", fixedId)
            .putString("my_name", name)
            .putString("my_tag", fullTag)
            .commit()

        val content = "$fixedId\n$name\n$fullTag\n"
        try {
            File(context.filesDir, "aurns_identity.tag").writeText(content)
        } catch (_: Exception) {}

        try {
            getExternalIdentityBackupFile()?.writeText(content)
        } catch (_: Exception) {}
    }

    private fun loadFromPrefs() {
        val prefsFixedId = (prefs.getString("my_fixed_id", "") ?: "").trim()
        val prefsTag = (prefs.getString("my_tag", "") ?: "").trim()
        val prefsName = (prefs.getString("my_name", "") ?: "").trim()

        val internalBackup = readIdentityTriple(File(context.filesDir, "aurns_identity.tag"))
        val externalBackup = readIdentityTriple(getExternalIdentityBackupFile())

        // 1. Sabit #numara kimliğini kilitle (var olan numarayı ASLA bozma, yoksa donanımdan üret)
        val parsedPrefsId = extractTagId(prefsTag)
        val resolvedFixedId = when {
            prefsFixedId.length >= 3 && prefsFixedId.all { it.isDigit() } -> prefsFixedId
            parsedPrefsId.length >= 3 -> parsedPrefsId
            internalBackup != null && internalBackup.first.length >= 3 -> internalBackup.first
            externalBackup != null && externalBackup.first.length >= 3 -> externalBackup.first
            else -> getDeterministicTagNumber().toString()
        }
        myFixedId = resolvedFixedId

        // 2. Kalıcı kullanıcı adını yükle (kullanıcı değiştirene kadar kalıcıdır)
        val defaultModelName = cleanDisplayName(Build.MODEL).take(12).ifBlank { "Kullanici" }
        val resolvedName = cleanDisplayName(prefsName)
            .ifBlank { cleanDisplayName(prefsTag.substringBefore("#", "")) }
            .ifBlank { cleanDisplayName(internalBackup?.second ?: "") }
            .ifBlank { cleanDisplayName(externalBackup?.second ?: "") }
            .ifBlank { defaultModelName }

        val fullTag = "$resolvedName#$myFixedId"
        _myName.value = resolvedName
        _myTag.value = fullTag
        persistIdentityEverywhere(myFixedId, resolvedName, fullTag)

        val loaded = socialStore.loadAll(
            internalFile = File(context.filesDir, "aurns_friends.json"),
            externalFile = getExternalFriendsBackupFile()
        )
        synchronized(jamPrefsLock) {
            jamPrefsMap.clear()
            jamPrefsMap.putAll(loaded.jamPrefsMap)
        }
        _friends.value = loaded.friends
        _pendingRequests.value = loaded.pending
    }

    fun updateMyName(newName: String) {
        val clean = cleanDisplayName(newName)
        if (clean.isBlank()) return

        if (myFixedId.length < 3) {
            myFixedId = extractTagId(_myTag.value).takeIf { it.length >= 3 }
                ?: getDeterministicTagNumber().toString()
        }

        val oldKey = tagToTopicKey(_myTag.value)
        val newTag = "$clean#$myFixedId"

        _myName.value = clean
        _myTag.value = newTag
        persistIdentityEverywhere(myFixedId, clean, newTag)

        val newKey = tagToTopicKey(newTag)
        scope.launch {
            if (oldKey.isNotBlank() && !oldKey.equals(newKey, ignoreCase = true)) {
                unsubscribeTopic("seloplayer/u/$oldKey")
            }
            subscribeMyCoreChannels()
            publishMyDirectoryRecord()
            val namePayload = "NAME_CHG|$newTag|$clean"
            val pongPayload = "PONG|$newTag|$clean|${if (localIsPlaying) 1 else 0}|${sanitizeField(localTrackTitle)}"
            val myId = myFixedId.ifBlank { extractTagId(newTag) }.ifBlank { "0" }
            for (f in _friends.value) {
                val fId = extractTagId(f.tag)
                if (fId.isNotBlank()) {
                    publishAll("seloplayer/id/$fId", namePayload, retain = false)
                    publishAll("seloplayer/mbox/$fId/name_$myId", namePayload, retain = true)
                }
                publishToPeerSync(f.tag, pongPayload)
            }
            requestAllStatuses()
        }
    }

    private fun saveFriendsToPrefs() {
        val friendsSnap = _friends.value
        val pendingSnap = _pendingRequests.value
        val mapSnap = synchronized(jamPrefsLock) {
            for (f in friendsSnap) {
                SocialPreferences.putJamPrefInMap(jamPrefsMap, f.tag, f.jamPref)
            }
            LinkedHashMap(jamPrefsMap)
        }
        socialStore.saveAll(
            friends = friendsSnap,
            pending = pendingSnap,
            jamPrefsMap = mapSnap,
            internalFile = File(context.filesDir, "aurns_friends.json"),
            externalFile = getExternalFriendsBackupFile()
        )
    }

    private fun roomTopic(jamId: String): String = "seloplayer/jam/$jamId"

    private fun updateJamLocks(keepAwake: Boolean) {
        try {
            if (keepAwake) {
                if (jamWakeLock == null) {
                    val pm = context.applicationContext.getSystemService(Context.POWER_SERVICE) as? PowerManager
                    jamWakeLock = pm?.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "Aurns::JamWakeLock")?.apply {
                        setReferenceCounted(false)
                    }
                }
                if (jamWakeLock?.isHeld != true) {
                    jamWakeLock?.acquire(3 * 60 * 60 * 1000L)
                }

                if (jamWifiLock == null) {
                    val wm = context.applicationContext.getSystemService(Context.WIFI_SERVICE) as? WifiManager
                    @Suppress("DEPRECATION")
                    val mode = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.Q) {
                        WifiManager.WIFI_MODE_FULL_LOW_LATENCY
                    } else {
                        WifiManager.WIFI_MODE_FULL_HIGH_PERF
                    }
                    jamWifiLock = wm?.createWifiLock(mode, "Aurns::JamWifiLock")?.apply {
                        setReferenceCounted(false)
                    }
                }
                if (jamWifiLock?.isHeld != true) {
                    jamWifiLock?.acquire()
                }
            } else {
                if (jamWakeLock?.isHeld == true) jamWakeLock?.release()
                if (jamWifiLock?.isHeld == true) jamWifiLock?.release()
            }
        } catch (_: Exception) {}
    }

    private fun markBrokerBroken(b: BrokerConn) {
        b.connected = false
        try { b.socket?.close() } catch (_: Exception) {}
        b.socket = null
        b.output = null
        _isConnected.value = brokers.any { it.connected }
    }

    private fun subscribeMyCoreChannels() {
        val id = myFixedId.ifBlank { extractTagId(_myTag.value) }
        if (id.isNotBlank()) {
            subscribedTopics.add("seloplayer/id/$id")
            subscribedTopics.add("seloplayer/mbox/$id")
            subscribedTopics.add("seloplayer/mbox/$id/+")
        }
        val myKey = tagToTopicKey(_myTag.value)
        if (myKey.isNotBlank()) {
            subscribedTopics.add("seloplayer/u/$myKey")
        }
        for (f in _friends.value) {
            val fId = extractTagId(f.tag)
            if (fId.isNotBlank()) {
                subscribedTopics.add("seloplayer/reg/$fId")
            }
        }
        if (isMainUiThread()) {
            scope.launch { subscribeMyCoreChannels() }
            return
        }

        val topicsSnap = synchronized(subscribedTopics) { subscribedTopics.toList() }
        for (b in brokers) {
            if (b.connected) {
                for (t in topicsSnap) {
                    if (!sendMqttSubscribe(b.output, t)) {
                        markBrokerBroken(b)
                        break
                    }
                }
            }
        }
    }

    private fun publishMyDirectoryRecord() {
        val id = myFixedId.ifBlank { extractTagId(_myTag.value) }
        if (id.isBlank()) return
        val regTopic = "seloplayer/reg/$id"
        val regPayload = "REG|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}"
        publishAll(regTopic, regPayload, retain = true)
    }

    private fun isMyInboxTopic(topic: String): Boolean {
        if (topic.isBlank()) return false
        val id = myFixedId.ifBlank { extractTagId(_myTag.value) }
        if (id.isNotBlank()) {
            if (topic.equals("seloplayer/id/$id", ignoreCase = true)) return true
            if (topic.equals("seloplayer/mbox/$id", ignoreCase = true)) return true
            if (topic.startsWith("seloplayer/mbox/$id/", ignoreCase = true)) return true
        }
        val myKey = tagToTopicKey(_myTag.value)
        if (myKey.isNotBlank() && topic.equals("seloplayer/u/$myKey", ignoreCase = true)) return true
        return false
    }

    private fun isMainUiThread(): Boolean = Looper.myLooper() == Looper.getMainLooper()

    private fun subscribeTopic(topic: String): Boolean {
        if (topic.isBlank()) return false
        val safe = sanitizeTopic(topic)
        subscribedTopics.add(safe)
        if (isMainUiThread()) {
            scope.launch { subscribeTopic(safe) }
            return brokers.any { it.connected }
        }
        var anyOk = false
        for (b in brokers) {
            if (b.connected) {
                if (sendMqttSubscribe(b.output, safe)) {
                    anyOk = true
                } else {
                    markBrokerBroken(b)
                }
            }
        }
        return anyOk
    }

    private fun unsubscribeTopic(topic: String) {
        if (topic.isBlank()) return
        val safe = sanitizeTopic(topic)
        subscribedTopics.remove(safe)
        if (isMainUiThread()) {
            scope.launch { unsubscribeTopic(safe) }
            return
        }
        for (b in brokers) {
            if (b.connected) {
                sendMqttUnsubscribe(b.output, safe)
            }
        }
    }

    private fun publishAll(topic: String, payload: String, retain: Boolean = false): Boolean {
        if (topic.isBlank()) return false
        val safe = sanitizeTopic(topic)
        if (isMainUiThread()) {
            scope.launch { publishAll(safe, payload, retain) }
            return brokers.any { it.connected }
        }
        var anyOk = false
        for (b in brokers) {
            if (b.connected) {
                if (sendMqttPublish(b.output, safe, payload, retain)) {
                    anyOk = true
                } else {
                    markBrokerBroken(b)
                }
            }
        }
        return anyOk
    }

    private fun hashMessage(topic: String, payload: String): Long {
        var h = -3750763034362895579L // FNV-1a 64-bit offset basis
        for (c in topic) {
            h = h xor (c.code and 0xFF).toLong()
            h *= 1099511628211L
        }
        h = h xor 0xFFL
        h *= 1099511628211L
        for (c in payload) {
            h = h xor (c.code and 0xFF).toLong()
            h *= 1099511628211L
        }
        return h
    }

    private fun shouldDropDuplicate(topic: String, payload: String): Boolean {
        if (payload.isEmpty()) return true
        val h = hashMessage(topic, payload)
        val now = System.currentTimeMillis()
        synchronized(dedupLock) {
            for (i in 0 until DEDUP_SLOTS) {
                if (dedupHashes[i] == h && dedupTimes[i] != 0L && (now - dedupTimes[i]) < DEDUP_WINDOW_MS) {
                    return true
                }
            }
            dedupHashes[dedupCursor] = h
            dedupTimes[dedupCursor] = now
            dedupCursor = (dedupCursor + 1) % DEDUP_SLOTS
            return false
        }
    }

    private fun connectBrokerSocket(host: String): Socket {
        // 1. Önce TLS 8883 dene (Mobil operatör 1883 port engellerini %100 aşar)
        try {
            val ssl = SSLSocketFactory.getDefault().createSocket() as SSLSocket
            ssl.tcpNoDelay = true
            ssl.soTimeout = 2500
            ssl.connect(InetSocketAddress(host, 8883), 2400)
            ssl.startHandshake()
            return ssl
        } catch (_: Exception) {}

        // 2. Yedek olarak standart TCP 1883 dene
        val tcp = Socket()
        tcp.tcpNoDelay = true
        tcp.connect(InetSocketAddress(host, 1883), 3000)
        return tcp
    }

    private fun startDualBrokerNetwork() {
        isRunning = true
        for (broker in brokers) {
            scope.launch {
                runSingleBrokerLoop(broker)
            }
        }
    }

    private suspend fun runSingleBrokerLoop(broker: BrokerConn) {
        while (isRunning) {
            var s: Socket? = null
            try {
                s = connectBrokerSocket(broker.host)
                s.soTimeout = 4500
                val out = s.getOutputStream()
                val inData = DataInputStream(s.getInputStream())

                // %100 saf ASCII alfanumerik ClientId + CONNACK doğrulaması
                val cleanDigits = myFixedId.filter { it.isLetterOrDigit() }.ifBlank { "0000" }
                val clientId = "auand${broker.slotIndex}${cleanDigits}${System.currentTimeMillis() % 1000000L}"
                sendMqttConnect(out, clientId)

                val connack = ByteArray(4)
                inData.readFully(connack)
                if ((connack[0].toInt() and 0xFF) != 0x20 || connack[3].toInt() != 0) {
                    throw IllegalStateException("MQTT CONNACK reddedildi")
                }

                val id = myFixedId.ifBlank { extractTagId(_myTag.value) }
                if (id.isNotBlank()) {
                    subscribedTopics.add("seloplayer/id/$id")
                    subscribedTopics.add("seloplayer/mbox/$id")
                    subscribedTopics.add("seloplayer/mbox/$id/+")
                }
                val myKey = tagToTopicKey(_myTag.value)
                if (myKey.isNotBlank()) {
                    subscribedTopics.add("seloplayer/u/$myKey")
                }
                val activeSyncCode = _deviceSyncState.value.syncCode
                if (activeSyncCode.isNotBlank()) {
                    subscribedTopics.add(FriendsProtocol.deviceSyncWildcardTopic(activeSyncCode))
                    if (syncInitialEnabled) {
                        subscribedTopics.add(FriendsProtocol.deviceSyncFullWildcardTopic(activeSyncCode))
                    }
                }

                val topicsSnapshot = synchronized(subscribedTopics) { subscribedTopics.toList() }
                for (t in topicsSnapshot) {
                    if (!sendMqttSubscribe(out, t)) {
                        throw IllegalStateException("MQTT SUBSCRIBE başarısız: $t")
                    }
                }

                // Çekirdek abonelikler yazıldıktan SONRA brokerı hazır işaretle ve dizini yenile
                s.soTimeout = 45000
                broker.socket = s
                broker.output = out
                broker.connected = true
                _isConnected.value = brokers.any { it.connected }

                if (id.isNotBlank()) {
                    val regPayload = "REG|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}"
                    sendMqttPublish(out, "seloplayer/reg/$id", regPayload, retain = true)
                }

                requestAllStatuses()
                reannounceActiveJamRoom()
                publishMyDeviceSyncFeedSync()
                if (syncInitialEnabled) {
                    publishMyFullLibraryChunksSync()
                }

                while (isRunning && s.isConnected && !s.isClosed) {
                    val header = inData.readUnsignedByte()
                    var multiplier = 1
                    var remLen = 0
                    var digit: Int
                    do {
                        digit = inData.readUnsignedByte()
                        remLen += (digit and 0x7F) * multiplier
                        multiplier *= 128
                    } while ((digit and 0x80) != 0 && multiplier <= 128 * 128 * 128)

                    if (remLen < 0 || remLen > 65535) break
                    val packetBody = ByteArray(remLen)
                    if (remLen > 0) {
                        inData.readFully(packetBody)
                    }

                    val pktType = header and 0xF0
                    if (pktType == 0x30 && remLen >= 2) {
                        val topLen = ((packetBody[0].toInt() and 0xFF) shl 8) or (packetBody[1].toInt() and 0xFF)
                        val qos = (header shr 1) and 0x03
                        val pktIdBytes = if (qos > 0) 2 else 0

                        if (2 + topLen + pktIdBytes <= remLen) {
                            val topic = String(packetBody, 2, topLen, Charsets.UTF_8)
                            val payOffset = 2 + topLen + pktIdBytes
                            val payloadLen = remLen - payOffset
                            val payload = if (payloadLen > 0) {
                                String(packetBody, payOffset, payloadLen, Charsets.UTF_8)
                            } else ""

                            if (!shouldDropDuplicate(topic, payload)) {
                                try {
                                    handleNetworkMessage(topic, payload)
                                } catch (_: Throwable) {}
                            }
                        }
                    }
                }
            } catch (_: Throwable) {
            } finally {
                broker.connected = false
                broker.output = null
                broker.socket = null
                _isConnected.value = brokers.any { it.connected }
                try { s?.close() } catch (_: Exception) {}
                if (isRunning) delay(1500)
            }
        }
    }

    @Volatile var isAppInBackground: Boolean = false

    fun hasActiveSession(): Boolean = jamState.value.isActive || jamState.value.isInviting

    private fun startKeepAliveAndTimeoutLoop() {
        scope.launch {
            var tickCount = 0
            while (isActive) {
                delay(5000)
                if (isAppInBackground && !hasActiveSession()) continue
                tickCount++
                val now = System.currentTimeMillis()

                // 10 saniyede bir her iki brokera da MQTT PINGREQ + canlılık yoklaması gönder
                if (tickCount % 2 == 0) {
                    for (b in brokers) {
                        val out = b.output
                        if (b.connected && out != null) {
                            try {
                                synchronized(out) {
                                    out.write(byteArrayOf(0xC0.toByte(), 0x00.toByte()))
                                    out.flush()
                                }
                            } catch (_: Exception) {
                                markBrokerBroken(b)
                            }
                        }
                    }
                    if (_isConnected.value) {
                        requestAllStatuses()
                    }
                }

                // Çevrimdışı düşen arkadaşları işaretle (32 sn tolerans — Windows src/friends.c ile birebir)
                val curFriends = _friends.value
                if (curFriends.any { it.isOnline && now - it.lastSeenTimestamp > 32_000L }) {
                    _friends.value = curFriends.map { f ->
                        if (f.isOnline && now - f.lastSeenTimestamp > 32_000L) {
                            f.copy(isOnline = false, isPlaying = false, currentTrack = "Çevrimdışı")
                        } else f
                    }
                }

                // Jam davet zaman aşımları (3 dk)
                val st = _jamState.value
                if (st.isInviting && !st.isActive && inviteSentAtMs > 0L && now - inviteSentAtMs > 180_000L) {
                    resetJamRoomInternal(unsub = true)
                }
                if (st.hasIncomingInvite && incomingInviteAtMs > 0L && now - incomingInviteAtMs > 180_000L) {
                    _jamState.value = _jamState.value.copy(
                        hasIncomingInvite = false,
                        pendingJamId = "",
                        inviterTag = "",
                        inviterName = ""
                    )
                }
            }
        }
    }

    private fun upsertMemberInList(list: List<JamMember>, tag: String, name: String?): Pair<List<JamMember>, Boolean> {
        if (tag.isBlank() || sameUserTag(tag, _myTag.value)) return Pair(list, false)
        val mutable = list.toMutableList()
        val idx = mutable.indexOfFirst { sameUserTag(it.tag, tag) }
        return if (idx >= 0) {
            val updatedName = if (!name.isNullOrBlank()) name else mutable[idx].name
            mutable[idx] = mutable[idx].copy(tag = tag, name = updatedName)
            Pair(mutable, false)
        } else {
            mutable.add(JamMember(tag = tag, name = name?.takeIf { it.isNotBlank() } ?: tag))
            Pair(mutable, true)
        }
    }

    private fun resetJamRoomInternal(unsub: Boolean) {
        val oldJamId = _jamState.value.jamId
        if (unsub && oldJamId.isNotBlank()) {
            unsubscribeTopic(roomTopic(oldJamId))
        }
        updateJamLocks(keepAwake = false)
        lastStateSenderTag = ""
        inviteSentAtMs = 0L
        val cur = _jamState.value
        _jamState.value = JamRoomState(
            hasIncomingInvite = cur.hasIncomingInvite,
            inviterTag = cur.inviterTag,
            inviterName = cur.inviterName,
            pendingJamId = cur.pendingJamId
        )
        onJamRoomClosed?.invoke()
    }

    fun setJamSyncStatus(status: String, isDownloading: Boolean = false) {
        val cur = _jamState.value
        if (!cur.isActive && !cur.isInviting) return
        _jamState.value = cur.copy(syncStatus = status, isDownloadingTrack = isDownloading)
    }

    private fun completeMatchingProbes(foundTag: String) {
        if (foundTag.isBlank()) return
        val foundId = extractTagId(foundTag)
        val foundKey = tagToTopicKey(foundTag)
        for ((queryKey, def) in pendingUserQueries) {
            if ((foundId.isNotBlank() && queryKey == foundId) ||
                queryKey.equals(foundKey, ignoreCase = true) ||
                sameUserTag(queryKey, foundTag)
            ) {
                def.complete(foundTag)
            }
        }
    }

    private fun handleNetworkMessage(topic: String, payload: String) {
        if (topic.isBlank() || payload.isBlank()) return

        // Cihaz Senkronizasyonu (PC <-> Telefon kalıcı retained akış)
        if (topic.startsWith("aurns/sync/", ignoreCase = true)) {
            handleDeviceSyncMessage(topic, payload)
            return
        }

        // 0. Dizin kaydı yanıtı: seloplayer/reg/<id> -> REG|realTag|realName
        if (topic.startsWith("seloplayer/reg/", ignoreCase = true)) {
            if (payload.startsWith("REG|")) {
                val parts = payload.split("|")
                val regTag = parts.getOrNull(1)?.trim().orEmpty()
                val regName = parts.getOrNull(2)?.trim().orEmpty().ifBlank { regTag.substringBefore("#") }
                if (regTag.isNotBlank()) {
                    completeMatchingProbes(regTag)
                    updateFriendIdentity(regTag, regName)
                }
            }
            return
        }

        val myTagNow = _myTag.value
        val curJam = _jamState.value
        val activeRoomTopic = if (curJam.jamId.isNotBlank()) roomTopic(curJam.jamId) else ""

        val isInbox = isMyInboxTopic(topic)
        val isRoom = activeRoomTopic.isNotBlank() && topic.equals(activeRoomTopic, ignoreCase = true)
        if (!isInbox && !isRoom) return

        // Kalıcı posta kutusundan (mbox veya /alt) okunduysa kaydettikten sonra temizle
        val id = myFixedId.ifBlank { extractTagId(myTagNow) }
        val clearMboxTopic = if (id.isNotBlank() &&
            (topic.equals("seloplayer/mbox/$id", ignoreCase = true) ||
                topic.startsWith("seloplayer/mbox/$id/", ignoreCase = true))
        ) {
            topic
        } else ""

        val parts = payload.split("|")
        if (parts.isEmpty()) return
        val action = parts[0]

        if (isInbox) {
            when (action) {
                "NAME_CHG" -> {
                    if (parts.size >= 3) {
                        val fromTag = parts[1].trim()
                        val fromName = parts[2].trim()
                        if (fromTag.isNotBlank()) {
                            updateFriendIdentity(fromTag, fromName)
                        }
                    }
                    if (clearMboxTopic.isNotEmpty()) publishAll(clearMboxTopic, "", retain = true)
                    return
                }
                "REQ" -> {
                    if (parts.size >= 3) {
                        val fromTag = parts[1].trim()
                        val fromName = parts[2].trim()
                        if (fromTag.isNotBlank() && !sameUserTag(fromTag, myTagNow)) {
                            if (_friends.value.any { sameUserTag(it.tag, fromTag) }) {
                                val accPayload = "ACC|${sanitizeField(myTagNow)}|${sanitizeField(_myName.value)}"
                                publishToPeer(fromTag, accPayload)
                                val accId = extractTagId(fromTag)
                                val safeMyId = id.ifBlank { "0" }
                                if (accId.isNotBlank()) {
                                    scope.launch {
                                        publishAll("seloplayer/mbox/$accId/acc_$safeMyId", accPayload, retain = true)
                                    }
                                }
                            } else {
                                val cur = _pendingRequests.value.toMutableList()
                                if (cur.none { sameUserTag(it.tag, fromTag) }) {
                                    cur.add(FriendRequest(fromTag, fromName.ifBlank { fromTag }))
                                    _pendingRequests.value = cur
                                    saveFriendsToPrefs()
                                }
                            }
                        }
                    }
                    if (clearMboxTopic.isNotEmpty()) publishAll(clearMboxTopic, "", retain = true)
                    return
                }
                "ACC" -> {
                    if (parts.size >= 3) {
                        val fromTag = parts[1].trim()
                        val fromName = parts[2].trim()
                        if (fromTag.isNotBlank() && !sameUserTag(fromTag, myTagNow)) {
                            val cur = _friends.value.toMutableList()
                            val existingIdx = cur.indexOfFirst { sameUserTag(it.tag, fromTag) }
                            if (existingIdx < 0) {
                                val resolvedPref = getFriendJamPref(fromTag)
                                cur.add(
                                    FriendItem(
                                        tag = fromTag,
                                        name = fromName.ifBlank { fromTag },
                                        isOnline = true,
                                        currentTrack = "Çevrimiçi",
                                        lastSeenTimestamp = System.currentTimeMillis(),
                                        jamPref = resolvedPref
                                    )
                                )
                                _friends.value = cur
                                saveFriendsToPrefs()
                            } else {
                                val old = cur[existingIdx]
                                val updated = old.copy(
                                    tag = fromTag,
                                    name = fromName.ifBlank { old.name },
                                    isOnline = true,
                                    lastSeenTimestamp = System.currentTimeMillis()
                                )
                                cur[existingIdx] = updated
                                _friends.value = cur
                                if (old.tag != updated.tag || old.name != updated.name) {
                                    saveFriendsToPrefs()
                                }
                            }
                            sendPong(fromTag)
                            sendPing(fromTag)
                        }
                    }
                    if (clearMboxTopic.isNotEmpty()) publishAll(clearMboxTopic, "", retain = true)
                    return
                }
                "PING" -> {
                    if (parts.size >= 2) {
                        val fromTag = parts[1].trim()
                        val fromName = parts.getOrNull(2)?.trim().orEmpty()
                        if (fromTag.isNotBlank() && !sameUserTag(fromTag, myTagNow)) {
                            if (_friends.value.any { sameUserTag(it.tag, fromTag) }) {
                                updateFriendTouch(fromTag, fromName)
                            }
                            sendPong(fromTag)
                        }
                    }
                    return
                }
                "PONG" -> {
                    if (parts.size >= 3) {
                        val fromTag = parts[1].trim()
                        val fromName = parts[2].trim()
                        val isPlay = parts.getOrNull(3) == "1"
                        val track = parts.getOrNull(4)?.ifEmpty {
                            if (isPlay) "Müzik Çalıyor" else "Çevrimiçi • Boşta"
                        } ?: "Çevrimiçi • Boşta"

                        if (fromTag.isNotBlank()) {
                            updateFriendStatus(fromTag, fromName, isOnline = true, isPlaying = isPlay, currentTrack = track)
                            completeMatchingProbes(fromTag)
                        }
                    }
                    return
                }
                "BYE" -> {
                    if (parts.size >= 2) {
                        val fromTag = parts[1].trim()
                        updateFriendStatus(fromTag, "", isOnline = false, isPlaying = false, currentTrack = "Çevrimdışı")
                    }
                    return
                }
                "JAM_INV", "JAM_INVITE" -> {
                    if (parts.size >= 4) {
                        val fromTag = parts[1].trim()
                        val fromName = parts[2].trim()
                        val invJamId = parts[3].trim()
                        if (fromTag.isBlank() || invJamId.isBlank() || sameUserTag(fromTag, myTagNow)) return
                        if ((curJam.isActive || curJam.isInviting) && curJam.jamId == invJamId) return

                        incomingInviteAtMs = System.currentTimeMillis()
                        _jamState.value = curJam.copy(
                            hasIncomingInvite = true,
                            inviterTag = fromTag,
                            inviterName = fromName.ifBlank { fromTag },
                            pendingJamId = invJamId
                        )
                    }
                    return
                }
            }
        }

        // ==================== ÇOK KİŞİLİ SINIRSIZ JAM ODA PROTOKOLÜ ====================
        when (action) {
            // JAM_JOIN|fromTag|fromName|jamId
            "JAM_JOIN" -> {
                if (parts.size >= 4) {
                    val fromTag = parts[1].trim()
                    val fromName = parts[2].trim()
                    val msgJamId = parts[3].trim()
                    val st = _jamState.value
                    if ((!st.isActive && !st.isInviting) || st.jamId != msgJamId) return
                    if (fromTag.isBlank() || sameUserTag(fromTag, myTagNow)) return

                    val (newMembers, isNew) = upsertMemberInList(st.members, fromTag, fromName)
                    val newOutgoing = if (isNew) (st.outgoingInviteCount - 1).coerceAtLeast(0) else st.outgoingInviteCount
                    _jamState.value = st.copy(
                        isActive = true,
                        isInviting = false,
                        members = newMembers,
                        outgoingInviteCount = newOutgoing,
                        syncStatus = if (st.isDownloadingTrack) st.syncStatus else "Canlı milisaniye senkronizasyonu aktif"
                    )
                    updateJamLocks(keepAwake = true)

                    if (isNew) {
                        val herePayload = "JAM_HERE|${sanitizeField(myTagNow)}|${sanitizeField(_myName.value)}|$msgJamId"
                        publishToPeer(fromTag, herePayload)
                        publishToRoom(msgJamId, herePayload)
                    }
                    if (!st.isDownloadingTrack) {
                        onRemoteJamAskRequest?.invoke(fromTag)
                    }
                }
            }

            // JAM_HERE|fromTag|fromName|jamId
            "JAM_HERE" -> {
                if (parts.size >= 4) {
                    val fromTag = parts[1].trim()
                    val fromName = parts[2].trim()
                    val msgJamId = parts[3].trim()
                    val st = _jamState.value
                    if ((!st.isActive && !st.isInviting) || st.jamId != msgJamId) return
                    if (fromTag.isBlank() || sameUserTag(fromTag, myTagNow)) return

                    val (newMembers, isNew) = upsertMemberInList(st.members, fromTag, fromName)
                    val newStatus = if (isNew && !st.isDownloadingTrack && lastStateSenderTag.isBlank()) {
                        "Odaya bağlanıldı • Canlı senkron hazır"
                    } else {
                        st.syncStatus
                    }
                    _jamState.value = st.copy(
                        isActive = true,
                        isInviting = false,
                        members = newMembers,
                        syncStatus = newStatus
                    )
                    updateJamLocks(keepAwake = true)
                }
            }

            // JAM_REJ|fromTag|jamId
            "JAM_REJ" -> {
                if (parts.size >= 3) {
                    val msgJamId = parts[2].trim()
                    val st = _jamState.value
                    if ((st.isActive || st.isInviting) && st.jamId == msgJamId) {
                        val newOutgoing = (st.outgoingInviteCount - 1).coerceAtLeast(0)
                        if (st.members.isEmpty() && newOutgoing == 0 && ((st.isInviting && !st.isActive) || !st.isHost)) {
                            resetJamRoomInternal(unsub = true)
                        } else {
                            _jamState.value = st.copy(outgoingInviteCount = newOutgoing)
                        }
                    }
                }
            }

            // JAM_LEAVE|fromTag|jamId
            "JAM_LEAVE" -> {
                if (parts.size >= 3) {
                    val fromTag = parts[1].trim()
                    val msgJamId = parts[2].trim()
                    val st = _jamState.value
                    if ((!st.isActive && !st.isInviting) || st.jamId != msgJamId) return
                    if (fromTag.isBlank() || sameUserTag(fromTag, myTagNow)) return

                    val remaining = st.members.filterNot { sameUserTag(it.tag, fromTag) }
                    if (sameUserTag(lastStateSenderTag, fromTag)) {
                        lastStateSenderTag = ""
                    }
                    if (remaining.isEmpty() && st.outgoingInviteCount <= 0 && !st.isHost) {
                        resetJamRoomInternal(unsub = true)
                    } else if (remaining.isEmpty() && st.isHost && !st.isDownloadingTrack) {
                        _jamState.value = st.copy(
                            members = remaining,
                            syncStatus = "Katılımcı ayrıldı • Oda (${st.roomDisplayCode}) açık, kodla katılınabilir"
                        )
                    } else {
                        _jamState.value = st.copy(members = remaining)
                    }
                }
            }

            // JAM_ASK|fromTag|jamId
            "JAM_ASK" -> {
                if (parts.size >= 3) {
                    val fromTag = parts[1].trim()
                    val msgJamId = parts[2].trim()
                    val st = _jamState.value
                    if ((st.isActive || st.isInviting) && st.jamId == msgJamId && fromTag.isNotBlank() && !sameUserTag(fromTag, myTagNow)) {
                        val (newMembers, _) = upsertMemberInList(st.members, fromTag, null)
                        _jamState.value = st.copy(isActive = true, isInviting = false, members = newMembers)
                        updateJamLocks(keepAwake = true)
                        if (!st.isDownloadingTrack) {
                            onRemoteJamAskRequest?.invoke(fromTag)
                        }
                    }
                }
            }

            // JAM_STATE|fromTag|jamId|isPlaying|posMs|ytId|trackTitle
            "JAM_STATE" -> {
                if (parts.size >= 7) {
                    val fromTag = parts[1].trim()
                    val msgJamId = parts[2].trim()
                    val st = _jamState.value
                    if ((!st.isActive && !st.isInviting) || st.jamId != msgJamId) return
                    if (fromTag.isBlank() || sameUserTag(fromTag, myTagNow)) return

                    val isPlay = parts[3] == "1"
                    val posMs = (parts[4].toLongOrNull() ?: 0L).coerceAtLeast(0L)
                    val ytId = parts[5].trim()
                    val title = parts.drop(6).joinToString("|").trim()
                    val recvNow = System.currentTimeMillis()

                    val (newMembers, _) = upsertMemberInList(st.members, fromTag, null)
                    lastStateSenderTag = fromTag
                    _jamState.value = st.copy(
                        isActive = true,
                        isInviting = false,
                        members = newMembers,
                        currentTrackTitle = title,
                        currentYtId = ytId,
                        isPlaying = isPlay,
                        positionMs = posMs
                    )
                    updateJamLocks(keepAwake = true)

                    if (title.isNotEmpty() || ytId.isNotEmpty()) {
                        onRemoteJamStateRequest?.invoke(title, ytId, isPlay, posMs, recvNow)
                    }
                }
            }

            // JAM_POS|fromTag|jamId|playFlag(-1=seek,0=pause,1=play)|posMs
            "JAM_POS" -> {
                if (parts.size >= 5) {
                    val fromTag = parts[1].trim()
                    val msgJamId = parts[2].trim()
                    val st = _jamState.value
                    if ((!st.isActive && !st.isInviting) || st.jamId != msgJamId) return
                    if (fromTag.isBlank() || sameUserTag(fromTag, myTagNow)) return

                    val playFlag = parts[3].toIntOrNull() ?: 0
                    val posMs = (parts[4].toLongOrNull() ?: 0L).coerceAtLeast(0L)
                    val recvNow = System.currentTimeMillis()

                    val (newMembers, _) = upsertMemberInList(st.members, fromTag, null)
                    lastStateSenderTag = fromTag
                    _jamState.value = st.copy(
                        isActive = true,
                        isInviting = false,
                        members = newMembers,
                        isPlaying = if (playFlag < 0) st.isPlaying else (playFlag == 1),
                        positionMs = posMs
                    )

                    onRemoteJamPosRequest?.invoke(playFlag, posMs, recvNow)
                }
            }
        }
    }

    private fun updateFriendTouch(tag: String, name: String) {
        val cur = _friends.value.toMutableList()
        val idx = cur.indexOfFirst { sameUserTag(it.tag, tag) }
        if (idx != -1) {
            val old = cur[idx]
            val updated = old.copy(
                tag = if (tag.isNotBlank()) tag else old.tag,
                name = if (name.isNotBlank()) name else old.name,
                isOnline = true,
                lastSeenTimestamp = System.currentTimeMillis()
            )
            cur[idx] = updated
            _friends.value = cur
            if (old.tag != updated.tag || old.name != updated.name) {
                saveFriendsToPrefs()
            }
        }
    }

    fun updateFriendIdentity(newTag: String, newName: String) {
        val cur = _friends.value.toMutableList()
        val idx = cur.indexOfFirst { sameUserTag(it.tag, newTag) }
        if (idx != -1) {
            val old = cur[idx]
            val resolvedName = newName.ifBlank { newTag.substringBefore("#", old.name) }
            if (old.name != resolvedName || old.tag != newTag) {
                cur[idx] = old.copy(name = resolvedName, tag = newTag)
                _friends.value = cur
                saveFriendsToPrefs()
            }
        }
    }

    private fun updateFriendStatus(tag: String, name: String, isOnline: Boolean, isPlaying: Boolean, currentTrack: String) {
        val cur = _friends.value.toMutableList()
        val idx = cur.indexOfFirst { sameUserTag(it.tag, tag) }
        if (idx != -1) {
            val old = cur[idx]
            val updated = old.copy(
                tag = if (isOnline && tag.isNotBlank()) tag else old.tag,
                name = if (name.isNotBlank()) name else old.name,
                isOnline = isOnline,
                isPlaying = isPlaying,
                currentTrack = currentTrack,
                lastSeenTimestamp = if (isOnline) System.currentTimeMillis() else old.lastSeenTimestamp
            )
            cur[idx] = updated
            _friends.value = cur
            if (old.tag != updated.tag || old.name != updated.name) {
                saveFriendsToPrefs()
            }
        }
    }

    // ==================== KULLANICI ARAMA & ARKADAŞ EKLEME ====================

    fun validateTargetTag(targetTag: String): Result<String> {
        val raw = targetTag.trim().removePrefix("@").trim()
        val targetId = extractTagId(raw)

        // Kullanıcı "#4770", "4770" veya "Selo#4770" yazmış olabilir
        val clean = if (targetId.isNotBlank() && !raw.contains("#")) {
            "#$targetId"
        } else {
            raw.replace(" ", "")
        }

        if (clean.isBlank() || (targetId.length < 3 && !clean.contains("#"))) {
            return Result.failure(Exception("Etiket '#' ve numara içermelidir (Örn: selo#4770 veya #4770)"))
        }
        if (sameUserTag(clean, _myTag.value)) {
            return Result.failure(Exception("Kendinize arkadaşlık isteği gönderemezsiniz!"))
        }
        if (_friends.value.any { sameUserTag(it.tag, clean) }) {
            return Result.failure(Exception("Bu kullanıcı zaten arkadaş listenizde!"))
        }
        return Result.success(clean)
    }

    suspend fun checkUserAndSendRequest(
        targetTag: String,
        jamPref: Int = SocialPreferences.DEFAULT_JAM_PREF
    ): Result<String> = withContext(Dispatchers.IO) {
        val clean = validateTargetTag(targetTag).getOrElse { return@withContext Result.failure(it) }
        val targetId = extractTagId(clean)

        ensureNetworkRunning()
        var waitConnectMs = 0
        while (!_isConnected.value && waitConnectMs < 3500) {
            delay(100)
            waitConnectMs += 100
        }
        if (!_isConnected.value) {
            return@withContext Result.failure(Exception("Ağ bağlantısı kurulamadı. İnterneti kontrol edip tekrar deneyin."))
        }

        val probeKey = targetId.ifBlank { tagToTopicKey(clean) }
        val regTopic = if (targetId.isNotBlank()) "seloplayer/reg/$targetId" else ""
        val queryDeferred = CompletableDeferred<String>()
        if (probeKey.isNotBlank()) {
            pendingUserQueries[probeKey] = queryDeferred
        }

        try {
            if (regTopic.isNotBlank()) {
                subscribeTopic(regTopic)
            }
            val pingPayload = "PING|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}"
            publishToPeerSync(clean, pingPayload)

            // Karşı taraf çevrimiçiyse veya kayıtlıysa güncel etiketini 850ms bekle
            val resolvedTag = withTimeoutOrNull(850) {
                queryDeferred.await()
            }

            val finalTargetTag = resolvedTag?.takeIf { it.isNotBlank() } ?: clean
            val finalTargetId = extractTagId(finalTargetTag).ifBlank { targetId }

            if (sameUserTag(finalTargetTag, _myTag.value)) {
                return@withContext Result.failure(Exception("Kendinize arkadaşlık isteği gönderemezsiniz!"))
            }
            if (_friends.value.any { sameUserTag(it.tag, finalTargetTag) }) {
                return@withContext Result.failure(Exception("Bu kullanıcı zaten arkadaş listenizde!"))
            }

            // İsteği anlık + ayrıştırılmış kalıcı posta kutusuna (req_<myId> + geriye dönük mbox) ilet
            val reqPayload = "REQ|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}"
            val myIdSafe = myFixedId.ifBlank { extractTagId(_myTag.value) }.ifBlank { "0" }
            val sentPeer = publishToPeerSync(finalTargetTag, reqPayload)
            var sentMbox = false
            if (finalTargetId.isNotBlank()) {
                val r1 = publishAll("seloplayer/mbox/$finalTargetId/req_$myIdSafe", reqPayload, retain = true)
                val r2 = publishAll("seloplayer/mbox/$finalTargetId", reqPayload, retain = true)
                sentMbox = r1 || r2
            }

            if (!sentPeer && !sentMbox) {
                return@withContext Result.failure(Exception("İstek gönderilemedi, ağ bağlantısı koptu."))
            }

            setFriendJamPref(finalTargetTag, jamPref)
            return@withContext Result.success("✓ İstek başarıyla gönderildi!")
        } finally {
            if (probeKey.isNotBlank()) {
                pendingUserQueries.remove(probeKey)
            }
            if (regTopic.isNotBlank()) {
                unsubscribeTopic(regTopic)
            }
        }
    }

    fun acceptFriendRequest(
        targetTag: String,
        jamPref: Int = SocialPreferences.DEFAULT_JAM_PREF
    ) {
        val req = _pendingRequests.value.firstOrNull { sameUserTag(it.tag, targetTag) } ?: return
        val cleanPref = SocialPreferences.normalizeJamPref(jamPref)
        synchronized(jamPrefsLock) {
            SocialPreferences.putJamPrefInMap(jamPrefsMap, req.tag, cleanPref)
        }

        val curF = _friends.value.toMutableList()
        if (curF.none { sameUserTag(it.tag, req.tag) }) {
            curF.add(
                FriendItem(
                    tag = req.tag,
                    name = req.name,
                    isOnline = true,
                    currentTrack = "Çevrimiçi",
                    lastSeenTimestamp = System.currentTimeMillis(),
                    jamPref = cleanPref
                )
            )
            _friends.value = curF
        }

        val curP = _pendingRequests.value.toMutableList()
        curP.removeAll { sameUserTag(it.tag, targetTag) }
        _pendingRequests.value = curP
        saveFriendsToPrefs()

        val payload = "ACC|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}"
        publishToPeer(req.tag, payload)
        val accId = extractTagId(req.tag)
        val myIdSafe = myFixedId.ifBlank { extractTagId(_myTag.value) }.ifBlank { "0" }
        if (accId.isNotBlank()) {
            scope.launch {
                publishAll("seloplayer/mbox/$accId/acc_$myIdSafe", payload, retain = true)
            }
        }
        sendPong(req.tag)
        sendPing(req.tag)
    }

    fun rejectFriendRequest(targetTag: String) {
        val curP = _pendingRequests.value.toMutableList()
        curP.removeAll { sameUserTag(it.tag, targetTag) }
        _pendingRequests.value = curP
        saveFriendsToPrefs()
    }

    fun removeFriend(targetTag: String) {
        val curF = _friends.value.toMutableList()
        curF.removeAll { sameUserTag(it.tag, targetTag) }
        _friends.value = curF
        synchronized(jamPrefsLock) {
            SocialPreferences.removeJamPrefFromMap(jamPrefsMap, targetTag)
        }
        saveFriendsToPrefs()
    }

    fun setFriendJamPref(targetTag: String, jamPref: Int): Int {
        val cleanPref = SocialPreferences.normalizeJamPref(jamPref)
        synchronized(jamPrefsLock) {
            SocialPreferences.putJamPrefInMap(jamPrefsMap, targetTag, cleanPref)
        }
        val curF = _friends.value.toMutableList()
        var updatedFriend = false
        for (i in curF.indices) {
            if (sameUserTag(curF[i].tag, targetTag)) {
                curF[i] = curF[i].copy(jamPref = cleanPref)
                updatedFriend = true
            }
        }
        if (updatedFriend) {
            _friends.value = curF
            saveFriendsToPrefs()
        } else {
            socialStore.setFriendJamPref(targetTag, cleanPref)
        }
        return cleanPref
    }

    fun getFriendJamPref(targetTag: String): Int {
        if (targetTag.isBlank()) return SocialPreferences.DEFAULT_JAM_PREF
        _friends.value.firstOrNull { sameUserTag(it.tag, targetTag) }?.let {
            return SocialPreferences.normalizeJamPref(it.jamPref)
        }
        return synchronized(jamPrefsLock) {
            SocialPreferences.getJamPrefFromMap(jamPrefsMap, targetTag, SocialPreferences.DEFAULT_JAM_PREF)
        }
    }

    fun getLegacyKeepDownloadsFallback(): Boolean? = socialStore.readLegacyKeepDownloadsIfSet()

    fun requestAllStatuses() {
        for (f in _friends.value) {
            sendPing(f.tag)
        }
    }

    private fun publishToPeerSync(peerTag: String, payload: String): Boolean {
        if (peerTag.isBlank()) return false
        var sentAny = false
        val peerId = extractTagId(peerTag)
        if (peerId.isNotBlank()) {
            if (publishAll("seloplayer/id/$peerId", payload, retain = false)) {
                sentAny = true
            }
        }
        val hashIdx = peerTag.indexOf('#')
        if (hashIdx != 0) {
            val key = tagToTopicKey(peerTag)
            if (key.isNotBlank()) {
                if (publishAll("seloplayer/u/$key", payload, retain = false)) {
                    sentAny = true
                }
            }
        }
        return sentAny
    }

    private fun publishToPeer(peerTag: String, payload: String) {
        if (peerTag.isBlank()) return
        scope.launch {
            publishToPeerSync(peerTag, payload)
        }
    }

    private fun publishToRoom(jamId: String, payload: String) {
        if (jamId.isBlank()) return
        val rTopic = roomTopic(jamId)
        scope.launch {
            publishAll(rTopic, payload, retain = false)
        }
    }

    private fun sendPing(targetTag: String) {
        val payload = "PING|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}"
        publishToPeer(targetTag, payload)
    }

    private fun sendPong(targetTag: String) {
        val trackClean = if (localIsPlaying) sanitizeField(localTrackTitle) else ""
        val payload = "PONG|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}|${if (localIsPlaying) 1 else 0}|$trackClean"
        publishToPeer(targetTag, payload)
    }

    // Yalnızca arkadaş durum kartını günceller; ASLA Jam yayını tetiklemez (pos=0 sıfırlama hatasını kökten önler!)
    fun updateLocalPlaybackState(isPlaying: Boolean, trackTitle: String) {
        localIsPlaying = isPlaying
        localTrackTitle = trackTitle
        for (f in _friends.value) {
            sendPong(f.tag)
        }
    }

    // ==================== SINIRSIZ KİŞİLİK JAM KONTROLLERİ ====================

    private fun ensureNetworkRunning() {
        if (!isRunning) {
            startDualBrokerNetwork()
            startKeepAliveAndTimeoutLoop()
        }
    }

    private fun publishRoomJoinAndAsk(jamId: String, includeAsk: Boolean) {
        if (jamId.isBlank()) return
        val topic = roomTopic(jamId)
        val myTagClean = sanitizeField(_myTag.value)
        val myNameClean = sanitizeField(_myName.value)
        publishAll(topic, "JAM_JOIN|$myTagClean|$myNameClean|$jamId", retain = false)
        if (includeAsk) {
            publishAll(topic, "JAM_ASK|$myTagClean|$jamId", retain = false)
        }
    }

    private fun reannounceActiveJamRoom() {
        val st = _jamState.value
        if ((!st.isActive && !st.isInviting) || st.jamId.isBlank()) return
        subscribeTopic(roomTopic(st.jamId))
        publishRoomJoinAndAsk(st.jamId, includeAsk = !st.isHost && !st.isDownloadingTrack)
    }

    fun createJamRoom(): String {
        val cur = _jamState.value
        if (cur.isActive && cur.jamId.isNotBlank()) {
            return cur.jamId
        }
        if (cur.isInviting && cur.jamId.isNotBlank()) {
            val disp = FriendsProtocol.formatRoomDisplayCode(cur.jamId)
            _jamState.value = cur.copy(
                isActive = true,
                isInviting = false,
                isHost = true,
                syncStatus = "Oda açıldı ($disp) • Kodu arkadaşınla paylaş"
            )
            updateJamLocks(keepAwake = true)
            scope.launch {
                subscribeTopic(roomTopic(cur.jamId))
                publishRoomJoinAndAsk(cur.jamId, includeAsk = false)
            }
            return cur.jamId
        }

        val newId = FriendsProtocol.normalizeRoomCode(FriendsProtocol.generateRoomCode())
        val disp = FriendsProtocol.formatRoomDisplayCode(newId)

        _jamState.value = JamRoomState(
            isActive = true,
            isInviting = false,
            isHost = true,
            jamId = newId,
            members = emptyList(),
            syncStatus = "Oda oluşturuldu ($disp) • Kodu arkadaşınla paylaş"
        )
        updateJamLocks(keepAwake = true)

        scope.launch {
            ensureNetworkRunning()
            subscribeTopic(roomTopic(newId))
            delay(120)
            publishRoomJoinAndAsk(newId, includeAsk = false)
        }
        return newId
    }

    fun joinJamRoomByCode(rawCode: String): Boolean {
        val norm = FriendsProtocol.normalizeRoomCode(rawCode)
        if (norm.isEmpty()) return false
        val disp = FriendsProtocol.formatRoomDisplayCode(norm)
        val cur = _jamState.value

        if ((cur.isActive || cur.isInviting) && cur.jamId == norm) {
            scope.launch {
                ensureNetworkRunning()
                subscribeTopic(roomTopic(norm))
                delay(120)
                publishRoomJoinAndAsk(norm, includeAsk = !cur.isHost)
            }
            return true
        }

        if ((cur.isActive || cur.isInviting) && cur.jamId.isNotBlank()) {
            leaveJamRoom()
        }

        lastStateSenderTag = ""
        _jamState.value = JamRoomState(
            isActive = true,
            isInviting = false,
            isHost = false,
            hasIncomingInvite = false,
            jamId = norm,
            members = emptyList(),
            syncStatus = "$disp odasına bağlanılıyor..."
        )
        updateJamLocks(keepAwake = true)

        scope.launch {
            ensureNetworkRunning()
            subscribeTopic(roomTopic(norm))
            delay(150)
            publishRoomJoinAndAsk(norm, includeAsk = true)

            delay(750)
            val cur1 = _jamState.value
            if (cur1.isActive && cur1.jamId == norm &&
                (cur1.members.isEmpty() || (cur1.currentTrackTitle.isBlank() && !cur1.isDownloadingTrack))) {
                subscribeTopic(roomTopic(norm))
                publishRoomJoinAndAsk(norm, includeAsk = true)
            }

            delay(850)
            val cur2 = _jamState.value
            if (cur2.isActive && cur2.jamId == norm &&
                (cur2.members.isEmpty() || (cur2.currentTrackTitle.isBlank() && !cur2.isDownloadingTrack))) {
                publishRoomJoinAndAsk(norm, includeAsk = true)
            }
        }
        return true
    }

    fun inviteFriendToJam(friendTag: String, friendName: String = "") {
        if (friendTag.isBlank() || sameUserTag(friendTag, _myTag.value)) return
        val cur = _jamState.value
        if (cur.members.any { sameUserTag(it.tag, friendTag) }) return

        val displayName = friendName.ifBlank {
            _friends.value.firstOrNull { sameUserTag(it.tag, friendTag) }?.name ?: friendTag
        }

        var needsRoomSubscribe = false
        val activeJamId = if ((cur.isActive || cur.isInviting) && cur.jamId.isNotBlank()) {
            cur.jamId
        } else {
            needsRoomSubscribe = true
            FriendsProtocol.normalizeRoomCode(FriendsProtocol.generateRoomCode())
        }

        inviteSentAtMs = System.currentTimeMillis()
        val wasActive = cur.isActive && cur.jamId.isNotBlank()
        val keepOrBecomeHost = if (wasActive || cur.isInviting) cur.isHost else true
        _jamState.value = cur.copy(
            isActive = wasActive,
            isInviting = !wasActive,
            isHost = keepOrBecomeHost,
            jamId = activeJamId,
            outgoingInviteCount = cur.outgoingInviteCount + 1,
            lastInvitedTag = friendTag,
            lastInvitedName = displayName,
            syncStatus = if (wasActive) "$displayName odaya davet edildi • Canlı senkron aktif"
                         else "Davet gönderildi • Katılımcıların kabul etmesi bekleniyor..."
        )
        updateJamLocks(keepAwake = true)

        val payload = "JAM_INV|${sanitizeField(_myTag.value)}|${sanitizeField(_myName.value)}|$activeJamId"
        scope.launch {
            if (needsRoomSubscribe) {
                subscribeTopic(roomTopic(activeJamId))
                delay(100)
            }
            sendPing(friendTag)
            publishToPeerSync(friendTag, payload)
        }
    }

    fun acceptJamInvite() {
        val st = _jamState.value
        if (!st.hasIncomingInvite || st.inviterTag.isBlank() || st.pendingJamId.isBlank()) return

        val inviterTag = st.inviterTag
        val inviterName = st.inviterName.ifBlank { inviterTag }
        val targetJamId = st.pendingJamId

        if ((st.isActive || st.isInviting) && st.jamId.isNotBlank() && st.jamId != targetJamId) {
            leaveJamRoom()
        }

        lastStateSenderTag = inviterTag
        _jamState.value = JamRoomState(
            isActive = true,
            isInviting = false,
            isHost = false,
            hasIncomingInvite = false,
            jamId = targetJamId,
            members = listOf(JamMember(inviterTag, inviterName)),
            syncStatus = "Odaya bağlanıldı • Canlı yayın senkronize ediliyor..."
        )
        updateJamLocks(keepAwake = true)

        val myTagClean = sanitizeField(_myTag.value)
        val myNameClean = sanitizeField(_myName.value)
        val joinPayload = "JAM_JOIN|$myTagClean|$myNameClean|$targetJamId"
        val askPayload = "JAM_ASK|$myTagClean|$targetJamId"

        scope.launch {
            subscribeTopic(roomTopic(targetJamId))
            delay(180)
            publishToPeerSync(inviterTag, joinPayload)
            publishAll(roomTopic(targetJamId), joinPayload, retain = false)
            publishToPeerSync(inviterTag, askPayload)
            publishAll(roomTopic(targetJamId), askPayload, retain = false)

            // Paket kaybına karşı kendi kendini onaran otomatik durum sorgusu
            delay(750)
            val cur1 = _jamState.value
            if ((cur1.isActive || cur1.isInviting) && cur1.jamId == targetJamId && cur1.currentTrackTitle.isBlank() && !cur1.isDownloadingTrack) {
                requestJamPartnerState()
            }
            delay(1300)
            val cur2 = _jamState.value
            if ((cur2.isActive || cur2.isInviting) && cur2.jamId == targetJamId && cur2.currentTrackTitle.isBlank() && !cur2.isDownloadingTrack) {
                requestJamPartnerState()
            }
        }
    }

    fun rejectJamInvite() {
        val st = _jamState.value
        if (!st.hasIncomingInvite) return

        val inviterTag = st.inviterTag
        val pJamId = st.pendingJamId
        _jamState.value = st.copy(hasIncomingInvite = false, inviterTag = "", inviterName = "", pendingJamId = "")

        if (inviterTag.isNotBlank() && pJamId.isNotBlank()) {
            publishToPeer(inviterTag, "JAM_REJ|${sanitizeField(_myTag.value)}|$pJamId")
        }
    }

    private fun sendJamLeaveSync(st: JamRoomState, myTagRaw: String) {
        val oldJamId = st.jamId
        if (oldJamId.isBlank()) return
        val leavePayload = "JAM_LEAVE|${sanitizeField(myTagRaw)}|$oldJamId"
        publishAll(roomTopic(oldJamId), leavePayload, retain = false)
        for (m in st.members) {
            publishToPeerSync(m.tag, leavePayload)
        }
        if (st.isInviting && st.lastInvitedTag.isNotBlank()) {
            publishToPeerSync(st.lastInvitedTag, leavePayload)
        }
        unsubscribeTopic(roomTopic(oldJamId))
    }

    fun leaveJamRoom() {
        val st = _jamState.value
        if (!st.isActive && !st.isInviting) return
        val myTagSnap = _myTag.value
        resetJamRoomInternal(unsub = false)
        scope.launch {
            sendJamLeaveSync(st, myTagSnap)
        }
    }

    private fun buildStatePayload(jamId: String, title: String, ytId: String, isPlaying: Boolean, posMs: Long): String =
        FriendsProtocol.buildJamStatePayload(_myTag.value, jamId, title, ytId, isPlaying, posMs)

    fun broadcastJamState(title: String, ytId: String, isPlaying: Boolean, posMs: Long) {
        val st = _jamState.value
        if ((!st.isActive && !st.isInviting) || st.jamId.isBlank()) return
        _jamState.value = st.copy(
            currentTrackTitle = title,
            currentYtId = ytId,
            isPlaying = isPlaying,
            positionMs = posMs.coerceAtLeast(0L),
            syncStatus = if (isPlaying) "✓ Canlı milisaniye senkronize" else "⏸ Ortak duraklatıldı",
            isDownloadingTrack = false
        )
        val payload = buildStatePayload(st.jamId, title, ytId, isPlaying, posMs)
        publishToRoom(st.jamId, payload)
        for (m in st.members) {
            publishToPeer(m.tag, payload)
        }
    }

    fun sendJamStateToPeer(targetTag: String, title: String, ytId: String, isPlaying: Boolean, posMs: Long) {
        val st = _jamState.value
        if ((!st.isActive && !st.isInviting) || st.jamId.isBlank() || targetTag.isBlank()) return
        val payload = buildStatePayload(st.jamId, title, ytId, isPlaying, posMs)
        publishToPeer(targetTag, payload)
        publishToRoom(st.jamId, payload)
    }

    fun broadcastJamPos(playFlag: Int, posMs: Long) {
        val st = _jamState.value
        if ((!st.isActive && !st.isInviting) || st.jamId.isBlank()) return
        val safePos = posMs.coerceAtLeast(0L)
        if (playFlag == 0) {
            _jamState.value = st.copy(isPlaying = false, positionMs = safePos, syncStatus = "⏸ Ortak duraklatıldı")
        } else if (playFlag == 1) {
            _jamState.value = st.copy(isPlaying = true, positionMs = safePos, syncStatus = "✓ Canlı milisaniye senkronize")
        } else {
            _jamState.value = st.copy(positionMs = safePos)
        }
        val payload = FriendsProtocol.buildJamPosPayload(_myTag.value, st.jamId, playFlag, safePos)
        publishToRoom(st.jamId, payload)
        for (m in st.members) {
            publishToPeer(m.tag, payload)
        }
    }

    fun requestJamPartnerState() {
        val st = _jamState.value
        if ((!st.isActive && !st.isInviting) || st.jamId.isBlank()) return
        val payload = "JAM_ASK|${sanitizeField(_myTag.value)}|${st.jamId}"
        val preferred = lastStateSenderTag.takeIf { s -> s.isNotBlank() && st.members.any { sameUserTag(it.tag, s) } }
            ?: st.members.firstOrNull()?.tag
        if (!preferred.isNullOrBlank()) {
            publishToPeer(preferred, payload)
        }
        publishToRoom(st.jamId, payload)
    }

    fun onDestroy() {
        val jamSnap = _jamState.value
        val myTagSnap = _myTag.value
        val friendsSnap = _friends.value
        if (jamSnap.isActive || jamSnap.isInviting) {
            resetJamRoomInternal(unsub = false)
        } else {
            updateJamLocks(keepAwake = false)
        }
        isRunning = false

        Thread({
            try {
                if ((jamSnap.isActive || jamSnap.isInviting) && jamSnap.jamId.isNotBlank()) {
                    sendJamLeaveSync(jamSnap, myTagSnap)
                }
                val byePayload = "BYE|${sanitizeField(myTagSnap)}"
                for (f in friendsSnap) {
                    publishToPeerSync(f.tag, byePayload)
                }
            } catch (_: Exception) {
            } finally {
                for (b in brokers) {
                    b.connected = false
                    try { b.socket?.close() } catch (_: Exception) {}
                }
            }
        }, "aurns-friends-shutdown").apply {
            isDaemon = true
            start()
        }
    }

    // ==================== HAM MQTT 3.1.1 PAKET KODLAYICILARI ====================

    private fun nextPacketId(): Int {
        val v = packetIdGen.getAndIncrement() and 0xFFFF
        return if (v == 0) 1 else v
    }

    private fun writeMqttPacket(out: OutputStream?, pkt: ByteArray?): Boolean {
        if (out == null || pkt == null) return false
        return try {
            synchronized(out) {
                out.write(pkt)
                out.flush()
            }
            true
        } catch (_: Exception) {
            false
        }
    }

    private fun sendMqttConnect(out: OutputStream?, clientId: String) {
        writeMqttPacket(out, FriendsProtocol.encodeMqttConnect(clientId))
    }

    private fun sendMqttSubscribe(out: OutputStream?, topic: String): Boolean {
        return if (topic.isBlank()) false
        else writeMqttPacket(out, FriendsProtocol.encodeMqttSubscribe(nextPacketId(), topic))
    }

    private fun sendMqttUnsubscribe(out: OutputStream?, topic: String) {
        if (topic.isBlank()) return
        writeMqttPacket(out, FriendsProtocol.encodeMqttUnsubscribe(nextPacketId(), topic))
    }

    private fun sendMqttPublish(out: OutputStream?, topic: String, payload: String, retain: Boolean = false): Boolean {
        return if (topic.isBlank()) false
        else writeMqttPacket(out, FriendsProtocol.encodeMqttPublish(topic, payload, retain))
    }

    // ==================== CİHAZ SENKRONİZASYONU (PC ↔ TELEFON KALICI BAĞLANTI) ====================

    private fun mySyncDeviceId(): String {
        val id = myFixedId.ifBlank { extractTagId(_myTag.value) }.ifBlank { "0001" }
        return "mob_$id"
    }

    fun normalizeDeviceSyncCode(raw: String): String? = FriendsProtocol.normalizeDeviceSyncCode(raw)

    fun generateAndPairDeviceSync(): String {
        val code = FriendsProtocol.generateDeviceSyncCode()
        pairDeviceSync(code)
        return code
    }

    fun pairDeviceSync(rawCode: String): Boolean {
        val norm = FriendsProtocol.normalizeDeviceSyncCode(rawCode) ?: return false
        val oldCode = _deviceSyncState.value.syncCode
        val sameCode = oldCode.equals(norm, ignoreCase = true)
        if (oldCode.isNotBlank() && !sameCode) {
            clearPublishedFullChunksAsync(oldCode)
            unsubscribeTopic(FriendsProtocol.deviceSyncWildcardTopic(oldCode))
            unsubscribeTopic(FriendsProtocol.deviceSyncFullWildcardTopic(oldCode))
        }
        val autoDl = _deviceSyncState.value.autoDownload
        synchronized(syncLock) {
            if (!sameCode) {
                syncPairedAtSec = System.currentTimeMillis() / 1000L
                syncInitialEnabled = false
                syncPublishedFullChunks = 0
                syncOutLog.clear()
                syncSeenYtIds.clear()
                syncLastFullItems.clear()
                lastPeerSyncTopic = ""
                lastPeerSyncPayload = ""
            }
        }
        _deviceSyncState.value = DeviceSyncState(
            syncCode = norm,
            autoDownload = autoDl,
            partnerLabel = if (sameCode) _deviceSyncState.value.partnerLabel else ""
        )
        saveDeviceSyncToPrefs()
        val subTopic = FriendsProtocol.deviceSyncWildcardTopic(norm)
        subscribedTopics.add(subTopic)
        scope.launch {
            subscribeTopic(subTopic)
            publishMyDeviceSyncFeedSync()
        }
        return true
    }

    fun enableInitialLibrarySync(tracks: List<Track>): Int {
        val code = _deviceSyncState.value.syncCode
        if (code.isBlank()) return 0
        val wireItems = tracks.mapNotNull { t ->
            val cleanTitle = t.title.trim()
            if (cleanTitle.isEmpty()) return@mapNotNull null
            val ytId = MusicScanner.extractYouTubeId(t.path)
                ?: MusicScanner.extractYouTubeId(t.title)
                ?: ""
            FriendsProtocol.DeviceSyncFullItem(ytId = ytId, title = cleanTitle)
        }
        synchronized(syncLock) {
            syncInitialEnabled = true
            syncLastFullItems.clear()
            syncLastFullItems.addAll(wireItems)
        }
        saveDeviceSyncToPrefs()
        val fullSub = FriendsProtocol.deviceSyncFullWildcardTopic(code)
        subscribedTopics.add(fullSub)
        scope.launch {
            subscribeTopic(fullSub)
            publishMyFullLibraryChunksSync()
        }
        return wireItems.size
    }

    private fun clearPublishedFullChunksAsync(code: String) {
        val prevChunks = synchronized(syncLock) { syncPublishedFullChunks }
        if (code.isBlank() || prevChunks <= 0) return
        val devId = mySyncDeviceId()
        scope.launch {
            for (c in 0 until prevChunks.coerceAtMost(32)) {
                publishAll(FriendsProtocol.deviceSyncFullChunkTopic(code, devId, c), "", retain = true)
            }
        }
    }

    private fun publishMyFullLibraryChunksSync() {
        val code = _deviceSyncState.value.syncCode
        if (code.isBlank()) return
        val (enabled, itemsSnap, prevChunks) = synchronized(syncLock) {
            Triple(syncInitialEnabled, syncLastFullItems.toList(), syncPublishedFullChunks)
        }
        if (!enabled || itemsSnap.isEmpty()) return
        val devId = mySyncDeviceId()
        val payloads = FriendsProtocol.encodeDeviceSyncFullChunks(
            devId = devId,
            platform = "MOB",
            displayName = _myName.value.ifBlank { "Telefon" },
            items = itemsSnap
        )
        for (i in payloads.indices) {
            publishAll(FriendsProtocol.deviceSyncFullChunkTopic(code, devId, i), payloads[i], retain = true)
        }
        for (c in payloads.size until prevChunks.coerceAtMost(32)) {
            publishAll(FriendsProtocol.deviceSyncFullChunkTopic(code, devId, c), "", retain = true)
        }
        synchronized(syncLock) { syncPublishedFullChunks = payloads.size }
        saveDeviceSyncToPrefs()
    }

    fun unpairDeviceSync() {
        val oldCode = _deviceSyncState.value.syncCode
        if (oldCode.isNotBlank()) {
            clearPublishedFullChunksAsync(oldCode)
            unsubscribeTopic(FriendsProtocol.deviceSyncWildcardTopic(oldCode))
            unsubscribeTopic(FriendsProtocol.deviceSyncFullWildcardTopic(oldCode))
        }
        synchronized(syncLock) {
            syncPairedAtSec = 0L
            syncInitialEnabled = false
            syncPublishedFullChunks = 0
            syncOutLog.clear()
            syncSeenYtIds.clear()
            syncLastFullItems.clear()
            lastPeerSyncTopic = ""
            lastPeerSyncPayload = ""
        }
        _deviceSyncState.value = DeviceSyncState(
            syncCode = "",
            autoDownload = _deviceSyncState.value.autoDownload,
            partnerLabel = ""
        )
        saveDeviceSyncToPrefs()
    }

    fun setDeviceSyncAutoDownload(enabled: Boolean) {
        val cur = _deviceSyncState.value
        if (cur.autoDownload == enabled) return
        _deviceSyncState.value = cur.copy(autoDownload = enabled)
        saveDeviceSyncToPrefs()
        if (enabled && cur.isPaired && lastPeerSyncTopic.isNotBlank() && lastPeerSyncPayload.isNotBlank()) {
            val t = lastPeerSyncTopic
            val p = lastPeerSyncPayload
            scope.launch { handleDeviceSyncMessage(t, p) }
        }
    }

    fun isSyncReceivedYtId(ytId: String): Boolean {
        if (ytId.length != 11) return false
        return synchronized(syncLock) { syncSeenYtIds.any { it.equals(ytId, ignoreCase = true) } }
    }

    fun notifyLocalDownloadForSync(ytId: String, title: String) {
        val code = _deviceSyncState.value.syncCode
        if (code.isBlank() || ytId.length != 11) return
        synchronized(syncLock) {
            if (syncSeenYtIds.any { it.equals(ytId, ignoreCase = true) }) return
            syncOutLog.removeAll { it.ytId.equals(ytId, ignoreCase = true) }
            while (syncOutLog.size >= 14) syncOutLog.removeAt(0)
            syncOutLog.add(
                FriendsProtocol.DeviceSyncWireEntry(
                    tsSec = System.currentTimeMillis() / 1000L,
                    ytId = ytId,
                    title = FriendsProtocol.sanitizeSyncField(title.ifBlank { ytId }, 40)
                )
            )
        }
        saveDeviceSyncToPrefs()
        scope.launch { publishMyDeviceSyncFeedSync() }
    }

    private fun publishMyDeviceSyncFeedSync() {
        val code = _deviceSyncState.value.syncCode
        if (code.isBlank()) return
        val devId = mySyncDeviceId()
        val entriesSnap = synchronized(syncLock) { syncOutLog.toList() }
        val payload = FriendsProtocol.encodeDeviceSyncPayload(
            devId = devId,
            platform = "MOB",
            displayName = _myName.value.ifBlank { "Telefon" },
            entries = entriesSnap
        )
        publishAll(FriendsProtocol.deviceSyncPublishTopic(code, devId), payload, retain = true)
    }

    private fun handleDeviceSyncMessage(topic: String, payload: String) {
        val state = _deviceSyncState.value
        val myDev = mySyncDeviceId()

        // 1. İlk eşleştirme mevcut tam liste dilimleri (DFULL1)
        if (payload.startsWith("DFULL1|")) {
            val initEnabled = synchronized(syncLock) { syncInitialEnabled }
            if (!initEnabled) return
            val full = FriendsProtocol.parseDeviceSyncFullMessage(state.syncCode, topic, payload) ?: return
            if (full.senderDevId == myDev) return
            if (state.partnerLabel != full.partnerLabel) {
                _deviceSyncState.value = _deviceSyncState.value.copy(partnerLabel = full.partnerLabel)
                saveDeviceSyncToPrefs()
            }
            if (!_deviceSyncState.value.autoDownload || full.items.isEmpty()) return

            val toDownload = ArrayList<Pair<String, String>>()
            var seenChanged = false
            synchronized(syncLock) {
                for (item in full.items) {
                    if (item.ytId.length == 11) {
                        if (syncSeenYtIds.any { it.equals(item.ytId, ignoreCase = true) }) continue
                        while (syncSeenYtIds.size >= 512) {
                            val first = syncSeenYtIds.firstOrNull() ?: break
                            syncSeenYtIds.remove(first)
                        }
                        syncSeenYtIds.add(item.ytId)
                        seenChanged = true
                        toDownload.add(Pair(item.ytId, item.title))
                    } else if (item.title.isNotBlank()) {
                        toDownload.add(Pair("", item.title))
                    }
                }
            }
            if (seenChanged) saveDeviceSyncToPrefs()
            if (toDownload.isNotEmpty()) {
                onDeviceSyncTracksReceived?.invoke(toDownload)
            }
            return
        }

        // 2. Artımlı yeni indirme akışı (DSYNC1)
        val parsed = FriendsProtocol.parseDeviceSyncMessage(state.syncCode, topic, payload) ?: return
        if (parsed.senderDevId == myDev) return // Kendi retained yayınımız

        lastPeerSyncTopic = topic
        lastPeerSyncPayload = payload

        if (state.partnerLabel != parsed.partnerLabel) {
            _deviceSyncState.value = _deviceSyncState.value.copy(partnerLabel = parsed.partnerLabel)
            saveDeviceSyncToPrefs()
        }

        if (!_deviceSyncState.value.autoDownload || parsed.entries.isEmpty()) return

        val toDownload = ArrayList<Pair<String, String>>()
        var seenChanged = false
        synchronized(syncLock) {
            for (entry in parsed.entries) {
                if (syncPairedAtSec > 0L && entry.tsSec < syncPairedAtSec - 120L) continue
                if (syncSeenYtIds.any { it.equals(entry.ytId, ignoreCase = true) }) continue

                while (syncSeenYtIds.size >= 512) {
                    val first = syncSeenYtIds.firstOrNull() ?: break
                    syncSeenYtIds.remove(first)
                }
                syncSeenYtIds.add(entry.ytId)
                seenChanged = true
                toDownload.add(Pair(entry.ytId, entry.title))
            }
        }
        if (seenChanged) saveDeviceSyncToPrefs()
        if (toDownload.isNotEmpty()) {
            onDeviceSyncTracksReceived?.invoke(toDownload)
        }
    }

    private fun loadDeviceSyncFromPrefs() {
        val code = prefs.getString("dsync_code", "")?.trim().orEmpty()
        val autoDl = prefs.getBoolean("dsync_auto_dl", true)
        val peer = prefs.getString("dsync_peer", "")?.trim().orEmpty()
        val pairedAt = prefs.getLong("dsync_paired_at", 0L)
        val initEnabled = prefs.getBoolean("dsync_initial_sync", false)
        val fullChunks = prefs.getInt("dsync_full_chunks", 0)
        synchronized(syncLock) {
            syncPairedAtSec = pairedAt
            syncInitialEnabled = if (code.isNotBlank()) initEnabled else false
            syncPublishedFullChunks = if (code.isNotBlank()) fullChunks else 0
            syncOutLog.clear()
            syncSeenYtIds.clear()
            if (code.isNotBlank()) {
                val outRaw = prefs.getString("dsync_out", "").orEmpty()
                if (outRaw.isNotBlank()) {
                    for (line in outRaw.split('\n')) {
                        val p = line.split('\t', limit = 3)
                        if (p.size == 3 && p[1].length == 11) {
                            syncOutLog.add(FriendsProtocol.DeviceSyncWireEntry(p[0].toLongOrNull() ?: 0L, p[1], p[2]))
                        }
                    }
                }
                val seenRaw = prefs.getString("dsync_seen", "").orEmpty()
                if (seenRaw.isNotBlank()) {
                    seenRaw.split(',').filter { it.length == 11 }.forEach { syncSeenYtIds.add(it) }
                }
            }
        }
        _deviceSyncState.value = DeviceSyncState(
            syncCode = code,
            autoDownload = autoDl,
            partnerLabel = if (code.isNotBlank()) peer else ""
        )
        if (code.isNotBlank()) {
            subscribedTopics.add(FriendsProtocol.deviceSyncWildcardTopic(code))
            if (initEnabled) {
                subscribedTopics.add(FriendsProtocol.deviceSyncFullWildcardTopic(code))
            }
        }
    }

    private fun saveDeviceSyncToPrefs() {
        val st = _deviceSyncState.value
        val (outStr, seenStr, pairedAt, initEnabled, fullChunks) = synchronized(syncLock) {
            listOf(
                syncOutLog.joinToString("\n") { "${it.tsSec}\t${it.ytId}\t${it.title}" },
                syncSeenYtIds.joinToString(","),
                syncPairedAtSec,
                syncInitialEnabled,
                syncPublishedFullChunks
            )
        }
        prefs.edit()
            .putString("dsync_code", st.syncCode)
            .putBoolean("dsync_auto_dl", st.autoDownload)
            .putString("dsync_peer", st.partnerLabel)
            .putLong("dsync_paired_at", pairedAt as Long)
            .putBoolean("dsync_initial_sync", initEnabled as Boolean)
            .putInt("dsync_full_chunks", fullChunks as Int)
            .putString("dsync_out", outStr as String)
            .putString("dsync_seen", seenStr as String)
            .apply()
    }
}
