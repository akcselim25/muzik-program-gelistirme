package com.aurns.player

import android.Manifest
import android.content.ClipData
import android.content.ClipboardManager
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.os.Build
import android.os.Bundle
import android.provider.DocumentsContract
import android.provider.MediaStore
import android.provider.Settings
import android.widget.Toast
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.IntentSenderRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.core.content.ContextCompat
import androidx.core.content.FileProvider
import androidx.core.view.WindowCompat
import androidx.lifecycle.lifecycleScope
import androidx.media3.common.MediaItem
import androidx.media3.common.MediaMetadata
import androidx.media3.common.Player
import androidx.media3.session.MediaController
import androidx.media3.session.SessionToken
import com.aurns.player.data.LocalLibraryCandidate
import com.aurns.player.data.MusicScanner
import com.aurns.player.data.ParsedJsonPlaylist
import com.aurns.player.data.PlaylistJsonImporter
import com.aurns.player.data.Track
import com.aurns.player.data.TrackMatchInput
import com.aurns.player.data.UserPlaylist
import com.aurns.player.data.UserPlaylistStore
import com.aurns.player.downloader.AudioDownloadManager
import com.aurns.player.downloader.DownloadNotificationHelper
import com.aurns.player.downloader.InnertubeResolver
import com.aurns.player.downloader.SearchResult
import com.aurns.player.downloader.SpotifyPlaylistData
import com.aurns.player.friends.FriendsManager
import com.aurns.player.service.PlaybackService
import com.aurns.player.service.StreamPlaybackHeaders
import com.aurns.player.ui.theme.AurnsTheme
import com.google.common.util.concurrent.ListenableFuture
import com.google.common.util.concurrent.MoreExecutors
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import java.io.File
import kotlin.math.abs
import org.json.JSONArray
import org.json.JSONObject
import android.os.Environment

private const val APK_RELEASE_LATEST_URL = "https://aurns.pages.dev/Aurns.apk"
private const val APK_RELEASE_FALLBACK_URL = "https://aurns.akcselim525.workers.dev/Aurns.apk"

class MainActivity : ComponentActivity() {

    private lateinit var downloadManager: AudioDownloadManager
    private lateinit var friendsManager: FriendsManager
    private var controllerFuture: ListenableFuture<MediaController>? = null
    private var mediaController: MediaController? = null
    private var pendingControllerAction: (() -> Unit)? = null

    private val playerPrefs by lazy { getSharedPreferences("aurns_player_prefs", Context.MODE_PRIVATE) }

    // Parça Listesi ve Kalıcı Oynatıcı Durumları (Windows src/main.c ile %100 birebir)
    private val tracks = mutableStateListOf<Track>()
    private var userPlaylists by mutableStateOf<List<UserPlaylist>>(emptyList())
    private var activePlaylistId by mutableStateOf<String?>(null)
    private val hiddenTrackIds = HashSet<Long>()
    private var currentTrackIndex by mutableIntStateOf(-1)
    private var activeOnlineTrack by mutableStateOf<Track?>(null)
    private var loadingStreamVideoId by mutableStateOf<String?>(null)
    private var onlineSearchQueue: List<SearchResult> = emptyList()
    private var streamResolveJob: Job? = null
    private var lastOnlinePositionMs = 0L
    private var isRecoveringOnlineStream = false
    private var isPlaying by mutableStateOf(false)
    private var isShuffle by mutableStateOf(false)
    // 0 = Kapalı, 1 = Tümünü Tekrarla, 2 = Tek Parça Tekrarla
    private var repeatMode by mutableIntStateOf(0)
    private var isMuted by mutableStateOf(false)
    private var isLightTheme by mutableStateOf(false)
    private var customFolderUri by mutableStateOf<String?>(null)
    private var jamKeepDownloads by mutableStateOf(false)
    private var jamSessionPrefOverride by mutableIntStateOf(-1)
    private var jamSessionAskShown = false
    private var pendingJamRuntimeAskTitle by mutableStateOf<String?>(null)
    private var pendingJsonImportChoices by mutableStateOf<List<ParsedJsonPlaylist>?>(null)

    // Sadece ilerleme çubuğunu izole güncelleyen akışlar (60 FPS, sıfır liste recomposition)
    private val currentPositionFlow = MutableStateFlow(0)
    private val durationFlow = MutableStateFlow(0)

    // Canlı Jam Eksik Parça Otomatik İndirme & Canlı Milisaniye Yakalama (Seek-to-Live)
    private var jamAutoDlJob: Job? = null
    private var jamWantTitle: String = ""
    private var jamWantYtId: String = ""
    private var jamWantBaseMs: Long = 0L
    private var jamWantRecvTimeMs: Long = 0L
    private var jamWantPlaying: Boolean = true
    private val jamTempDownloadedIds = LinkedHashSet<Long>()

    // Paylaşılan Akıllı Liste (.m3u8 / .m3u / .aurns) Arka Plan Kuyruğu
    private var playlistImportJob: Job? = null
    private var playlistPersistJob: Job? = null
    private val playlistPersistLock = Any()
    private var pendingDeleteTrackId: Long = -1L
    private var pendingApkInstallFile: File? = null

    private val progressHandler = android.os.Handler(android.os.Looper.getMainLooper())
    private val progressRunnable = object : Runnable {
        override fun run() {
            val controller = mediaController
            if (controller != null) {
                val posMs = controller.currentPosition.coerceAtLeast(0L)
                if (activeOnlineTrack != null && posMs > 0L) {
                    lastOnlinePositionMs = posMs
                }
                currentPositionFlow.value = (posMs / 1000L).toInt()
                durationFlow.value = if (controller.duration > 0) (controller.duration / 1000L).toInt() else 0
                if (controller.isPlaying || isPlaying) {
                    progressHandler.postDelayed(this, 500L)
                }
            }
        }
    }

    private val permissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestMultiplePermissions()
    ) { permissions ->
        if (permissions.values.any { it }) {
            refreshLocalTracksAsync()
        }
    }

    private val folderPickerLauncher = registerForActivityResult(
        ActivityResultContracts.OpenDocumentTree()
    ) { treeUri ->
        if (treeUri != null) {
            try {
                contentResolver.takePersistableUriPermission(
                    treeUri,
                    Intent.FLAG_GRANT_READ_URI_PERMISSION
                )
            } catch (_: Exception) {}
            val uriStr = treeUri.toString()
            customFolderUri = uriStr
            playerPrefs.edit().putString("custom_folder_uri", uriStr).apply()
            hiddenTrackIds.clear()
            refreshLocalTracksAsync(toastOnComplete = true)
        }
    }

    private val importPlaylistLauncher = registerForActivityResult(
        ActivityResultContracts.OpenDocument()
    ) { uri ->
        if (uri != null) {
            importSmartPlaylist(uri)
        }
    }

    private val deleteRequestLauncher = registerForActivityResult(
        ActivityResultContracts.StartIntentSenderForResult()
    ) { res ->
        if (res.resultCode == RESULT_OK && pendingDeleteTrackId != -1L) {
            removeTrackEntryById(pendingDeleteTrackId)
            savePlaylistPersistence()
            Toast.makeText(this, "✓ Parça cihazdan silindi", Toast.LENGTH_SHORT).show()
        }
        pendingDeleteTrackId = -1L
    }

    private val unknownSourcesLauncher = registerForActivityResult(
        ActivityResultContracts.StartActivityForResult()
    ) {
        val apk = pendingApkInstallFile
        pendingApkInstallFile = null
        if (apk != null && apk.exists()) {
            installDownloadedApk(apk, retryPermission = false)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)

        isShuffle = playerPrefs.getBoolean("is_shuffle", false)
        repeatMode = playerPrefs.getInt("repeat_mode", 0).coerceIn(0, 2)
        isLightTheme = playerPrefs.getBoolean("light_theme", false)
        customFolderUri = playerPrefs.getString("custom_folder_uri", null)
        jamKeepDownloads = playerPrefs.getBoolean("jam_keep_downloads", false)

        val (_, savedHidden) = loadSavedPlaylistPersistence()
        hiddenTrackIds.addAll(savedHidden)
        userPlaylists = loadUserPlaylistsFromDisk()
        val savedPlId = playerPrefs.getString("active_playlist_id", null)
        activePlaylistId = savedPlId?.takeIf { id -> userPlaylists.any { it.id == id } }

        downloadManager = AudioDownloadManager(this)
        DownloadNotificationHelper.ensureChannel(this)
        friendsManager = FriendsManager(this)
        InnertubeResolver.warmUpAsync()

        downloadManager.onDownloadFinishedListener = { finishedYtId ->
            refreshLocalTracksAsync(toastOnComplete = false, initialDelayMs = 150L, expectedVideoId = finishedYtId)
            if (finishedYtId.length == 11 &&
                friendsManager.deviceSyncState.value.isPaired &&
                !friendsManager.isSyncReceivedYtId(finishedYtId)
            ) {
                val dlTitle = downloadManager.currentProgress.value.title.ifBlank { finishedYtId }
                friendsManager.notifyLocalDownloadForSync(finishedYtId, dlTitle)
            }
            Toast.makeText(this, "✓ Parça kütüphaneye eklendi!", Toast.LENGTH_SHORT).show()
        }

        friendsManager.onDeviceSyncTracksReceived = { items ->
            runOnUiThread {
                var queued = 0
                for ((ytId, title) in items) {
                    if (MusicScanner.findExactLocalTrackForYoutube(tracks, title, ytId.ifBlank { null }) < 0) {
                        downloadManager.startDownload(ytId, title, "")
                        queued++
                    }
                }
                if (queued > 0) {
                    Toast.makeText(
                        this,
                        "Eşli cihazdan $queued eksik parça otomatik indiriliyor...",
                        Toast.LENGTH_SHORT
                    ).show()
                }
            }
        }

        downloadManager.onCancelPlaylistQueue = {
            playlistImportJob?.cancel()
            playlistImportJob = null
            cancelJamAutoDownload()
        }

        setupJamCallbacks()
        checkAndRequestPermissions()
        initMediaController()

        if (savedInstanceState == null) {
            handleDownloadActionIntent(intent)
            handleIncomingPlaylistIntent(intent)
        }

        setContent {
            LaunchedEffect(isLightTheme) {
                WindowCompat.getInsetsController(window, window.decorView)?.apply {
                    isAppearanceLightStatusBars = isLightTheme
                    isAppearanceLightNavigationBars = isLightTheme
                }
            }
            AurnsTheme(lightTheme = isLightTheme) {
                MainScreen(
                    tracks = tracks,
                    userPlaylists = userPlaylists,
                    activePlaylistId = activePlaylistId,
                    currentTrackIndex = currentTrackIndex,
                    activeOnlineTrack = activeOnlineTrack,
                    loadingStreamVideoId = loadingStreamVideoId,
                    isPlaying = isPlaying,
                    isShuffle = isShuffle,
                    repeatMode = repeatMode,
                    isMuted = isMuted,
                    isLightTheme = isLightTheme,
                    hasCustomFolder = !customFolderUri.isNullOrBlank(),
                    currentPositionFlow = currentPositionFlow,
                    durationFlow = durationFlow,
                    downloadManager = downloadManager,
                    friendsManager = friendsManager,
                    onPlayTrack = { index -> playTrack(index) },
                    onPlayOnlinePlaylistTrack = { tr -> streamOnlinePlaylistTrack(tr) },
                    onStreamYoutube = { res, queue -> streamYoutubeDirect(res, queue) },
                    onImportSpotifyPlaylist = { spData, dlAll -> importSpotifyPlaylist(spData, dlAll) },
                    onTogglePlay = { togglePlayPause() },
                    onSeek = { sec -> seekTo(sec) },
                    onNext = { playNext(fromAutoEnd = false) },
                    onPrev = { playPrev() },
                    onToggleShuffle = {
                        isShuffle = !isShuffle
                        playerPrefs.edit().putBoolean("is_shuffle", isShuffle).apply()
                    },
                    onToggleRepeat = {
                        repeatMode = (repeatMode + 1) % 3
                        playerPrefs.edit().putInt("repeat_mode", repeatMode).apply()
                    },
                    onToggleMute = { toggleMute() },
                    onSetLightTheme = { light ->
                        isLightTheme = light
                        playerPrefs.edit().putBoolean("light_theme", light).apply()
                    },
                    onSetJamKeepDownloads = { keep -> persistJamKeepDownloads(keep) },
                    onStartAppUpdate = { versionStr -> startInAppSelfUpdate(versionStr) },
                    onPickSpecificFolder = { folderPickerLauncher.launch(null) },
                    onScanAllDeviceMusic = {
                        customFolderUri = null
                        playerPrefs.edit().remove("custom_folder_uri").apply()
                        hiddenTrackIds.clear()
                        refreshLocalTracksAsync(toastOnComplete = true)
                    },
                    onImportPlaylist = {
                        importPlaylistLauncher.launch(
                            arrayOf(
                                "audio/x-mpegurl",
                                "audio/mpegurl",
                                "application/vnd.apple.mpegurl",
                                "application/x-mpegurl",
                                "text/plain",
                                "*/*"
                            )
                        )
                    },
                    onExportPlaylist = { targetPl -> exportSmartPlaylist(targetPl) },
                    onClearTracks = {
                        tracks.clear()
                        currentTrackIndex = -1
                        isPlaying = false
                        mediaController?.stop()
                        savePlaylistPersistence()
                    },
                    onShareSingleTrack = { track -> shareSingleTrack(track) },
                    onRemoveTrackFromList = { track ->
                        hiddenTrackIds.add(track.id)
                        removeTrackEverywhereFromUserPlaylists(track)
                        removeTrackEntryById(track.id)
                        savePlaylistPersistence()
                    },
                    onDeleteTrackFromDevice = { track -> deleteTrackFromDevice(track) },
                    onMoveTrack = { from, to -> moveTrack(from, to) },
                    onMoveCommit = {
                        savePlaylistPersistence()
                        saveUserPlaylistsToDisk(userPlaylists)
                    },
                    onSelectPlaylist = { id ->
                        activePlaylistId = id
                        if (id == null) {
                            playerPrefs.edit().remove("active_playlist_id").apply()
                        } else {
                            playerPrefs.edit().putString("active_playlist_id", id).apply()
                        }
                    },
                    onCreatePlaylist = { name, initialTracks ->
                        val (updated, created) = UserPlaylistStore.createPlaylist(userPlaylists, name)
                        if (created != null) {
                            val finalLists = if (initialTracks.isNotEmpty()) {
                                UserPlaylistStore.addTracksToPlaylist(
                                    updated,
                                    created.id,
                                    initialTracks.map { UserPlaylistStore.trackKeyFor(it) }
                                )
                            } else {
                                activePlaylistId = created.id
                                playerPrefs.edit().putString("active_playlist_id", created.id).apply()
                                updated
                            }
                            userPlaylists = finalLists
                            saveUserPlaylistsToDisk(finalLists)
                            Toast.makeText(this, "✓ \"${created.name}\" oluşturuldu", Toast.LENGTH_SHORT).show()
                        }
                    },
                    onRenamePlaylist = { id, newName ->
                        val updated = UserPlaylistStore.renamePlaylist(userPlaylists, id, newName)
                        userPlaylists = updated
                        saveUserPlaylistsToDisk(updated)
                    },
                    onDeletePlaylist = { id ->
                        val updated = UserPlaylistStore.deletePlaylist(userPlaylists, id)
                        userPlaylists = updated
                        if (activePlaylistId == id) {
                            activePlaylistId = null
                            playerPrefs.edit().remove("active_playlist_id").apply()
                        }
                        saveUserPlaylistsToDisk(updated)
                    },
                    onAddTracksToPlaylist = { playlistId, tracksToAdd ->
                        val updated = UserPlaylistStore.addTracksToPlaylist(
                            userPlaylists,
                            playlistId,
                            tracksToAdd.map { UserPlaylistStore.trackKeyFor(it) }
                        )
                        userPlaylists = updated
                        saveUserPlaylistsToDisk(updated)
                        val plName = updated.firstOrNull { it.id == playlistId }?.name ?: "Liste"
                        Toast.makeText(this, "✓ \"$plName\" listesine eklendi", Toast.LENGTH_SHORT).show()
                    },
                    onRemoveTrackFromActivePlaylist = { track ->
                        val plId = activePlaylistId ?: return@MainScreen
                        val key = UserPlaylistStore.trackKeyFor(track)
                        var updated = UserPlaylistStore.removeTrackFromPlaylist(userPlaylists, plId, key)
                        if (track.uri.toString() != key) {
                            updated = UserPlaylistStore.removeTrackFromPlaylist(updated, plId, track.uri.toString())
                        }
                        userPlaylists = updated
                        saveUserPlaylistsToDisk(updated)
                    },
                    onMovePlaylistTrack = { from, to ->
                        val plId = activePlaylistId ?: return@MainScreen
                        userPlaylists = UserPlaylistStore.moveTrackInPlaylist(userPlaylists, plId, from, to)
                    },
                    onDownloadOnlineTrack = { track -> downloadOnlineTrackItem(track) },
                    onDownloadMultipleOnlineTracks = { list -> downloadMultipleOnlineTrackItems(list) },
                    pendingJsonImportChoices = pendingJsonImportChoices,
                    onConfirmJsonImport = { imported, dlAll ->
                        pendingJsonImportChoices = null
                        finalizeJsonPlaylistsImport(imported, dlAll)
                    },
                    onDismissJsonImport = { pendingJsonImportChoices = null },
                    pendingJamRuntimeAskTitle = pendingJamRuntimeAskTitle,
                    onSelectJamRuntimePref = { choice -> resolveJamRuntimeAskChoice(choice) },
                    onDismissJamRuntimeAsk = { pendingJamRuntimeAskTitle = null }
                )
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        handleDownloadActionIntent(intent)
        handleIncomingPlaylistIntent(intent)
    }

    private fun handleDownloadActionIntent(incoming: Intent?) {
        val action = incoming?.action ?: return
        when (action) {
            DownloadNotificationHelper.ACTION_PAUSE -> downloadManager.pauseDownloads()
            DownloadNotificationHelper.ACTION_RESUME -> downloadManager.resumeDownloads()
            DownloadNotificationHelper.ACTION_CANCEL -> downloadManager.cancelActiveDownload()
        }
    }

    private fun handleIncomingPlaylistIntent(incoming: Intent?) {
        if (incoming?.action == Intent.ACTION_VIEW) {
            val dataUri = incoming.data ?: return
            if (dataUri.scheme == "aurns" && dataUri.host == "friend") {
                val friendTag = dataUri.getQueryParameter("tag")?.trim().orEmpty()
                if (friendTag.isNotEmpty()) {
                    lifecycleScope.launch {
                        val res = friendsManager.checkUserAndSendRequest(friendTag)
                        Toast.makeText(
                            this@MainActivity,
                            if (res.isSuccess) "✓ Arkadaşlık isteği gönderildi: $friendTag" else "Kullanıcı bulunamadı: $friendTag",
                            Toast.LENGTH_SHORT
                        ).show()
                    }
                }
                return
            }
            lifecycleScope.launch {
                // İlk açılışta yerel parça taramasının tamamlanmasına kısa süre tanı
                delay(350)
                importSmartPlaylist(dataUri)
            }
        }
    }

    // ==================== CANLI JAM MİLİSANİYE SENKRONİZASYON MOTORU ====================

    private fun computeWantedJamLiveMs(): Long {
        val elapsed = if (jamWantPlaying && jamWantRecvTimeMs > 0L) {
            (System.currentTimeMillis() - jamWantRecvTimeMs).coerceAtLeast(0L) + 45L
        } else {
            0L
        }
        return (jamWantBaseMs + elapsed).coerceAtLeast(0L)
    }

    private fun cancelJamAutoDownload() {
        jamAutoDlJob?.cancel()
        jamAutoDlJob = null
        jamWantTitle = ""
        jamWantYtId = ""
    }

    private fun persistJamKeepDownloads(keep: Boolean) {
        jamKeepDownloads = keep
        playerPrefs.edit().putBoolean("jam_keep_downloads", keep).apply()
    }

    private fun getEffectiveJamPrefForSession(): Int {
        if (jamSessionPrefOverride in 1..3) return jamSessionPrefOverride
        val st = friendsManager.jamState.value
        val peerTag = st.members.firstOrNull()?.tag ?: st.lastInvitedTag
        return if (peerTag.isNotBlank()) friendsManager.getFriendJamPref(peerTag) else if (jamKeepDownloads) 2 else 3
    }

    private fun resolveJamRuntimeAskChoice(choice: Int) {
        pendingJamRuntimeAskTitle = null
        val pref = if (choice in 1..3) choice else 3
        jamSessionPrefOverride = pref
        jamSessionAskShown = true
        persistJamKeepDownloads(pref == 2)
        if (jamWantTitle.isNotBlank() || jamWantYtId.isNotBlank()) {
            startJamMissingTrackByPref(pref, jamWantTitle, jamWantYtId)
        }
    }

    private fun startJamMissingTrackByPref(pref: Int, title: String, ytId: String) {
        jamAutoDlJob?.cancel()
        val displayTitle = title.ifBlank { "Ortak Jam Parçası" }

        if (pref == 1) {
            friendsManager.setJamSyncStatus("⚡ Akıştan açılıyor: $displayTitle", isDownloading = false)
            jamAutoDlJob = lifecycleScope.launch {
                try {
                    var targetVideoId = if (ytId.length == 11) ytId else ""
                    var dlTitle = displayTitle
                    var dlArtist = ""
                    if (targetVideoId.isEmpty() && title.isNotBlank()) {
                        val best = withContext(Dispatchers.IO) {
                            InnertubeResolver.search(title).firstOrNull()
                        }
                        if (best != null) {
                            targetVideoId = best.videoId
                            if (dlTitle == "Ortak Jam Parçası") dlTitle = best.title
                            dlArtist = best.artist
                        }
                    }
                    if (!isActive || targetVideoId.isEmpty()) {
                        friendsManager.setJamSyncStatus("Akış kaynağı bulunamadı", isDownloading = false)
                        return@launch
                    }
                    val stream = withContext(Dispatchers.IO) {
                        InnertubeResolver.resolveAudioStream(targetVideoId, preferIosFirst = false)
                    }
                    if (!isActive || (!friendsManager.jamState.value.isActive && !friendsManager.jamState.value.isInviting)) return@launch
                    if (stream == null || stream.url.isBlank()) {
                        friendsManager.setJamSyncStatus("Ortak akış açılamadı", isDownloading = false)
                        return@launch
                    }
                    StreamPlaybackHeaders.userAgent = stream.userAgent.ifBlank { InnertubeResolver.UA_VISIONOS }
                    val artUri = Uri.parse("https://i.ytimg.com/vi/$targetVideoId/mqdefault.jpg")
                    val onlineTrack = Track(
                        id = -abs(targetVideoId.hashCode().toLong()).let { if (it == 0L) 1L else it },
                        title = dlTitle,
                        artist = "${dlArtist.ifBlank { "YouTube" }} • Çevrimiçi Jam",
                        durationSec = 0,
                        path = UserPlaylistStore.formatOnlineYtKey(targetVideoId, dlTitle, dlArtist),
                        uri = Uri.parse(stream.url),
                        albumArtUri = artUri,
                        ytId = targetVideoId
                    )
                    val catchUpMs = computeWantedJamLiveMs()
                    val shouldPlay = jamWantPlaying
                    currentTrackIndex = -1
                    activeOnlineTrack = onlineTrack
                    lastOnlinePositionMs = catchUpMs
                    isRecoveringOnlineStream = false
                    isPlaying = shouldPlay
                    currentPositionFlow.value = (catchUpMs / 1000L).toInt()
                    mediaController?.let { p ->
                        val meta = MediaMetadata.Builder()
                            .setTitle(onlineTrack.title)
                            .setArtist(onlineTrack.artist)
                            .setArtworkUri(artUri)
                            .build()
                        val mediaItem = MediaItem.Builder()
                            .setUri(onlineTrack.uri)
                            .setMediaMetadata(meta)
                            .build()
                        p.setMediaItem(mediaItem, catchUpMs)
                        p.prepare()
                        p.playWhenReady = shouldPlay
                    }
                    friendsManager.setJamSyncStatus("✓ İndirmeden canlı akış senkronize", isDownloading = false)
                } finally {
                    if (jamAutoDlJob == coroutineContext[Job]) jamAutoDlJob = null
                }
            }
            return
        }

        if (pref == 2) persistJamKeepDownloads(true) else if (pref == 3) persistJamKeepDownloads(false)
        friendsManager.setJamSyncStatus("⚡ Sende yok, indiriliyor: $displayTitle", isDownloading = true)
        jamAutoDlJob = lifecycleScope.launch {
            try {
                var targetVideoId = if (ytId.length == 11) ytId else ""
                var dlTitle = displayTitle
                var dlArtist = ""
                if (targetVideoId.isEmpty() && title.isNotBlank()) {
                    val best = withContext(Dispatchers.IO) {
                        InnertubeResolver.search(title).firstOrNull()
                    }
                    if (best != null) {
                        targetVideoId = best.videoId
                        if (dlTitle == "Ortak Jam Parçası") dlTitle = best.title
                        dlArtist = best.artist
                    }
                }
                if (!isActive || targetVideoId.isEmpty()) {
                    friendsManager.setJamSyncStatus("Parça kaynağı bulunamadı", isDownloading = false)
                    return@launch
                }
                val ok = downloadManager.downloadTrackSync(
                    videoId = targetVideoId,
                    title = dlTitle,
                    artist = dlArtist,
                    customHeadline = "⚡ JAM ORTAK PARÇA İNDİRİLİYOR"
                )
                if (!isActive || (!friendsManager.jamState.value.isActive && !friendsManager.jamState.value.isInviting)) return@launch
                if (ok) {
                    val currentPathsSnapshot = tracks.mapNotNull { it.path.takeIf { p -> p.isNotBlank() } }
                    var matchIdx = -1
                    val scanDelays = longArrayOf(220L, 350L, 500L)
                    for (waitMs in scanDelays) {
                        delay(waitMs)
                        if (!isActive || (!friendsManager.jamState.value.isActive && !friendsManager.jamState.value.isInviting)) {
                            return@launch
                        }
                        val updated = withContext(Dispatchers.IO) {
                            val scanned = MusicScanner.scanLocalTracks(this@MainActivity, customFolderUri)
                                .filterNot { it.id in hiddenTrackIds }
                            mergeTracksPreservingOrder(scanned, currentPathsSnapshot)
                        }
                        applyUpdatedTrackList(updated)
                        matchIdx = MusicScanner.findBestTrackMatch(
                            tracks,
                            jamWantTitle.ifBlank { dlTitle },
                            targetVideoId
                        )
                        if (matchIdx >= 0) break
                    }
                    if (matchIdx >= 0) {
                        if (tracks[matchIdx].path !in currentPathsSnapshot) {
                            if (matchIdx > 0) {
                                moveTrack(matchIdx, 0)
                                matchIdx = 0
                            }
                            if (pref == 3 || !jamKeepDownloads) {
                                jamTempDownloadedIds.add(tracks[matchIdx].id)
                            }
                        }
                        savePlaylistPersistence()
                        val catchUpMs = computeWantedJamLiveMs()
                        val shouldPlay = jamWantPlaying
                        jamWantTitle = ""
                        jamWantYtId = ""
                        friendsManager.setJamSyncStatus(
                            "✓ Ortak parça indirildi • Canlı saniyeye eşitlendi",
                            isDownloading = false
                        )
                        playTrack(
                            index = matchIdx,
                            startPosMs = catchUpMs,
                            startPlaying = shouldPlay,
                            isRemoteSync = true
                        )
                        friendsManager.requestJamPartnerState()
                        delay(850)
                        if (isActive && (friendsManager.jamState.value.isActive || friendsManager.jamState.value.isInviting)) {
                            friendsManager.requestJamPartnerState()
                        }
                    } else {
                        friendsManager.setJamSyncStatus("İndirilen parça eşleştirilemedi", isDownloading = false)
                    }
                } else {
                    friendsManager.setJamSyncStatus("Ortak parça indirilemedi", isDownloading = false)
                }
            } finally {
                if (jamAutoDlJob == coroutineContext[Job]) {
                    jamAutoDlJob = null
                }
            }
        }
    }

    private fun cleanupJamSessionTempTracks() {
        val tempIds = jamTempDownloadedIds.toSet()
        jamTempDownloadedIds.clear()
        if (jamKeepDownloads || tempIds.isEmpty()) return

        val targets = tracks.filter { it.id in tempIds }
        if (targets.isEmpty()) return

        for (tr in targets) {
            hiddenTrackIds.add(tr.id)
            removeTrackEverywhereFromUserPlaylists(tr)
            removeTrackEntryById(tr.id)
        }
        savePlaylistPersistence()

        val appContext = applicationContext
        kotlinx.coroutines.CoroutineScope(Dispatchers.IO).launch {
            for (tr in targets) {
                try {
                    if (tr.uri.scheme == "file" && tr.path.isNotBlank()) {
                        File(tr.path).delete()
                    } else if (DocumentsContract.isDocumentUri(appContext, tr.uri)) {
                        DocumentsContract.deleteDocument(appContext.contentResolver, tr.uri)
                    } else {
                        val rows = appContext.contentResolver.delete(tr.uri, null, null)
                        if (rows == 0 && tr.path.isNotBlank()) {
                            File(tr.path).delete()
                        }
                    }
                } catch (_: Exception) {}
            }
        }
    }

    private fun setupJamCallbacks() {
        // 1. Odadaki herhangi bir katılımcı şarkı açtığında veya durum bildirdiğinde (JAM_STATE)
        friendsManager.onRemoteJamStateRequest = { title, ytId, remotePlaying, posMs, recvTimeMs ->
            runOnUiThread {
                val curJam = friendsManager.jamState.value
                if (!curJam.isActive && !curJam.isInviting) return@runOnUiThread

                val netElapsed = (System.currentTimeMillis() - recvTimeMs).coerceIn(0L, 5000L)
                val liveMs = (posMs + if (remotePlaying) (netElapsed + 45L) else 0L).coerceAtLeast(0L)

                // A) Zaten aynı parça açık mı? Yalnızca kayma varsa milisaniye hizala!
                if (currentTrackIndex in tracks.indices &&
                    MusicScanner.isSameTrack(tracks[currentTrackIndex], title, ytId)
                ) {
                    if (jamAutoDlJob?.isActive == true) {
                        cancelJamAutoDownload()
                    }
                    friendsManager.setJamSyncStatus(
                        if (remotePlaying) "✓ Canlı milisaniye senkronize" else "⏸ Ortak duraklatıldı",
                        isDownloading = false
                    )
                    mediaController?.let { p ->
                        val drift = abs(p.currentPosition - liveMs)
                        val threshold = if (remotePlaying) 450L else 220L
                        if (drift > threshold) {
                            p.seekTo(liveMs)
                            currentPositionFlow.value = (liveMs / 1000L).toInt()
                        }
                        if (remotePlaying && !p.isPlaying) {
                            p.play()
                            isPlaying = true
                        } else if (!remotePlaying && p.isPlaying) {
                            p.pause()
                            isPlaying = false
                        }
                    }
                    return@runOnUiThread
                }

                // B) Parça yerel kütüphanede mevcut mu? Atomik olarak tam canlı milisaniyede aç!
                val foundIdx = MusicScanner.findBestTrackMatch(tracks, title, ytId)
                if (foundIdx >= 0) {
                    cancelJamAutoDownload()
                    friendsManager.setJamSyncStatus(
                        if (remotePlaying) "✓ Canlı milisaniye senkronize" else "⏸ Ortak duraklatıldı",
                        isDownloading = false
                    )
                    playTrack(
                        index = foundIdx,
                        startPosMs = liveMs,
                        startPlaying = remotePlaying,
                        isRemoteSync = true
                    )
                    return@runOnUiThread
                }

                // C) Parça bu cihazda YOK! Mevcut müziği durdur, arka planda indir, bitince 00:00 yerine CANLI SANİYEDEN başlat!
                mediaController?.pause()
                isPlaying = false

                val alreadyDownloadingSame = jamAutoDlJob?.isActive == true && (
                    (ytId.length == 11 && ytId.equals(jamWantYtId, ignoreCase = true)) ||
                    (title.isNotBlank() && MusicScanner.normalizeForMatch(title) == MusicScanner.normalizeForMatch(jamWantTitle))
                )

                jamWantTitle = title
                jamWantYtId = ytId
                jamWantBaseMs = posMs
                jamWantRecvTimeMs = recvTimeMs
                jamWantPlaying = remotePlaying

                if (alreadyDownloadingSame) {
                    return@runOnUiThread
                }

                val effPref = getEffectiveJamPrefForSession()
                if (effPref == 0 && !jamSessionAskShown) {
                    jamSessionAskShown = true
                    pendingJamRuntimeAskTitle = title.ifBlank { "Ortak Jam Parçası" }
                    friendsManager.setJamSyncStatus("Jam müzik tercihiniz bekleniyor...", isDownloading = false)
                    return@runOnUiThread
                }
                startJamMissingTrackByPref(if (effPref in 1..3) effPref else 3, title, ytId)
            }
        }

        // 2. Odadaki bir katılımcı duraklattığında, devam ettirdiğinde veya sardığında (JAM_POS)
        friendsManager.onRemoteJamPosRequest = { playFlag, posMs, recvTimeMs ->
            runOnUiThread {
                val curJam = friendsManager.jamState.value
                if (!curJam.isActive && !curJam.isInviting) return@runOnUiThread

                // Şarkı şu an arka planda indiriliyorsa hedef saniye ve çalma durumunu canlı güncelle!
                if (jamAutoDlJob?.isActive == true) {
                    jamWantBaseMs = posMs
                    jamWantRecvTimeMs = recvTimeMs
                    if (playFlag == 0) jamWantPlaying = false
                    else if (playFlag == 1) jamWantPlaying = true
                    return@runOnUiThread
                }

                // Henüz aktif bir şarkımız yoksa odadan tam şarkı durumunu iste (Kendi kendini onarma)
                if (currentTrackIndex !in tracks.indices) {
                    friendsManager.requestJamPartnerState()
                    return@runOnUiThread
                }

                val netElapsed = (System.currentTimeMillis() - recvTimeMs).coerceIn(0L, 3000L)
                mediaController?.let { p ->
                    when {
                        playFlag == 0 -> {
                            p.pause()
                            val safeMs = posMs.coerceAtLeast(0L)
                            p.seekTo(safeMs)
                            isPlaying = false
                            currentPositionFlow.value = (safeMs / 1000L).toInt()
                        }
                        playFlag == 1 -> {
                            val liveMs = (posMs + netElapsed).coerceAtLeast(0L)
                            if (abs(p.currentPosition - liveMs) > 300L) {
                                p.seekTo(liveMs)
                            }
                            p.play()
                            isPlaying = true
                            currentPositionFlow.value = (liveMs / 1000L).toInt()
                        }
                        else -> {
                            val liveMs = (posMs + if (p.isPlaying) netElapsed else 0L).coerceAtLeast(0L)
                            p.seekTo(liveMs)
                            currentPositionFlow.value = (liveMs / 1000L).toInt()
                        }
                    }
                }
            }
        }

        // 3. Odaya yeni katılan veya indirmesini bitiren bir üye anlık milisaniyemizi sorduğunda (JAM_ASK)
        friendsManager.onRemoteJamAskRequest = { requesterTag ->
            runOnUiThread {
                val tr = tracks.getOrNull(currentTrackIndex) ?: activeOnlineTrack
                if (jamAutoDlJob?.isActive != true && tr != null) {
                    val playingNow = mediaController?.isPlaying ?: isPlaying
                    val posMs = (mediaController?.currentPosition ?: currentPositionFlow.value.toLong()).coerceAtLeast(0L)
                    friendsManager.sendJamStateToPeer(
                        targetTag = requesterTag,
                        title = tr.title,
                        ytId = tr.ytId ?: "",
                        isPlaying = playingNow,
                        posMs = posMs
                    )
                }
            }
        }

        friendsManager.onJamRoomClosed = {
            runOnUiThread {
                cancelJamAutoDownload()
                cleanupJamSessionTempTracks()
                jamSessionPrefOverride = -1
                jamSessionAskShown = false
                pendingJamRuntimeAskTitle = null
            }
        }
    }

    // ==================== İZİNLER, TARAMA & MEDYA OYNATICI ====================

    private fun checkAndRequestPermissions() {
        val permissions = mutableListOf<String>()
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            permissions.add(Manifest.permission.READ_MEDIA_AUDIO)
            permissions.add(Manifest.permission.POST_NOTIFICATIONS)
        } else {
            permissions.add(Manifest.permission.READ_EXTERNAL_STORAGE)
        }

        val needed = permissions.filter {
            ContextCompat.checkSelfPermission(this, it) != PackageManager.PERMISSION_GRANTED
        }

        if (needed.isEmpty()) {
            refreshLocalTracksAsync()
        } else {
            permissionLauncher.launch(needed.toTypedArray())
        }
    }

    private fun applyUpdatedTrackList(newList: List<Track>) {
        val prevPlayingTrack = tracks.getOrNull(currentTrackIndex)
        tracks.clear()
        tracks.addAll(newList)
        if (prevPlayingTrack != null) {
            currentTrackIndex = tracks.indexOfFirst {
                it.id == prevPlayingTrack.id ||
                (prevPlayingTrack.path.isNotBlank() && it.path == prevPlayingTrack.path)
            }
        } else if (currentTrackIndex >= tracks.size) {
            currentTrackIndex = -1
        }
        // R3: İndirilen şarkıları özel çalma listelerindeki AKIŞ (aurns://) yerleriyle otomatik eşleştir
        if (userPlaylists.any { pl -> pl.trackKeys.any { UserPlaylistStore.isOnlineKey(it) } }) {
            var curLists = userPlaylists
            for (tr in newList) {
                val localKey = UserPlaylistStore.trackKeyFor(tr)
                if (localKey.isBlank() || UserPlaylistStore.isOnlineKey(localKey)) continue
                curLists = UserPlaylistStore.promoteMatchingOnlineTracks(
                    lists = curLists,
                    localTrackKey = localKey,
                    localMatch = TrackMatchInput(tr.title, tr.artist, tr.ytId, tr.path)
                )
            }
            if (curLists != userPlaylists) {
                userPlaylists = curLists
                saveUserPlaylistsToDisk(curLists)
            }
        }
    }

    private data class TrackPersistSnapshot(
        val id: Long,
        val path: String,
        val title: String,
        val artist: String
    )

    private fun savePlaylistPersistence() {
        val orderSnapshot = tracks.map { TrackPersistSnapshot(it.id, it.path, it.title, it.artist) }
        val hiddenSnapshot = hiddenTrackIds.toList()
        val hiddenSet = hiddenSnapshot.map { it.toString() }.toSet()
        playerPrefs.edit()
            .putStringSet("hidden_track_ids", hiddenSet)
            .apply()

        playlistPersistJob?.cancel()
        playlistPersistJob = lifecycleScope.launch(Dispatchers.IO) {
            delay(45)
            withContext(NonCancellable) {
                writePlaylistPersistenceToDisk(orderSnapshot, hiddenSnapshot)
            }
        }
    }

    private fun writePlaylistPersistenceToDisk(
        orderSnapshot: List<TrackPersistSnapshot>,
        hiddenSnapshot: List<Long>
    ) {
        synchronized(playlistPersistLock) {
            try {
                val root = JSONObject().apply {
                    val orderArr = JSONArray()
                    for (t in orderSnapshot) {
                        orderArr.put(JSONObject().apply {
                            put("id", t.id)
                            put("path", t.path)
                            put("title", t.title)
                            put("artist", t.artist)
                        })
                    }
                    put("order", orderArr)
                    val hiddenArr = JSONArray()
                    for (hid in hiddenSnapshot) {
                        hiddenArr.put(hid)
                    }
                    put("hidden", hiddenArr)
                }
                val jsonStr = root.toString()
                val intFile = File(filesDir, "aurns_playlist.json")
                val intTmp = File(filesDir, "aurns_playlist.json.tmp")
                intTmp.writeText(jsonStr)
                if (!intTmp.renameTo(intFile)) {
                    intFile.writeText(jsonStr)
                    intTmp.delete()
                }
                try {
                    val dir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "Aurns")
                    dir.mkdirs()
                    val extFile = File(dir, ".aurns_playlist.json")
                    extFile.writeText(jsonStr)
                } catch (_: Exception) {}
            } catch (_: Exception) {}
        }
    }

    private fun mergeTracksPreservingOrder(scanned: List<Track>, preferredPaths: List<String>): List<Track> {
        val orderPaths = if (preferredPaths.isNotEmpty()) preferredPaths else loadSavedPlaylistPersistence().first
        return PlaylistHelpers.mergePreservingOrder(
            scanned = scanned,
            preferredKeys = orderPaths,
            keySelector = { it.path },
            idSelector = { it.id },
            hiddenIds = hiddenTrackIds,
            newItemsFirst = true
        )
    }

    private fun loadSavedPlaylistPersistence(): Pair<List<String>, Set<Long>> {
        val savedPaths = mutableListOf<String>()
        val savedHidden = mutableSetOf<Long>()
        synchronized(playlistPersistLock) {
            try {
                val prefHidden = playerPrefs.getStringSet("hidden_track_ids", null)
                if (prefHidden != null) {
                    for (s in prefHidden) {
                        s.toLongOrNull()?.let { savedHidden.add(it) }
                    }
                }

                var fileContent: String? = null
                val intFile = File(filesDir, "aurns_playlist.json")
                if (intFile.exists()) {
                    fileContent = intFile.readText()
                } else {
                    val extFile = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "Aurns/.aurns_playlist.json")
                    if (extFile.exists()) {
                        fileContent = extFile.readText()
                    }
                }

                if (!fileContent.isNullOrBlank()) {
                    val root = JSONObject(fileContent)
                    val orderArr = root.optJSONArray("order")
                    if (orderArr != null) {
                        for (i in 0 until orderArr.length()) {
                            val obj = orderArr.getJSONObject(i)
                            val p = obj.optString("path", "")
                            if (p.isNotBlank()) savedPaths.add(p)
                        }
                    }
                    val hiddenArr = root.optJSONArray("hidden")
                    if (hiddenArr != null) {
                        for (i in 0 until hiddenArr.length()) {
                            savedHidden.add(hiddenArr.getLong(i))
                        }
                    }
                }
            } catch (_: Exception) {}
        }
        return Pair(savedPaths, savedHidden)
    }

    private fun refreshLocalTracksAsync(
        toastOnComplete: Boolean = false,
        initialDelayMs: Long = 0L,
        expectedVideoId: String = ""
    ) {
        val currentSnapshot = tracks.mapNotNull { it.path.takeIf { p -> p.isNotBlank() } }
        lifecycleScope.launch {
            if (initialDelayMs > 0L) {
                delay(initialDelayMs)
            }
            val attempts = if (expectedVideoId.isNotBlank()) 2 else 1
            var finalList: List<Track> = emptyList()
            for (attempt in 0 until attempts) {
                val snap = if (attempt == 0) currentSnapshot else tracks.mapNotNull { it.path.takeIf { p -> p.isNotBlank() } }
                val rawScanned = withContext(Dispatchers.IO) {
                    MusicScanner.scanLocalTracks(this@MainActivity, customFolderUri)
                }
                if (expectedVideoId.isNotBlank()) {
                    rawScanned.filter { it.ytId.equals(expectedVideoId, ignoreCase = true) }
                        .forEach { hiddenTrackIds.remove(it.id) }
                }
                val filtered = rawScanned.filterNot { it.id in hiddenTrackIds }
                finalList = withContext(Dispatchers.IO) {
                    mergeTracksPreservingOrder(filtered, snap)
                }
                val hasExpected = expectedVideoId.isBlank() ||
                    finalList.any { it.ytId.equals(expectedVideoId, ignoreCase = true) }
                if (hasExpected || attempt == attempts - 1) break
                delay(480L)
            }
            applyUpdatedTrackList(finalList)
            savePlaylistPersistence()
            if (toastOnComplete) {
                Toast.makeText(this@MainActivity, "✓ ${finalList.size} parça yüklendi", Toast.LENGTH_SHORT).show()
            }
        }
    }

    private fun loadUserPlaylistsFromDisk(): List<UserPlaylist> {
        return try {
            val intFile = File(filesDir, "aurns_user_playlists.json")
            val content = if (intFile.exists()) {
                intFile.readText(Charsets.UTF_8)
            } else {
                val extFile = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "Aurns/.aurns_user_playlists.json")
                if (extFile.exists()) extFile.readText(Charsets.UTF_8) else ""
            }
            if (content.isBlank()) emptyList() else UserPlaylistStore.fromJsonString(content)
        } catch (_: Exception) {
            emptyList()
        }
    }

    private fun saveUserPlaylistsToDisk(lists: List<UserPlaylist>) {
        val json = UserPlaylistStore.toJsonString(lists)
        lifecycleScope.launch(Dispatchers.IO) {
            try {
                File(filesDir, "aurns_user_playlists.json").writeText(json, Charsets.UTF_8)
                val dir = File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_MUSIC), "Aurns")
                dir.mkdirs()
                File(dir, ".aurns_user_playlists.json").writeText(json, Charsets.UTF_8)
            } catch (_: Exception) {}
        }
    }

    private fun removeTrackEverywhereFromUserPlaylists(track: Track) {
        val key = UserPlaylistStore.trackKeyFor(track)
        var updated = UserPlaylistStore.removeTrackEverywhere(userPlaylists, key)
        val uriKey = track.uri.toString()
        if (uriKey != key) {
            updated = UserPlaylistStore.removeTrackEverywhere(updated, uriKey)
        }
        if (updated != userPlaylists) {
            userPlaylists = updated
            saveUserPlaylistsToDisk(updated)
        }
    }

    private fun removeTrackEntryById(trackId: Long) {
        val idx = tracks.indexOfFirst { it.id == trackId }
        if (idx == -1) return
        if (idx == currentTrackIndex) {
            mediaController?.stop()
            currentTrackIndex = -1
            isPlaying = false
        } else if (idx < currentTrackIndex) {
            currentTrackIndex -= 1
        }
        tracks.removeAt(idx)
    }

    private fun moveTrack(fromIndex: Int, toIndex: Int) {
        if (fromIndex !in tracks.indices || toIndex !in tracks.indices || fromIndex == toIndex) return
        val playingTrackId = tracks.getOrNull(currentTrackIndex)?.id
        val item = tracks.removeAt(fromIndex)
        tracks.add(toIndex, item)
        if (playingTrackId != null) {
            val newIdx = tracks.indexOfFirst { it.id == playingTrackId }
            if (newIdx != -1) {
                currentTrackIndex = newIdx
            }
        }
    }

    private fun initMediaController() {
        val sessionToken = SessionToken(this, ComponentName(this, PlaybackService::class.java))
        controllerFuture = MediaController.Builder(this, sessionToken).buildAsync()
        controllerFuture?.addListener({
            mediaController = controllerFuture?.get()
            mediaController?.addListener(object : Player.Listener {
                override fun onIsPlayingChanged(playing: Boolean) {
                    isPlaying = playing
                    progressHandler.removeCallbacks(progressRunnable)
                    if (playing) {
                        progressHandler.post(progressRunnable)
                    }
                    val title = if (currentTrackIndex in tracks.indices) tracks[currentTrackIndex].title else ""
                    // Yalnızca arkadaş durum kartını günceller; Jam sıfırlama yayını yapmaz!
                    friendsManager.updateLocalPlaybackState(playing, title)
                }

                override fun onPlaybackStateChanged(playbackState: Int) {
                    if (playbackState == Player.STATE_READY) {
                        val p = mediaController ?: return
                        if (isRecoveringOnlineStream) {
                            if (activeOnlineTrack != null && p.isPlaying && p.currentPosition == 0L && lastOnlinePositionMs > 0L) {
                                p.seekTo(lastOnlinePositionMs)
                            }
                            isRecoveringOnlineStream = false
                        }
                    } else if (playbackState == Player.STATE_ENDED) {
                        playNext(fromAutoEnd = true)
                    }
                }

                override fun onPlayerError(error: androidx.media3.common.PlaybackException) {
                    val failed = activeOnlineTrack ?: return
                    val ytId = failed.ytId?.takeIf { it.length == 11 } ?: return
                    streamResolveJob?.cancel()
                    streamResolveJob = lifecycleScope.launch {
                        try {
                            val stream = withContext(Dispatchers.IO) {
                                InnertubeResolver.resolveAudioStream(ytId, preferIosFirst = false, bypassCache = true)
                            }
                            if (!isActive || activeOnlineTrack?.id != failed.id || stream == null || stream.url.isBlank()) return@launch
                            StreamPlaybackHeaders.userAgent = stream.userAgent.ifBlank { InnertubeResolver.UA_VISIONOS }
                            val mediaItem = MediaItem.Builder()
                                .setUri(stream.url)
                                .setMediaMetadata(
                                    MediaMetadata.Builder()
                                        .setTitle(failed.title)
                                        .setArtist(failed.artist)
                                        .apply { failed.albumArtUri?.let { setArtworkUri(it) } }
                                        .build()
                                )
                                .build()
                            isRecoveringOnlineStream = true
                            mediaController?.apply {
                                setMediaItem(mediaItem, lastOnlinePositionMs.coerceAtLeast(0L))
                                prepare()
                                playWhenReady = true
                            }
                        } catch (e: CancellationException) {
                            throw e
                        } catch (_: Exception) {
                            isRecoveringOnlineStream = false
                            isPlaying = false
                        }
                    }
                }
            })
            pendingControllerAction?.invoke()
            pendingControllerAction = null
            progressHandler.removeCallbacks(progressRunnable)
            progressHandler.post(progressRunnable)
        }, MoreExecutors.directExecutor())
    }

    private fun parseDurationTextToSec(durationText: String): Int {
        val parts = durationText.trim().split(":").mapNotNull { it.trim().toIntOrNull() }
        return when (parts.size) {
            2 -> (parts[0] * 60 + parts[1]).coerceAtLeast(0)
            3 -> (parts[0] * 3600 + parts[1] * 60 + parts[2]).coerceAtLeast(0)
            else -> 0
        }
    }

    private fun streamYoutubeDirect(item: SearchResult, searchList: List<SearchResult>) {
        // 1. Parça cihazda birebir aynı video/parça olarak zaten inikse sıfır internetle yerelden çal!
        val existingIdx = MusicScanner.findExactLocalTrackForYoutube(tracks, item.title, item.videoId)
        if (existingIdx >= 0) {
            if (currentTrackIndex == existingIdx) togglePlayPause() else playTrack(existingIdx)
            return
        }

        // 2. Zaten bu çevrimiçi parça yüklüyse çal/duraklat geçişi yap
        val curOnline = activeOnlineTrack
        if (curOnline != null && curOnline.ytId.equals(item.videoId, ignoreCase = true)) {
            if (loadingStreamVideoId == null) togglePlayPause()
            return
        }

        // 3. Diske hiçbir şarkı dosyası indirmeden doğrudan Innertube ses akışını aç
        streamResolveJob?.cancel()
        onlineSearchQueue = searchList
        loadingStreamVideoId = item.videoId
        val expectedDurSec = parseDurationTextToSec(item.durationText)
        val artUri = item.thumbnailUrl.takeIf { it.isNotBlank() }?.let { Uri.parse(it) }
            ?: Uri.parse("https://i.ytimg.com/vi/${item.videoId}/mqdefault.jpg")
        val onlineId = -abs(item.videoId.hashCode().toLong()).let { if (it == 0L) 1L else it }

        streamResolveJob = lifecycleScope.launch {
            val stream = withContext(Dispatchers.IO) {
                InnertubeResolver.resolveAudioStream(item.videoId, preferIosFirst = false)
            }
            if (!isActive || loadingStreamVideoId != item.videoId) return@launch
            loadingStreamVideoId = null
            if (stream == null || stream.url.isBlank()) {
                Toast.makeText(this@MainActivity, "Çevrimiçi akış açılamadı, tekrar deneyin", Toast.LENGTH_SHORT).show()
                return@launch
            }

            StreamPlaybackHeaders.userAgent = stream.userAgent.ifBlank { InnertubeResolver.UA_VISIONOS }
            val onlineTrack = Track(
                id = onlineId,
                title = item.title,
                artist = "${item.artist.ifBlank { "YouTube" }} • Çevrimiçi",
                durationSec = expectedDurSec,
                path = "",
                uri = Uri.parse(stream.url),
                albumArtUri = artUri,
                ytId = item.videoId
            )
            currentTrackIndex = -1
            activeOnlineTrack = onlineTrack
            lastOnlinePositionMs = 0L
            isRecoveringOnlineStream = false
            isPlaying = true
            currentPositionFlow.value = 0
            if (expectedDurSec > 0) durationFlow.value = expectedDurSec

            val openAction = {
                mediaController?.let { p ->
                    val meta = MediaMetadata.Builder()
                        .setTitle(onlineTrack.title)
                        .setArtist(onlineTrack.artist)
                        .setArtworkUri(artUri)
                        .build()
                    val mediaItem = MediaItem.Builder()
                        .setUri(onlineTrack.uri)
                        .setMediaMetadata(meta)
                        .build()
                    p.setMediaItem(mediaItem, 0L)
                    p.prepare()
                    p.playWhenReady = true
                }
                Unit
            }
            if (mediaController != null) openAction() else pendingControllerAction = openAction

            friendsManager.updateLocalPlaybackState(true, onlineTrack.title)
            val curJam = friendsManager.jamState.value
            if (curJam.isActive || curJam.isInviting) {
                cancelJamAutoDownload()
                friendsManager.broadcastJamState(
                    title = onlineTrack.title,
                    ytId = item.videoId,
                    isPlaying = true,
                    posMs = 0L
                )
            }
        }
    }

    private fun prefetchNextInActiveQueue(currentId: Long) {
        val queue = resolveActiveQueueTracks()
        if (queue.size < 2) return
        val idx = queue.indexOfFirst { it.id == currentId }
        val nxt = queue.getOrNull(if (idx >= 0) (idx + 1) % queue.size else 0) ?: return
        if (!UserPlaylistStore.isOnlineKey(nxt.path)) return
        val parsed = UserPlaylistStore.parseOnlineKey(nxt.path) ?: return
        val vid = parsed.first
        if (!vid.isNullOrBlank()) {
            InnertubeResolver.prefetchAudioStream(vid)
        } else if (parsed.second.isNotBlank()) {
            InnertubeResolver.prefetchSearchTitle(parsed.second)
        }
    }

    private fun streamOnlinePlaylistTrack(track: Track) {
        val parsed = UserPlaylistStore.parseOnlineKey(track.path) ?: return
        val curOnline = activeOnlineTrack
        if (curOnline != null && curOnline.id == track.id && loadingStreamVideoId == null) {
            togglePlayPause()
            return
        }

        streamResolveJob?.cancel()
        onlineSearchQueue = emptyList()
        val loadingMarker = parsed.first ?: track.path
        loadingStreamVideoId = loadingMarker
        currentTrackIndex = -1
        activeOnlineTrack = track
        lastOnlinePositionMs = 0L
        isRecoveringOnlineStream = false
        isPlaying = true
        currentPositionFlow.value = 0

        streamResolveJob = lifecycleScope.launch {
            val resolvedPair: Pair<String, com.aurns.player.downloader.StreamInfo>? = withContext(Dispatchers.IO) {
                val directVid = parsed.first?.takeIf { it.length == 11 }
                if (directVid != null) {
                    val st = InnertubeResolver.resolveAudioStream(directVid, preferIosFirst = false)
                        ?: InnertubeResolver.resolveAudioStream(directVid, preferIosFirst = false, bypassCache = true)
                    if (st != null && st.url.isNotBlank()) directVid to st else null
                } else {
                    InnertubeResolver.resolvePlayableStreamForQuery(parsed.second)
                }
            }
            if (!isActive || loadingStreamVideoId != loadingMarker) return@launch
            loadingStreamVideoId = null
            if (resolvedPair == null) {
                isPlaying = false
                Toast.makeText(this@MainActivity, "Parça çevrimiçi akış olarak açılamadı", Toast.LENGTH_SHORT).show()
                return@launch
            }
            val (resolvedVid, stream) = resolvedPair

            StreamPlaybackHeaders.userAgent = stream.userAgent.ifBlank { InnertubeResolver.UA_VISIONOS }
            val artUri = Uri.parse("https://i.ytimg.com/vi/$resolvedVid/mqdefault.jpg")
            val playingOnline = track.copy(
                uri = Uri.parse(stream.url),
                albumArtUri = artUri,
                ytId = resolvedVid
            )
            activeOnlineTrack = playingOnline
            isPlaying = true

            val openAction = {
                mediaController?.let { p ->
                    val meta = MediaMetadata.Builder()
                        .setTitle(playingOnline.title)
                        .setArtist(playingOnline.artist)
                        .setArtworkUri(artUri)
                        .build()
                    val mediaItem = MediaItem.Builder()
                        .setUri(playingOnline.uri)
                        .setMediaMetadata(meta)
                        .build()
                    p.setMediaItem(mediaItem, 0L)
                    p.prepare()
                    p.playWhenReady = true
                }
                Unit
            }
            if (mediaController != null) openAction() else pendingControllerAction = openAction

            prefetchNextInActiveQueue(track.id)
            friendsManager.updateLocalPlaybackState(true, playingOnline.title)
            val curJam = friendsManager.jamState.value
            if (curJam.isActive || curJam.isInviting) {
                cancelJamAutoDownload()
                friendsManager.broadcastJamState(
                    title = playingOnline.title,
                    ytId = resolvedVid,
                    isPlaying = true,
                    posMs = 0L
                )
            }
        }
    }

    private fun playTrack(
        index: Int,
        startPosMs: Long = 0L,
        startPlaying: Boolean = true,
        isRemoteSync: Boolean = false
    ) {
        if (index !in tracks.indices) return
        streamResolveJob?.cancel()
        loadingStreamVideoId = null
        activeOnlineTrack = null
        lastOnlinePositionMs = 0L
        isRecoveringOnlineStream = false
        currentTrackIndex = index
        val track = tracks[index]
        val safeStartMs = startPosMs.coerceAtLeast(0L)
        isPlaying = startPlaying
        currentPositionFlow.value = (safeStartMs / 1000L).toInt()
        if (track.durationSec > 0) {
            durationFlow.value = track.durationSec
        }

        val openAction = {
            mediaController?.let { p ->
                val artUri = track.ytId?.takeIf { it.length == 11 }
                    ?.let { Uri.parse("https://i.ytimg.com/vi/$it/mqdefault.jpg") }
                    ?: track.albumArtUri
                val meta = MediaMetadata.Builder()
                    .setTitle(track.title)
                    .setArtist(track.artist)
                    .apply { if (artUri != null) setArtworkUri(artUri) }
                    .build()
                val mediaItem = MediaItem.Builder()
                    .setUri(track.uri)
                    .setMediaMetadata(meta)
                    .build()
                // Atomik milisaniye açılışı: 00:00'dan tek bir ses örneği bile çalmadan doğrudan hedef milisaniyede başlar!
                p.setMediaItem(mediaItem, safeStartMs)
                p.prepare()
                p.playWhenReady = startPlaying
            }
            Unit
        }

        if (mediaController != null) {
            openAction()
        } else {
            pendingControllerAction = openAction
        }

        friendsManager.updateLocalPlaybackState(startPlaying, track.title)
        val curJam = friendsManager.jamState.value
        if (!isRemoteSync && (curJam.isActive || curJam.isInviting)) {
            cancelJamAutoDownload()
            friendsManager.broadcastJamState(
                title = track.title,
                ytId = track.ytId ?: "",
                isPlaying = startPlaying,
                posMs = safeStartMs
            )
        }
    }

    private fun togglePlayPause() {
        val activeTrack = tracks.getOrNull(currentTrackIndex) ?: activeOnlineTrack
        if (activeTrack == null) {
            if (tracks.isNotEmpty()) {
                playTrack(0)
            }
            return
        }
        mediaController?.let { p ->
            val curPosMs = p.currentPosition.coerceAtLeast(0L)
            val title = activeTrack.title
            val curJam = friendsManager.jamState.value
            val inJam = curJam.isActive || curJam.isInviting
            if (p.isPlaying) {
                p.pause()
                isPlaying = false
                friendsManager.updateLocalPlaybackState(false, title)
                if (inJam) {
                    friendsManager.broadcastJamPos(0, curPosMs)
                }
            } else {
                p.play()
                isPlaying = true
                friendsManager.updateLocalPlaybackState(true, title)
                if (inJam) {
                    friendsManager.broadcastJamPos(1, curPosMs)
                }
            }
        }
    }

    private fun toggleMute() {
        isMuted = !isMuted
        mediaController?.volume = if (isMuted) 0f else 1f
    }

    private fun startInAppSelfUpdate(versionStr: String) {
        val cleanVer = versionStr.trim().removePrefix("v").removePrefix("V")
        downloadManager.startApkUpdateDownload(
            primaryUrl = APK_RELEASE_LATEST_URL,
            fallbackUrl = APK_RELEASE_FALLBACK_URL,
            versionStr = cleanVer,
            onApkReady = { apkFile ->
                installDownloadedApk(apkFile, retryPermission = true)
            }
        )
    }

    private fun installDownloadedApk(apkFile: File, retryPermission: Boolean) {
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O && !packageManager.canRequestPackageInstalls()) {
                if (retryPermission) {
                    pendingApkInstallFile = apkFile
                    Toast.makeText(
                        this,
                        "Güncellemeyi kurmak için 'Bu kaynağa izin ver' seçeneğini açın.",
                        Toast.LENGTH_LONG
                    ).show()
                    val settingsIntent = Intent(
                        Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,
                        Uri.parse("package:$packageName")
                    )
                    unknownSourcesLauncher.launch(settingsIntent)
                    return
                }
            }

            val apkUri = FileProvider.getUriForFile(this, "$packageName.fileprovider", apkFile)
            val installIntent = Intent(Intent.ACTION_VIEW).apply {
                setDataAndType(apkUri, "application/vnd.android.package-archive")
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)
            }
            startActivity(installIntent)
        } catch (e: Exception) {
            Toast.makeText(this, "Kurulum başlatılamadı: ${e.localizedMessage}", Toast.LENGTH_SHORT).show()
        }
    }

    private fun seekTo(sec: Int, isRemoteSync: Boolean = false) {
        val safeSec = sec.coerceAtLeast(0)
        val targetMs = safeSec * 1000L
        if (activeOnlineTrack != null) {
            lastOnlinePositionMs = targetMs
        }
        isRecoveringOnlineStream = false
        mediaController?.seekTo(targetMs)
        currentPositionFlow.value = safeSec
        val curJam = friendsManager.jamState.value
        val hasActive = currentTrackIndex in tracks.indices || activeOnlineTrack != null
        if (!isRemoteSync && hasActive && (curJam.isActive || curJam.isInviting)) {
            friendsManager.broadcastJamPos(-1, targetMs)
        }
    }

    private fun resolveActiveQueueTracks(): List<Track> {
        val plId = activePlaylistId ?: return tracks
        val pl = userPlaylists.firstOrNull { it.id == plId } ?: return tracks
        val resolved = UserPlaylistStore.resolvePlaylistTracks(pl, tracks)
        return resolved.ifEmpty { tracks }
    }

    private fun playNext(fromAutoEnd: Boolean = false) {
        val curJam = friendsManager.jamState.value
        if (fromAutoEnd && curJam.isActive && !curJam.isHost) {
            mediaController?.let { p ->
                p.pause()
                p.seekTo(0L)
            }
            isPlaying = false
            currentPositionFlow.value = 0
            return
        }
        val onlineCur = activeOnlineTrack
        if (onlineCur != null && currentTrackIndex !in tracks.indices && !UserPlaylistStore.isOnlineKey(onlineCur.path)) {
            if (fromAutoEnd && repeatMode == 2) {
                mediaController?.let { p -> p.seekTo(0L); p.play() }
                isPlaying = true
                return
            }
            val curIdx = onlineSearchQueue.indexOfFirst { it.videoId.equals(onlineCur.ytId, ignoreCase = true) }
            val nextRes = onlineSearchQueue.getOrNull(curIdx + 1)
            if (nextRes != null) {
                streamYoutubeDirect(nextRes, onlineSearchQueue)
                return
            }
            if (fromAutoEnd) {
                isPlaying = false
                return
            }
        }
        val queue = resolveActiveQueueTracks()
        if (queue.isEmpty()) return
        if (fromAutoEnd && repeatMode == 2) {
            if (currentTrackIndex in tracks.indices) {
                playTrack(currentTrackIndex)
                return
            } else if (onlineCur != null && UserPlaylistStore.isOnlineKey(onlineCur.path)) {
                mediaController?.let { p -> p.seekTo(0L); p.play() }
                isPlaying = true
                return
            }
        }
        val curTrack = tracks.getOrNull(currentTrackIndex) ?: onlineCur
        val queueIdx = if (curTrack != null) queue.indexOfFirst { it.id == curTrack.id } else -1
        val nextQueueIdx = when {
            isShuffle && queue.size > 1 -> {
                var rnd = queue.indices.random()
                if (rnd == queueIdx) rnd = (rnd + 1) % queue.size
                rnd
            }
            queueIdx + 1 < queue.size -> queueIdx + 1
            !fromAutoEnd || repeatMode == 1 -> 0
            else -> -1
        }
        val nextTrack = queue.getOrNull(nextQueueIdx)
        if (nextTrack != null && UserPlaylistStore.isOnlineKey(nextTrack.path)) {
            streamOnlinePlaylistTrack(nextTrack)
            return
        }
        val masterIdx = if (nextTrack != null) tracks.indexOfFirst { it.id == nextTrack.id } else -1
        if (masterIdx in tracks.indices) {
            playTrack(masterIdx)
        } else {
            isPlaying = false
        }
    }

    private fun playPrev() {
        val onlineCur = activeOnlineTrack
        if (onlineCur != null && currentTrackIndex !in tracks.indices && !UserPlaylistStore.isOnlineKey(onlineCur.path)) {
            val curIdx = onlineSearchQueue.indexOfFirst { it.videoId.equals(onlineCur.ytId, ignoreCase = true) }
            val prevRes = onlineSearchQueue.getOrNull(curIdx - 1)
            if (prevRes != null) {
                streamYoutubeDirect(prevRes, onlineSearchQueue)
                return
            }
        }
        val queue = resolveActiveQueueTracks()
        if (queue.isEmpty()) return
        val curTrack = tracks.getOrNull(currentTrackIndex) ?: onlineCur
        val queueIdx = if (curTrack != null) queue.indexOfFirst { it.id == curTrack.id } else -1
        val prevQueueIdx = if (queueIdx <= 0) queue.size - 1 else queueIdx - 1
        val prevTrack = queue.getOrNull(prevQueueIdx) ?: return
        if (UserPlaylistStore.isOnlineKey(prevTrack.path)) {
            streamOnlinePlaylistTrack(prevTrack)
            return
        }
        val masterIdx = tracks.indexOfFirst { it.id == prevTrack.id }
        if (masterIdx in tracks.indices) {
            playTrack(masterIdx)
        }
    }

    // ==================== AKILLI OYNATMA LİSTESİ İÇE / DIŞA AKTARMA (.m3u8) ====================

    private fun exportSmartPlaylist(targetPlaylist: UserPlaylist? = null) {
        val exportTracks = if (targetPlaylist != null) {
            UserPlaylistStore.resolvePlaylistTracks(targetPlaylist, tracks)
        } else {
            tracks.toList()
        }
        val exportName = targetPlaylist?.name?.trim()?.ifEmpty { "Aurns Listem" } ?: "Aurns Listem"
        if (exportTracks.isEmpty()) {
            Toast.makeText(this, "Seçilen listede dışa aktarılacak parça yok!", Toast.LENGTH_SHORT).show()
            return
        }
        try {
            val m3uEntries = exportTracks.map { t ->
                M3uTrackEntry(
                    title = PlaylistHelpers.formatTrackFullTitle(t.title, t.artist),
                    pathOrUri = t.path.ifBlank { t.uri.toString() },
                    ytId = t.ytId ?: MusicScanner.extractYouTubeId(t.path)
                )
            }
            val m3uContent = PlaylistHelpers.buildM3u8Content(m3uEntries, playlistName = exportName)

            val safeFileStem = exportName
                .replace(Regex("[\\\\/:*?\"<>|\\r\\n]"), "")
                .trim()
                .ifEmpty { "Aurns_Listem" }
            val outFileName = "$safeFileStem.m3u8"
            val outFile = File(cacheDir, outFileName)
            outFile.writeText(m3uContent, Charsets.UTF_8)
            val contentUri = FileProvider.getUriForFile(this, "$packageName.fileprovider", outFile)

            val shareIntent = Intent(Intent.ACTION_SEND).apply {
                type = "audio/x-mpegurl"
                putExtra(Intent.EXTRA_STREAM, contentUri)
                putExtra(Intent.EXTRA_SUBJECT, "ΛURNS Çalma Listesi: $exportName (${exportTracks.size} Parça)")
                clipData = ClipData.newRawUri(outFileName, contentUri)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            startActivity(Intent.createChooser(shareIntent, "\"$exportName\" Listesini Paylaş (.m3u8)"))
        } catch (e: Exception) {
            Toast.makeText(this, "Liste dışa aktarılamadı: ${e.localizedMessage}", Toast.LENGTH_SHORT).show()
        }
    }

    private fun resolveUriDisplayName(uri: Uri): String {
        return try {
            contentResolver.query(uri, arrayOf(android.provider.OpenableColumns.DISPLAY_NAME), null, null, null)?.use { c ->
                if (c.moveToFirst()) c.getString(0)?.trim().orEmpty() else ""
            }.orEmpty()
        } catch (_: Exception) {
            ""
        }
    }

    private fun importSmartPlaylist(uri: Uri) {
        lifecycleScope.launch {
            val fallbackName = resolveUriDisplayName(uri)
                .substringBeforeLast('.')
                .trim()
                .ifBlank { "Paylaşılan Liste" }

            val rawText = withContext(Dispatchers.IO) {
                try {
                    contentResolver.openInputStream(uri)
                        ?.bufferedReader(Charsets.UTF_8)
                        ?.use { it.readText() }
                } catch (_: Exception) {
                    null
                }
            }
            if (rawText.isNullOrBlank()) {
                Toast.makeText(this@MainActivity, "Çalma listesi okunamadı!", Toast.LENGTH_SHORT).show()
                return@launch
            }

            val trimmedRaw = rawText.removePrefix("\uFEFF").trim()
            val fileExt = resolveUriDisplayName(uri).substringAfterLast('.', "").lowercase()
            if (fileExt == "json" || trimmedRaw.startsWith("{") || trimmedRaw.startsWith("[")) {
                val parsedJsonList = withContext(Dispatchers.IO) {
                    PlaylistJsonImporter.parseJsonPlaylists(trimmedRaw, fallbackName)
                }
                if (parsedJsonList.isEmpty()) {
                    Toast.makeText(this@MainActivity, "JSON çalma listesi boş veya okunamadı!", Toast.LENGTH_SHORT).show()
                } else {
                    pendingJsonImportChoices = parsedJsonList
                }
                return@launch
            }

            val parsed = withContext(Dispatchers.IO) {
                try {
                    val lines = trimmedRaw.lines()
                    val existingInputs = tracks.map {
                        TrackMatchInput(it.title, it.artist, it.ytId, it.path)
                    }
                    PlaylistHelpers.parseM3u8Lines(lines, existingInputs)
                } catch (_: Exception) {
                    null
                }
            }

            if (parsed == null) {
                Toast.makeText(this@MainActivity, "Çalma listesi okunamadı!", Toast.LENGTH_SHORT).show()
                return@launch
            }

            val targetListName = parsed.playlistName
                .ifBlank { fallbackName }
                .ifBlank { "Paylaşılan Liste" }

            val matchedKeys = parsed.matchedIndices.mapNotNull { idx ->
                tracks.getOrNull(idx)?.let { UserPlaylistStore.trackKeyFor(it) }
            }
            val (createdLists, createdPl) = UserPlaylistStore.createPlaylist(userPlaylists, targetListName)
            val newPlId = createdPl?.id
            if (createdPl != null) {
                val withLocalTracks = if (matchedKeys.isNotEmpty()) {
                    UserPlaylistStore.addTracksToPlaylist(createdLists, createdPl.id, matchedKeys)
                } else {
                    createdLists
                }
                userPlaylists = withLocalTracks
                activePlaylistId = createdPl.id
                playerPrefs.edit().putString("active_playlist_id", createdPl.id).apply()
                saveUserPlaylistsToDisk(withLocalTracks)
            }

            val matchedCount = parsed.matchedCount
            val missingList = parsed.missingTracks.map { Pair(it.title, it.ytId) }
            if (missingList.isEmpty()) {
                Toast.makeText(
                    this@MainActivity,
                    "✓ \"$targetListName\" oluşturuldu ($matchedCount parça hazır)!",
                    Toast.LENGTH_LONG
                ).show()
                return@launch
            }

            Toast.makeText(
                this@MainActivity,
                "✓ \"$targetListName\" oluşturuldu • $matchedCount hazır, ${missingList.size} eksik parça indiriliyor...",
                Toast.LENGTH_LONG
            ).show()

            startBatchMissingDownloads(targetListName, newPlId, missingList)
        }
    }

    private fun finalizeJsonPlaylistsImport(parsedList: List<ParsedJsonPlaylist>, downloadAll: Boolean) {
        val candidates = tracks.map {
            LocalLibraryCandidate(
                trackKey = UserPlaylistStore.trackKeyFor(it),
                matchInput = TrackMatchInput(it.title, it.artist, it.ytId, it.path)
            )
        }
        val importedList = parsedList.map {
            PlaylistJsonImporter.importParsedPlaylist(it, candidates, keepOnlineOnMissing = !downloadAll)
        }
        var curLists = userPlaylists
        var lastCreatedId: String? = null
        val allMissing = ArrayList<Pair<String, String>>()
        var lastListName = "İçe Aktarılan Liste"

        for (plData in importedList) {
            lastListName = plData.name
            val (updatedLists, created) = UserPlaylistStore.createPlaylist(curLists, plData.name)
            curLists = updatedLists
            if (created != null) {
                lastCreatedId = created.id
                if (plData.trackKeys.isNotEmpty()) {
                    curLists = UserPlaylistStore.addTracksToPlaylist(curLists, created.id, plData.trackKeys)
                }
            }
            if (downloadAll) {
                plData.missingDownloads.forEach { miss ->
                    allMissing.add(miss.title to miss.ytId)
                }
            }
        }

        userPlaylists = curLists
        if (lastCreatedId != null) {
            activePlaylistId = lastCreatedId
            playerPrefs.edit().putString("active_playlist_id", lastCreatedId).apply()
        }
        saveUserPlaylistsToDisk(curLists)

        if (!downloadAll || allMissing.isEmpty()) {
            val msg = if (importedList.size == 1) {
                val p = importedList.first()
                "✓ \"${p.name}\" eklendi (${p.trackKeys.size} parça • indirmeden çalınabilir)"
            } else {
                "✓ ${importedList.size} çalma listesi eklendi!"
            }
            Toast.makeText(this, msg, Toast.LENGTH_LONG).show()
            return
        }

        Toast.makeText(
            this,
            "✓ \"$lastListName\" eklendi • ${allMissing.size} eksik parça indiriliyor...",
            Toast.LENGTH_LONG
        ).show()
        startBatchMissingDownloads(lastListName, lastCreatedId, allMissing)
    }

    private fun downloadOnlineTrackItem(track: Track) {
        val parsed = UserPlaylistStore.parseOnlineKey(track.path) ?: return
        val directVid = parsed.first?.takeIf { it.length == 11 }
        if (directVid != null) {
            downloadManager.startDownload(directVid, track.title, track.artist)
            return
        }
        lifecycleScope.launch {
            val best = withContext(Dispatchers.IO) {
                InnertubeResolver.search(parsed.second).firstOrNull()
            }
            if (best != null) {
                downloadManager.startDownload(best.videoId, best.title, best.artist)
            } else {
                Toast.makeText(this@MainActivity, "Parça kaynağı bulunamadı: ${track.title}", Toast.LENGTH_SHORT).show()
            }
        }
    }

    private fun downloadMultipleOnlineTrackItems(tracksToDownload: List<Track>) {
        val akisItems = tracksToDownload.filter { UserPlaylistStore.isOnlineKey(it.path) }
        if (akisItems.isEmpty()) return
        val pairs = akisItems.mapNotNull { tr ->
            val parsed = UserPlaylistStore.parseOnlineKey(tr.path) ?: return@mapNotNull null
            (tr.title.ifBlank { parsed.second }) to (parsed.first ?: "")
        }
        if (pairs.isEmpty()) return
        val plName = userPlaylists.firstOrNull { it.id == activePlaylistId }?.name ?: "Akış Parçaları"
        Toast.makeText(this, "${pairs.size} parça indirme kuyruğuna alındı", Toast.LENGTH_SHORT).show()
        startBatchMissingDownloads(plName, activePlaylistId, pairs)
    }

    private fun importSpotifyPlaylist(data: SpotifyPlaylistData, downloadAll: Boolean) {
        val targetListName = data.name.trim().ifEmpty { "Spotify Listesi" }
        val (createdLists, createdPl) = UserPlaylistStore.createPlaylist(userPlaylists, targetListName)
        if (createdPl == null) return
        val newPlId = createdPl.id

        val initialKeys = ArrayList<String>(data.tracks.size)
        val toDownload = ArrayList<Pair<String, String>>()
        var matchedCount = 0

        for (sp in data.tracks) {
            val fullTitle = if (sp.artist.isNotBlank()) "${sp.artist} - ${sp.title}" else sp.title
            val localIdx = MusicScanner.findBestTrackMatch(tracks, fullTitle, null)
            if (localIdx in tracks.indices) {
                matchedCount++
                initialKeys.add(UserPlaylistStore.trackKeyFor(tracks[localIdx]))
            } else if (!downloadAll) {
                val spKey = UserPlaylistStore.formatOnlineSpKey(sp.artist, sp.title)
                if (spKey.isNotEmpty()) initialKeys.add(spKey)
            } else {
                toDownload.add(fullTitle to "")
            }
        }

        val finalLists = if (initialKeys.isNotEmpty()) {
            UserPlaylistStore.addTracksToPlaylist(createdLists, newPlId, initialKeys)
        } else {
            createdLists
        }
        userPlaylists = finalLists
        activePlaylistId = newPlId
        playerPrefs.edit().putString("active_playlist_id", newPlId).apply()
        saveUserPlaylistsToDisk(finalLists)

        if (!downloadAll) {
            // İlk 2 Spotify şarkısını arka planda ön-ısıt -> tıklandığında anında çalar!
            data.tracks.take(2).forEach { sp ->
                val q = if (sp.artist.isNotBlank()) "${sp.artist} - ${sp.title}" else sp.title
                InnertubeResolver.prefetchSearchTitle(q)
            }
            Toast.makeText(
                this,
                "✓ \"$targetListName\" eklendi (${data.tracks.size} parça • indirmeden anında çalabilirsin)",
                Toast.LENGTH_LONG
            ).show()
            return
        }

        if (toDownload.isEmpty()) {
            Toast.makeText(
                this,
                "✓ \"$targetListName\" oluşturuldu ($matchedCount parça zaten cihazında hazır)",
                Toast.LENGTH_LONG
            ).show()
            return
        }

        Toast.makeText(
            this,
            "✓ \"$targetListName\" oluşturuldu • $matchedCount hazır, ${toDownload.size} parça indiriliyor...",
            Toast.LENGTH_LONG
        ).show()
        startBatchMissingDownloads(targetListName, newPlId, toDownload)
    }

    private fun startBatchMissingDownloads(
        targetListName: String,
        newPlId: String?,
        missingList: List<Pair<String, String>>
    ) {
        playlistImportJob?.cancel()
        playlistImportJob = lifecycleScope.launch {
                var downloadedOk = 0
                missingList.forEachIndexed { idx, (mTitle, mYtId) ->
                    if (!isActive) return@launch
                    val headline = "\"$targetListName\" YÜKLENİYOR • ${idx + 1} / ${missingList.size} Parça"
                    downloadManager.showBannerMessage(headline, mTitle, 0, isRunning = true)

                    var targetVid = if (mYtId.length == 11) mYtId else ""
                    var dlTitle = mTitle
                    var dlArtist = ""
                    if (targetVid.isEmpty()) {
                        val best = withContext(Dispatchers.IO) {
                            InnertubeResolver.search(mTitle).firstOrNull()
                        }
                        if (best != null) {
                            targetVid = best.videoId
                            dlTitle = best.title
                            dlArtist = best.artist
                        }
                    }

                    if (targetVid.isNotEmpty()) {
                        if (idx + 1 < missingList.size) {
                            val nextVid = missingList[idx + 1].second
                            if (nextVid.length == 11) {
                                InnertubeResolver.prefetchAudioStream(nextVid)
                            }
                        }
                        val ok = downloadManager.downloadTrackSync(
                            videoId = targetVid,
                            title = dlTitle,
                            artist = dlArtist,
                            customHeadline = headline
                        )
                        if (ok) {
                            downloadedOk++
                            delay(220)
                            val snapPaths = tracks.mapNotNull { it.path.takeIf { p -> p.isNotBlank() } }
                            val refreshed = withContext(Dispatchers.IO) {
                                val scanned = MusicScanner.scanLocalTracks(this@MainActivity, customFolderUri)
                                    .filterNot { it.id in hiddenTrackIds }
                                mergeTracksPreservingOrder(scanned, snapPaths)
                            }
                            applyUpdatedTrackList(refreshed)
                            savePlaylistPersistence()

                            if (newPlId != null) {
                                val foundIdx = MusicScanner.findExactLocalTrackForYoutube(refreshed, dlTitle, targetVid)
                                val addedTrack = refreshed.getOrNull(foundIdx)
                                if (addedTrack != null) {
                                    val updatedLists = UserPlaylistStore.addTracksToPlaylist(
                                        userPlaylists,
                                        newPlId,
                                        listOf(UserPlaylistStore.trackKeyFor(addedTrack))
                                    )
                                    userPlaylists = updatedLists
                                    saveUserPlaylistsToDisk(updatedLists)
                                }
                            }
                        }
                    }
                }
                downloadManager.showBannerMessage(
                    "✓ \"$targetListName\" HAZIR",
                    "$downloadedOk eksik parça indirilip yeni listeye eklendi",
                    100,
                    isRunning = false,
                    isDone = true
                )
        }
    }

    // ==================== TEKİL PARÇA PAYLAŞIMI & CİHAZDAN SİLME ====================

    private fun shareSingleTrack(track: Track) {
        try {
            val shareUri = when {
                track.uri.scheme == "content" -> track.uri
                track.path.isNotBlank() && File(track.path).exists() ->
                    FileProvider.getUriForFile(this, "$packageName.fileprovider", File(track.path))
                else -> track.uri
            }
            val sendIntent = Intent(Intent.ACTION_SEND).apply {
                type = "audio/*"
                putExtra(Intent.EXTRA_STREAM, shareUri)
                putExtra(Intent.EXTRA_TITLE, track.title)
                clipData = ClipData.newRawUri(track.title, shareUri)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            startActivity(Intent.createChooser(sendIntent, "Parçayı Paylaş"))
        } catch (e: Exception) {
            Toast.makeText(this, "Parça paylaşılamadı: ${e.localizedMessage}", Toast.LENGTH_SHORT).show()
        }
    }

    private fun deleteTrackFromDevice(track: Track) {
        try {
            if (track.uri.scheme == "file" && track.path.isNotBlank()) {
                val f = File(track.path)
                if (!f.exists() || f.delete()) {
                    removeTrackEverywhereFromUserPlaylists(track)
                    removeTrackEntryById(track.id)
                    savePlaylistPersistence()
                    Toast.makeText(this, "✓ Parça cihazdan silindi", Toast.LENGTH_SHORT).show()
                    return
                }
            }

            if (DocumentsContract.isDocumentUri(this, track.uri)) {
                if (DocumentsContract.deleteDocument(contentResolver, track.uri)) {
                    removeTrackEverywhereFromUserPlaylists(track)
                    removeTrackEntryById(track.id)
                    savePlaylistPersistence()
                    Toast.makeText(this, "✓ Parça cihazdan silindi", Toast.LENGTH_SHORT).show()
                    return
                }
            }

            val deletedRows = contentResolver.delete(track.uri, null, null)
            val fallbackDeleted = if (track.path.isNotBlank()) {
                val f = File(track.path)
                f.exists() && f.delete()
            } else false

            if (deletedRows > 0 || fallbackDeleted) {
                removeTrackEverywhereFromUserPlaylists(track)
                removeTrackEntryById(track.id)
                savePlaylistPersistence()
                Toast.makeText(this, "✓ Parça cihazdan silindi", Toast.LENGTH_SHORT).show()
            } else {
                Toast.makeText(this, "Dosya silinemedi veya bulunamadı.", Toast.LENGTH_SHORT).show()
            }
        } catch (_: SecurityException) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && track.uri.scheme == "content") {
                try {
                    val pi = MediaStore.createDeleteRequest(contentResolver, listOf(track.uri))
                    pendingDeleteTrackId = track.id
                    deleteRequestLauncher.launch(IntentSenderRequest.Builder(pi.intentSender).build())
                    return
                } catch (_: Exception) {}
            }
            Toast.makeText(this, "Sistem bu dosyanın silinmesine izin vermedi.", Toast.LENGTH_SHORT).show()
        } catch (e: Exception) {
            Toast.makeText(this, "Silme hatası: ${e.localizedMessage}", Toast.LENGTH_SHORT).show()
        }
    }

    override fun onResume() {
        super.onResume()
        friendsManager.requestAllStatuses()
        val curJam = friendsManager.jamState.value
        if ((curJam.isActive || curJam.isInviting) && jamAutoDlJob?.isActive != true) {
            friendsManager.requestJamPartnerState()
        }
    }

    override fun onStop() {
        val snap = tracks.map { TrackPersistSnapshot(it.id, it.path, it.title, it.artist) }
        val hiddenSnap = hiddenTrackIds.toList()
        if (snap.isNotEmpty() || hiddenSnap.isNotEmpty()) {
            lifecycleScope.launch(Dispatchers.IO) {
                withContext(NonCancellable) {
                    writePlaylistPersistenceToDisk(snap, hiddenSnap)
                }
            }
        }
        super.onStop()
    }

    override fun onDestroy() {
        progressHandler.removeCallbacks(progressRunnable)
        streamResolveJob?.cancel()
        cancelJamAutoDownload()
        cleanupJamSessionTempTracks()
        playlistImportJob?.cancel()
        friendsManager.onDestroy()
        controllerFuture?.let { MediaController.releaseFuture(it) }
        super.onDestroy()
    }
}

