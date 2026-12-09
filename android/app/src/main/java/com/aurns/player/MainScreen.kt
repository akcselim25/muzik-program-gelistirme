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
import androidx.activity.compose.BackHandler
import androidx.activity.compose.setContent
import androidx.activity.result.IntentSenderRequest
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.animation.*
import androidx.compose.animation.core.*
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.scrollBy
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.PlaylistAdd
import androidx.compose.material.icons.automirrored.filled.QueueMusic
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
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
import com.aurns.player.ui.theme.*
import com.google.common.util.concurrent.ListenableFuture
import com.google.common.util.concurrent.MoreExecutors
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.NonCancellable
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import okhttp3.OkHttpClient
import okhttp3.Request
import java.io.File
import java.util.concurrent.TimeUnit
import kotlin.math.abs
import org.json.JSONArray
import org.json.JSONObject
import android.os.Environment
import com.aurns.player.ui.*

// ==================== ANA EKRAN ====================

private const val APP_VERSION_FALLBACK = "1.9.0"
private const val VERSION_CHECK_URL = "https://aurns.pages.dev/version.txt"
private const val VERSION_CHECK_FALLBACK_URL = "https://aurns.akcselim525.workers.dev/version.txt"

internal fun resolveInstalledAppVersion(context: Context): String {
    return try {
        @Suppress("DEPRECATION")
        val pInfo = context.packageManager.getPackageInfo(context.packageName, 0)
        pInfo?.versionName?.takeIf { it.isNotBlank() } ?: APP_VERSION_FALLBACK
    } catch (_: Exception) {
        APP_VERSION_FALLBACK
    }
}

private fun fetchRemoteUpdateMetadata(localVersion: String): RemoteUpdateMetadata? {
    val client = OkHttpClient.Builder()
        .connectTimeout(6, TimeUnit.SECONDS)
        .readTimeout(6, TimeUnit.SECONDS)
        .build()
    val ts = System.currentTimeMillis()
    for (baseUrl in listOf(VERSION_CHECK_URL, VERSION_CHECK_FALLBACK_URL)) {
        try {
            val req = Request.Builder()
                .url("$baseUrl?t=$ts")
                .header("Cache-Control", "no-cache")
                .build()
            val parsed: RemoteUpdateMetadata? = client.newCall(req).execute().use { resp ->
                if (resp.isSuccessful) {
                    UpdateHelpers.parseVersionManifest(resp.body?.string() ?: "", localVersion)
                } else null
            }
            if (parsed != null) return parsed
        } catch (_: Exception) {}
    }
    return null
}

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun MainScreen(
    tracks: List<Track>,
    userPlaylists: List<UserPlaylist>,
    activePlaylistId: String?,
    currentTrackIndex: Int,
    activeOnlineTrack: Track?,
    loadingStreamVideoId: String?,
    isPlaying: Boolean,
    isShuffle: Boolean,
    repeatMode: Int,
    isMuted: Boolean,
    isLightTheme: Boolean,
    hasCustomFolder: Boolean,
    currentPositionFlow: MutableStateFlow<Int>,
    durationFlow: MutableStateFlow<Int>,
    downloadManager: AudioDownloadManager,
    friendsManager: FriendsManager,
    onPlayTrack: (Int) -> Unit,
    onPlayOnlinePlaylistTrack: (Track) -> Unit = {},
    onStreamYoutube: (SearchResult, List<SearchResult>) -> Unit,
    onImportSpotifyPlaylist: (SpotifyPlaylistData, Boolean) -> Unit = { _, _ -> },
    onTogglePlay: () -> Unit,
    onSeek: (Int) -> Unit,
    onNext: () -> Unit,
    onPrev: () -> Unit,
    onToggleShuffle: () -> Unit,
    onToggleRepeat: () -> Unit,
    onToggleMute: () -> Unit,
    onSetLightTheme: (Boolean) -> Unit,
    onSetJamKeepDownloads: (Boolean) -> Unit,
    onStartAppUpdate: (String) -> Unit,
    onPickSpecificFolder: () -> Unit,
    onScanAllDeviceMusic: () -> Unit,
    onImportPlaylist: () -> Unit,
    onExportPlaylist: (UserPlaylist?) -> Unit,
    onClearTracks: () -> Unit,
    onShareSingleTrack: (Track) -> Unit,
    onRemoveTrackFromList: (Track) -> Unit,
    onDeleteTrackFromDevice: (Track) -> Unit,
    onMoveTrack: (Int, Int) -> Unit,
    onMoveCommit: () -> Unit,
    onSelectPlaylist: (String?) -> Unit,
    onCreatePlaylist: (String, List<Track>) -> Unit,
    onRenamePlaylist: (String, String) -> Unit,
    onDeletePlaylist: (String) -> Unit,
    onAddTracksToPlaylist: (String, List<Track>) -> Unit,
    onRemoveTrackFromActivePlaylist: (Track) -> Unit,
    onMovePlaylistTrack: (Int, Int) -> Unit,
    onDownloadOnlineTrack: (Track) -> Unit = {},
    onDownloadMultipleOnlineTracks: (List<Track>) -> Unit = {},
    pendingJsonImportChoices: List<ParsedJsonPlaylist>? = null,
    onConfirmJsonImport: (List<ParsedJsonPlaylist>, Boolean) -> Unit = { _, _ -> },
    onDismissJsonImport: () -> Unit = {},
    pendingJamRuntimeAskTitle: String? = null,
    onSelectJamRuntimePref: (Int) -> Unit = {},
    onDismissJamRuntimeAsk: () -> Unit = {}
) {
    val pal = LocalAurnsPalette.current
    val context = LocalContext.current
    val installedVersion = remember(context) { resolveInstalledAppVersion(context) }
    val haptic = LocalHapticFeedback.current
    val density = androidx.compose.ui.platform.LocalDensity.current
    val lazyListState = rememberLazyListState()
    val uiScope = rememberCoroutineScope()
    var activeTab by remember { mutableIntStateOf(0) } // 0: Kitaplık, 1: Ara, 2: Jam
    var showNowPlayingSheet by remember { mutableStateOf(false) }
    var showSettingsScreen by remember { mutableStateOf(false) }
    var isUpdateDialogOpen by remember { mutableStateOf(false) }
    var startupUpdateInfo by remember { mutableStateOf<Pair<String, String>?>(null) }
    var isFolderDialogOpen by remember { mutableStateOf(false) }
    var contextMenuTrack by remember { mutableStateOf<Track?>(null) }
    var confirmDeleteTrack by remember { mutableStateOf<Track?>(null) }
    var isMultiSelectMode by remember { mutableStateOf(false) }
    var selectedTrackIds by remember { mutableStateOf(setOf<Long>()) }
    var confirmDeleteMultipleTracks by remember { mutableStateOf(false) }
    var showCreatePlaylistDialog by remember { mutableStateOf(false) }
    var createPlaylistPendingTracks by remember { mutableStateOf<List<Track>>(emptyList()) }
    var createPlaylistInput by remember { mutableStateOf("") }
    var renamePlaylistTarget by remember { mutableStateOf<UserPlaylist?>(null) }
    var renamePlaylistInput by remember { mutableStateOf("") }
    var deletePlaylistTarget by remember { mutableStateOf<UserPlaylist?>(null) }
    var playlistPickerTracks by remember { mutableStateOf<List<Track>?>(null) }
    var searchQuery by remember { mutableStateOf("") }

    val activePlaylist = remember(userPlaylists, activePlaylistId) {
        activePlaylistId?.let { id -> userPlaylists.firstOrNull { it.id == id } }
    }
    val activeLibraryTracks = remember(tracks.size, tracks.toList(), activePlaylist) {
        if (activePlaylist == null) tracks.toList()
        else UserPlaylistStore.resolvePlaylistTracks(activePlaylist, tracks)
    }

    var draggingTrackId by remember { mutableStateOf<Long?>(null) }
    var dragOffsetY by remember { mutableFloatStateOf(0f) }
    var lazyRootTopY by remember { mutableFloatStateOf(0f) }
    var dragPointerRootY by remember { mutableFloatStateOf(0f) }
    var dragGrabOffsetY by remember { mutableFloatStateOf(0f) }
    val itemHeightPx = with(density) { 56.dp.toPx() }
    val bottomDockOverlapPx = with(density) { 12.dp.toPx() }
    val latestTracks by rememberUpdatedState(activeLibraryTracks)
    val latestActivePlaylist by rememberUpdatedState(activePlaylist)

    fun syncDragPositionAndReorder() {
        val activeId = draggingTrackId ?: return
        val list = latestTracks
        val curIdx = list.indexOfFirst { it.id == activeId }
        if (curIdx == -1) return
        val visible = lazyListState.layoutInfo.visibleItemsInfo
        val curInfo = visible.firstOrNull { it.key == activeId } ?: return
        val desiredCenter = (dragPointerRootY - lazyRootTopY) + dragGrabOffsetY
        dragOffsetY = desiredCenter - (curInfo.offset + curInfo.size * 0.5f)

        val curLazyIdx = curIdx + 1 // index 0 = library_hero_header
        val firstIdx = lazyListState.firstVisibleItemIndex
        val firstOff = lazyListState.firstVisibleItemScrollOffset

        val nextTrack = list.getOrNull(curIdx + 1)
        val nextInfo = if (nextTrack != null) visible.firstOrNull { it.key == nextTrack.id } else null
        val prevTrack = list.getOrNull(curIdx - 1)
        val prevInfo = if (prevTrack != null) visible.firstOrNull { it.key == prevTrack.id } else null

        if (nextInfo != null && desiredCenter > nextInfo.offset + nextInfo.size * 0.45f) {
            if (latestActivePlaylist != null) onMovePlaylistTrack(curIdx, curIdx + 1) else onMoveTrack(curIdx, curIdx + 1)
            if (curLazyIdx <= firstIdx) {
                uiScope.launch(start = CoroutineStart.UNDISPATCHED) {
                    lazyListState.scrollToItem(firstIdx, firstOff)
                }
            }
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        } else if (prevInfo != null && desiredCenter < prevInfo.offset + prevInfo.size * 0.55f) {
            if (latestActivePlaylist != null) onMovePlaylistTrack(curIdx, curIdx - 1) else onMoveTrack(curIdx, curIdx - 1)
            if (curLazyIdx - 1 <= firstIdx) {
                uiScope.launch(start = CoroutineStart.UNDISPATCHED) {
                    lazyListState.scrollToItem(firstIdx, firstOff)
                }
            }
            haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove)
        }
    }

    LaunchedEffect(draggingTrackId) {
        val activeId = draggingTrackId ?: return@LaunchedEffect
        while (isActive && draggingTrackId == activeId) {
            val layoutInfo = lazyListState.layoutInfo
            val visibleInfo = layoutInfo.visibleItemsInfo.firstOrNull { it.key == activeId }
            if (visibleInfo != null) {
                val centerY = (dragPointerRootY - lazyRootTopY) + dragGrabOffsetY
                val topEdge = layoutInfo.viewportStartOffset + itemHeightPx * 1.15f
                val bottomEdge = (layoutInfo.viewportEndOffset - bottomDockOverlapPx - itemHeightPx * 1.15f)
                    .coerceAtLeast(topEdge + itemHeightPx)
                val scrollStep = when {
                    centerY < topEdge && lazyListState.canScrollBackward -> {
                        val ratio = ((topEdge - centerY) / (itemHeightPx * 1.15f)).coerceIn(0.25f, 1.4f)
                        -(10f * ratio)
                    }
                    centerY > bottomEdge && lazyListState.canScrollForward -> {
                        val ratio = ((centerY - bottomEdge) / (itemHeightPx * 1.15f)).coerceIn(0.25f, 1.4f)
                        10f * ratio
                    }
                    else -> 0f
                }
                if (scrollStep != 0f) {
                    val consumed = lazyListState.scrollBy(scrollStep)
                    if (consumed != 0f) {
                        syncDragPositionAndReorder()
                    }
                }
            }
            delay(16L)
        }
    }

    val dlProgress by downloadManager.currentProgress.collectAsState()
    val jamState by friendsManager.jamState.collectAsState()
    val pendingRequests by friendsManager.pendingRequests.collectAsState()

    // Açılışta Sessiz Otomatik Güncelleme Denetimi (Windows WM_CREATE -> Updater_CheckAsync(hWnd, FALSE) ile Birebir)
    LaunchedEffect(Unit) {
        val info = withContext(Dispatchers.IO) { fetchRemoteUpdateMetadata(installedVersion) }
        if (info != null && info.hasUpdate) {
            startupUpdateInfo = info.version to info.changelog
        }
    }

    BackHandler(enabled = showNowPlayingSheet || showSettingsScreen || isMultiSelectMode || activeTab != 0) {
        when {
            showNowPlayingSheet -> showNowPlayingSheet = false
            showSettingsScreen -> showSettingsScreen = false
            isMultiSelectMode -> {
                isMultiSelectMode = false
                selectedTrackIds = emptySet()
            }
            activeTab != 0 -> activeTab = 0
        }
    }

    val currentPlayingTrackId = remember(tracks.size, currentTrackIndex, activeOnlineTrack) {
        if (currentTrackIndex in tracks.indices) tracks[currentTrackIndex].id
        else activeOnlineTrack?.id ?: -1L
    }

    Box(
        modifier = Modifier
            .fillMaxSize()
            .background(pal.bgShell)
    ) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .statusBarsPadding()
        ) {
            // 1. ÜST ÇUBUK (SPOTIFY DESKTOP İLE %100 BİREBİR)
            val roomActiveOrInviting = jamState.isActive || jamState.isInviting
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(52.dp)
                    .background(pal.bgShell)
                    .padding(horizontal = 12.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Box(
                    modifier = Modifier
                        .size(32.dp)
                        .clip(RoundedCornerShape(7.dp))
                        .clickable { activeTab = 0 },
                    contentAlignment = Alignment.Center
                ) {
                    Image(
                        painter = painterResource(id = R.drawable.app_logo),
                        contentDescription = "ΛURNS Logo",
                        contentScale = ContentScale.Crop,
                        modifier = Modifier.fillMaxSize()
                    )
                }

                Spacer(modifier = Modifier.width(8.dp))

                Text(
                    text = "AURNS",
                    fontSize = 16.sp,
                    fontWeight = FontWeight.ExtraBold,
                    color = pal.textPri,
                    letterSpacing = 1.4.sp,
                    maxLines = 1,
                    modifier = Modifier.clickable { activeTab = 0 }
                )

                Spacer(modifier = Modifier.weight(1f))

                // Hızlı Arama Kapsülü
                Surface(
                    onClick = { activeTab = 1 },
                    shape = CircleShape,
                    color = if (activeTab == 1) pal.bgElevated else pal.bgCard,
                    border = BorderStroke(
                        0.75.dp,
                        if (activeTab == 1) pal.greenAccent.copy(alpha = 0.7f) else pal.border
                    ),
                    modifier = Modifier.padding(end = 6.dp)
                ) {
                    Box(
                        modifier = Modifier.size(32.dp),
                        contentAlignment = Alignment.Center
                    ) {
                        Icon(
                            Icons.Default.Search,
                            contentDescription = "Ara ve İndir",
                            tint = if (activeTab == 1) pal.greenText else pal.textDim,
                            modifier = Modifier.size(17.dp)
                        )
                    }
                }

                // [Arkadaşlar / Jam (X)] Hapı
                Surface(
                    onClick = { activeTab = 2 },
                    shape = CircleShape,
                    color = when {
                        roomActiveOrInviting -> pal.greenSoftCard
                        activeTab == 2 -> pal.bgElevated
                        else -> pal.bgCard
                    },
                    border = BorderStroke(
                        0.75.dp,
                        when {
                            roomActiveOrInviting -> pal.greenAccent
                            activeTab == 2 -> pal.textPri.copy(alpha = 0.25f)
                            else -> pal.border
                        }
                    ),
                    modifier = Modifier.padding(end = 4.dp)
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Box {
                            Icon(
                                Icons.Default.Groups,
                                contentDescription = null,
                                tint = if (roomActiveOrInviting || activeTab == 2) pal.greenText else pal.textDim,
                                modifier = Modifier.size(15.dp)
                            )
                            if (pendingRequests.isNotEmpty()) {
                                Box(
                                    modifier = Modifier
                                        .size(6.dp)
                                        .clip(CircleShape)
                                        .background(pal.greenAccent)
                                        .align(Alignment.TopEnd)
                                )
                            }
                        }
                        Spacer(modifier = Modifier.width(5.dp))
                        Text(
                            text = when {
                                jamState.isActive -> "Jam (${jamState.totalParticipantCount})"
                                jamState.isInviting -> "Davet..."
                                else -> "Arkadaşlar"
                            },
                            color = if (roomActiveOrInviting) pal.greenText else pal.textPri,
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold,
                            maxLines = 1
                        )
                    }
                }

                // Sağ Üst Ayarlar Çark Simgesi -> Tam Panel Ayarlar Ekranını Açar
                Surface(
                    onClick = { showSettingsScreen = true },
                    shape = CircleShape,
                    color = if (showSettingsScreen) pal.greenSoftCard else pal.bgCard,
                    border = BorderStroke(0.75.dp, if (showSettingsScreen) pal.greenAccent else pal.border)
                ) {
                    Box(
                        modifier = Modifier.size(32.dp),
                        contentAlignment = Alignment.Center
                    ) {
                        Icon(
                            Icons.Default.Settings,
                            contentDescription = "Ayarlar",
                            tint = if (showSettingsScreen) pal.greenText else pal.textDim,
                            modifier = Modifier.size(18.dp)
                        )
                    }
                }
            }

            // EVRENSEL CANLI İNDİRME ÇUBUĞU
            AnimatedVisibility(visible = dlProgress.isRunning || dlProgress.isDone || dlProgress.error != null) {
                DownloadProgressBanner(
                    dlProgress = dlProgress,
                    onCancel = { downloadManager.cancelActiveDownload() },
                    onPause = { downloadManager.pauseDownloads() },
                    onResume = { downloadManager.resumeDownloads() },
                    onDismissFinished = { downloadManager.clearFinishedBanner() }
                )
            }

            // GELEN JAM DAVETİ BİLDİRİMİ
            AnimatedVisibility(visible = jamState.hasIncomingInvite) {
                Surface(
                    shape = RoundedCornerShape(12.dp),
                    color = pal.greenSoftCard,
                    border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.72f)),
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 8.dp, vertical = 4.dp)
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 12.dp, vertical = 9.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Box(
                            modifier = Modifier
                                .size(34.dp)
                                .clip(CircleShape)
                                .background(pal.greenAccent),
                            contentAlignment = Alignment.Center
                        ) {
                            Icon(Icons.Default.Headphones, contentDescription = null, tint = pal.onGreen, modifier = Modifier.size(18.dp))
                        }
                        Spacer(modifier = Modifier.width(10.dp))
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = "${jamState.inviterName} seni Canlı Jam'e davet etti!",
                                color = pal.textPri,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold
                            )
                            Text(
                                text = "Odadaki herkesle aynı saniyede canlı dinle",
                                color = pal.textDim,
                                fontSize = 11.sp
                            )
                        }
                        Spacer(modifier = Modifier.width(6.dp))
                        Box(
                            modifier = Modifier
                                .clip(CircleShape)
                                .background(pal.greenAccent)
                                .clickable { friendsManager.acceptJamInvite() }
                                .padding(horizontal = 14.dp, vertical = 6.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            Text(
                                text = "Katıl",
                                color = pal.onGreen,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.ExtraBold
                            )
                        }
                        Spacer(modifier = Modifier.width(6.dp))
                        Surface(
                            onClick = { friendsManager.rejectJamInvite() },
                            shape = CircleShape,
                            color = pal.bgElevated
                        ) {
                            Text(
                                text = "✕",
                                color = pal.textDim,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 9.dp, vertical = 6.dp)
                            )
                        }
                    }
                }
            }

            // AKTİF JAM ODASI KOMPAKT DURUM BANDI
            AnimatedVisibility(visible = activeTab != 2 && (jamState.isActive || jamState.isInviting)) {
                var bannerCodeCopied by remember { mutableStateOf(false) }
                LaunchedEffect(bannerCodeCopied) {
                    if (bannerCodeCopied) {
                        delay(2000)
                        bannerCodeCopied = false
                    }
                }
                Surface(
                    shape = RoundedCornerShape(10.dp),
                    color = pal.greenSoftCard,
                    border = BorderStroke(0.75.dp, pal.greenAccent.copy(alpha = 0.65f)),
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 8.dp, vertical = 4.dp)
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 12.dp, vertical = 7.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Box(
                            modifier = Modifier
                                .size(8.dp)
                                .clip(CircleShape)
                                .background(if (jamState.isActive) pal.greenAccent else AccentAmber)
                        )
                        Spacer(modifier = Modifier.width(8.dp))
                        Column(
                            modifier = Modifier
                                .weight(1f)
                                .clickable { activeTab = 2 }
                        ) {
                            Text(
                                text = jamState.formatHeadline(),
                                color = pal.textPri,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.Bold,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis
                            )
                            val subText = when {
                                jamState.isDownloadingTrack -> jamState.syncStatus
                                jamState.currentTrackTitle.isNotBlank() -> "${jamState.syncStatus} • ${jamState.currentTrackTitle}"
                                else -> jamState.syncStatus
                            }
                            Text(
                                text = subText,
                                color = pal.greenText,
                                fontSize = 10.sp,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis
                            )
                        }
                        if (jamState.isActive) {
                            Spacer(modifier = Modifier.width(4.dp))
                            IconButton(onClick = onPrev, modifier = Modifier.size(26.dp)) {
                                Icon(Icons.Default.SkipPrevious, contentDescription = "Önceki", tint = pal.textPri, modifier = Modifier.size(17.dp))
                            }
                            IconButton(onClick = onTogglePlay, modifier = Modifier.size(28.dp)) {
                                Icon(
                                    if (isPlaying) Icons.Default.Pause else Icons.Default.PlayArrow,
                                    contentDescription = if (isPlaying) "Duraklat" else "Devam Et",
                                    tint = pal.greenText,
                                    modifier = Modifier.size(18.dp)
                                )
                            }
                            IconButton(onClick = onNext, modifier = Modifier.size(26.dp)) {
                                Icon(Icons.Default.SkipNext, contentDescription = "Sonraki", tint = pal.textPri, modifier = Modifier.size(17.dp))
                            }
                        }
                        if (jamState.roomDisplayCode.isNotBlank()) {
                            Spacer(modifier = Modifier.width(6.dp))
                            Surface(
                                onClick = {
                                    val clipboard = context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                                    clipboard.setPrimaryClip(ClipData.newPlainText("Aurns Room Code", jamState.roomDisplayCode))
                                    bannerCodeCopied = true
                                    Toast.makeText(context, "Oda kodu kopyalandı: ${jamState.roomDisplayCode}", Toast.LENGTH_SHORT).show()
                                },
                                shape = CircleShape,
                                color = if (bannerCodeCopied) pal.greenAccent else pal.bgElevated
                            ) {
                                Text(
                                    text = if (bannerCodeCopied) "✓" else jamState.roomDisplayCode,
                                    color = if (bannerCodeCopied) pal.onGreen else pal.textPri,
                                    fontSize = 10.sp,
                                    fontWeight = FontWeight.Bold,
                                    modifier = Modifier.padding(horizontal = 9.dp, vertical = 5.dp)
                                )
                            }
                        }
                        Spacer(modifier = Modifier.width(6.dp))
                        Surface(
                            onClick = { friendsManager.leaveJamRoom() },
                            shape = CircleShape,
                            color = pal.dangerBg
                        ) {
                            Text(
                                text = if (jamState.isInviting && !jamState.isActive) "İptal" else "Ayrıl",
                                color = pal.danger,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)
                            )
                        }
                    }
                }
            }

            // 2. ANA YUVARLATILMIŞ İÇERİK KARTI
            Surface(
                modifier = Modifier
                    .fillMaxWidth()
                    .weight(1f)
                    .padding(horizontal = 6.dp),
                shape = RoundedCornerShape(12.dp),
                color = pal.bgSurface,
                border = if (pal.isLight) BorderStroke(0.75.dp, pal.borderSubtle) else null
            ) {
                when (activeTab) {
                    0 -> {
                        Column(modifier = Modifier.fillMaxSize()) {
                            AnimatedVisibility(visible = isMultiSelectMode) {
                                Surface(
                                    shape = RoundedCornerShape(10.dp),
                                    color = pal.greenSoftCard,
                                    border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.7f)),
                                    modifier = Modifier
                                        .fillMaxWidth()
                                        .padding(horizontal = 10.dp, vertical = 6.dp)
                                ) {
                                    Row(
                                        modifier = Modifier.padding(horizontal = 12.dp, vertical = 7.dp),
                                        verticalAlignment = Alignment.CenterVertically
                                    ) {
                                        Text(
                                            text = "${selectedTrackIds.size} / ${activeLibraryTracks.size} Seçildi",
                                            color = pal.textPri,
                                            fontSize = 13.sp,
                                            fontWeight = FontWeight.Bold,
                                            modifier = Modifier.weight(1f)
                                        )

                                        Surface(
                                            onClick = {
                                                selectedTrackIds = if (selectedTrackIds.size == activeLibraryTracks.size) {
                                                    emptySet()
                                                } else {
                                                    activeLibraryTracks.map { it.id }.toSet()
                                                }
                                            },
                                            shape = CircleShape,
                                            color = pal.bgElevated,
                                            modifier = Modifier.padding(end = 6.dp)
                                        ) {
                                            Text(
                                                text = if (selectedTrackIds.size == activeLibraryTracks.size && activeLibraryTracks.isNotEmpty()) "Temizle" else "Tümü",
                                                color = pal.textPri,
                                                fontSize = 11.sp,
                                                fontWeight = FontWeight.SemiBold,
                                                modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)
                                            )
                                        }

                                        if (selectedTrackIds.isNotEmpty()) {
                                            val selectedAkisTracks = remember(activeLibraryTracks, selectedTrackIds) {
                                                activeLibraryTracks.filter { it.id in selectedTrackIds && UserPlaylistStore.isOnlineKey(it.path) }
                                            }
                                            if (selectedAkisTracks.isNotEmpty()) {
                                                Surface(
                                                    onClick = {
                                                        onDownloadMultipleOnlineTracks(selectedAkisTracks)
                                                        selectedTrackIds = emptySet()
                                                        isMultiSelectMode = false
                                                    },
                                                    shape = CircleShape,
                                                    color = pal.greenAccent
                                                ) {
                                                    Text(
                                                        text = "⬇ Seçilenleri İndir (${selectedAkisTracks.size})",
                                                        color = pal.onGreen,
                                                        fontSize = 11.sp,
                                                        fontWeight = FontWeight.Bold,
                                                        modifier = Modifier.padding(horizontal = 9.dp, vertical = 5.dp)
                                                    )
                                                }
                                                Spacer(modifier = Modifier.width(4.dp))
                                            }
                                            IconButton(
                                                onClick = {
                                                    playlistPickerTracks = activeLibraryTracks.filter { it.id in selectedTrackIds }
                                                },
                                                modifier = Modifier.size(30.dp)
                                            ) {
                                                Icon(Icons.AutoMirrored.Filled.PlaylistAdd, contentDescription = "Çalma Listesine Ekle", tint = pal.greenText, modifier = Modifier.size(19.dp))
                                            }
                                            Spacer(modifier = Modifier.width(4.dp))
                                            Surface(
                                                onClick = {
                                                    val toRemove = activeLibraryTracks.filter { it.id in selectedTrackIds }
                                                    if (activePlaylist != null) {
                                                        toRemove.forEach { onRemoveTrackFromActivePlaylist(it) }
                                                    } else {
                                                        toRemove.forEach { onRemoveTrackFromList(it) }
                                                    }
                                                    selectedTrackIds = emptySet()
                                                    isMultiSelectMode = false
                                                },
                                                shape = CircleShape,
                                                color = pal.danger.copy(alpha = 0.16f),
                                                border = BorderStroke(0.75.dp, pal.danger.copy(alpha = 0.45f))
                                            ) {
                                                Row(
                                                    modifier = Modifier.padding(horizontal = 9.dp, vertical = 5.dp),
                                                    verticalAlignment = Alignment.CenterVertically
                                                ) {
                                                    Icon(
                                                        Icons.Default.PlaylistRemove,
                                                        contentDescription = null,
                                                        tint = pal.danger,
                                                        modifier = Modifier.size(14.dp)
                                                    )
                                                    Spacer(modifier = Modifier.width(3.dp))
                                                    Text(
                                                        text = "Kaldır",
                                                        color = pal.danger,
                                                        fontSize = 11.sp,
                                                        fontWeight = FontWeight.Bold
                                                    )
                                                }
                                            }
                                            Spacer(modifier = Modifier.width(4.dp))
                                            IconButton(
                                                onClick = { confirmDeleteMultipleTracks = true },
                                                modifier = Modifier.size(30.dp)
                                            ) {
                                                Icon(Icons.Default.DeleteForever, contentDescription = "Cihazdan Sil", tint = pal.danger, modifier = Modifier.size(18.dp))
                                            }
                                            Spacer(modifier = Modifier.width(2.dp))
                                        }

                                        IconButton(
                                            onClick = {
                                                isMultiSelectMode = false
                                                selectedTrackIds = emptySet()
                                            },
                                            modifier = Modifier.size(32.dp)
                                        ) {
                                            Icon(Icons.Default.Close, contentDescription = "Kapat", tint = pal.textPri, modifier = Modifier.size(18.dp))
                                        }
                                    }
                                }
                            }

                            if (tracks.isEmpty() && activePlaylist == null) {
                                Box(
                                    modifier = Modifier
                                        .fillMaxSize()
                                        .padding(24.dp),
                                    contentAlignment = Alignment.Center
                                ) {
                                    Surface(
                                        shape = RoundedCornerShape(14.dp),
                                        color = pal.bgCard,
                                        border = BorderStroke(0.75.dp, pal.border),
                                        modifier = Modifier.fillMaxWidth()
                                    ) {
                                        Column(
                                            horizontalAlignment = Alignment.CenterHorizontally,
                                            modifier = Modifier.padding(horizontal = 20.dp, vertical = 28.dp)
                                        ) {
                                            Box(
                                                modifier = Modifier
                                                    .size(48.dp)
                                                    .clip(CircleShape)
                                                    .background(pal.greenSoftPill),
                                                contentAlignment = Alignment.Center
                                            ) {
                                                Icon(
                                                    Icons.Default.MusicNote,
                                                    contentDescription = null,
                                                    tint = pal.greenText,
                                                    modifier = Modifier.size(26.dp)
                                                )
                                            }
                                            Spacer(modifier = Modifier.height(12.dp))
                                            Text(
                                                text = "Müzik Kitaplığın Hazır",
                                                color = pal.textPri,
                                                fontSize = 16.sp,
                                                fontWeight = FontWeight.Bold,
                                                textAlign = TextAlign.Center
                                            )
                                            Spacer(modifier = Modifier.height(6.dp))
                                            Text(
                                                text = "Klasör seçebilir veya Ara & İndir sekmesinden anında müzik ekleyebilirsin.",
                                                color = pal.textDim,
                                                fontSize = 12.sp,
                                                textAlign = TextAlign.Center
                                            )
                                            Spacer(modifier = Modifier.height(14.dp))
                                            Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                                Button(
                                                    onClick = { isFolderDialogOpen = true },
                                                    colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent),
                                                    shape = CircleShape
                                                ) {
                                                    Text("Klasör Seç", color = pal.onGreen, fontWeight = FontWeight.ExtraBold, fontSize = 12.sp)
                                                }
                                                OutlinedButton(
                                                    onClick = { activeTab = 1 },
                                                    shape = CircleShape,
                                                    border = BorderStroke(1.dp, pal.border)
                                                ) {
                                                    Text("Ara & İndir", color = pal.textPri, fontWeight = FontWeight.SemiBold, fontSize = 12.sp)
                                                }
                                            }
                                        }
                                    }
                                }
                            } else {
                                LazyColumn(
                                    state = lazyListState,
                                    modifier = Modifier
                                        .fillMaxSize()
                                        .onGloballyPositioned { coords ->
                                            lazyRootTopY = coords.localToRoot(Offset.Zero).y
                                        },
                                    contentPadding = PaddingValues(bottom = 18.dp)
                                ) {
                                    item(key = "library_hero_header") {
                                        Column(
                                            modifier = Modifier
                                                .fillMaxWidth()
                                                .background(
                                                    Brush.verticalGradient(
                                                        listOf(pal.heroTop, pal.bgSurface)
                                                    )
                                                )
                                        ) {
                                            Row(
                                                modifier = Modifier
                                                    .fillMaxWidth()
                                                    .padding(start = 16.dp, end = 14.dp, top = 16.dp, bottom = 10.dp),
                                                verticalAlignment = Alignment.CenterVertically
                                            ) {
                                                Column(modifier = Modifier.weight(1f)) {
                                                    Row(verticalAlignment = Alignment.CenterVertically) {
                                                        Text(
                                                            text = activePlaylist?.name ?: "Kitaplık",
                                                            color = pal.textPri,
                                                            fontSize = 24.sp,
                                                            fontWeight = FontWeight.ExtraBold,
                                                            maxLines = 1,
                                                            overflow = TextOverflow.Ellipsis,
                                                            modifier = Modifier.weight(1f, fill = false)
                                                        )
                                                        if (activePlaylist != null) {
                                                            IconButton(
                                                                onClick = {
                                                                    renamePlaylistTarget = activePlaylist
                                                                    renamePlaylistInput = activePlaylist.name
                                                                },
                                                                modifier = Modifier.size(30.dp)
                                                            ) {
                                                                Icon(Icons.Default.Edit, contentDescription = "Adlandır", tint = pal.textDim, modifier = Modifier.size(16.dp))
                                                            }
                                                            IconButton(
                                                                onClick = { deletePlaylistTarget = activePlaylist },
                                                                modifier = Modifier.size(30.dp)
                                                            ) {
                                                                Icon(Icons.Default.DeleteOutline, contentDescription = "Listeyi Sil", tint = pal.danger, modifier = Modifier.size(17.dp))
                                                            }
                                                        }
                                                    }
                                                    Spacer(modifier = Modifier.height(3.dp))
                                                    Text(
                                                        text = if (activePlaylist != null) {
                                                            "${activeLibraryTracks.size} parça • Çalma listesi"
                                                        } else if (hasCustomFolder) {
                                                            "${activeLibraryTracks.size} parça • Seçili klasör"
                                                        } else {
                                                            "${activeLibraryTracks.size} parça • Cihaz arşivi"
                                                        },
                                                        color = pal.textDim,
                                                        fontSize = 12.sp
                                                    )
                                                    val headerAkisTracks = remember(activeLibraryTracks) {
                                                        activeLibraryTracks.filter { UserPlaylistStore.isOnlineKey(it.path) }
                                                    }
                                                    if (headerAkisTracks.isNotEmpty()) {
                                                        Spacer(modifier = Modifier.height(6.dp))
                                                        Surface(
                                                            onClick = { onDownloadMultipleOnlineTracks(headerAkisTracks) },
                                                            shape = CircleShape,
                                                            color = pal.greenAccent
                                                        ) {
                                                            Text(
                                                                text = "⬇ Tümünü İndir (${headerAkisTracks.size})",
                                                                color = pal.onGreen,
                                                                fontSize = 11.sp,
                                                                fontWeight = FontWeight.Bold,
                                                                modifier = Modifier.padding(horizontal = 10.dp, vertical = 4.dp)
                                                            )
                                                        }
                                                    }
                                                }

                                                IconButton(
                                                    onClick = onToggleShuffle,
                                                    modifier = Modifier.size(38.dp)
                                                ) {
                                                    Icon(
                                                        Icons.Default.Shuffle,
                                                        contentDescription = "Karışık Çal",
                                                        tint = if (isShuffle) pal.greenText else pal.textDim,
                                                        modifier = Modifier.size(21.dp)
                                                    )
                                                }

                                                Spacer(modifier = Modifier.width(8.dp))

                                                Box(
                                                    modifier = Modifier
                                                        .size(46.dp)
                                                        .clip(CircleShape)
                                                        .background(pal.greenAccent)
                                                        .clickable {
                                                            val curInView = activeLibraryTracks.any { it.id == currentPlayingTrackId }
                                                            if (curInView) {
                                                                onTogglePlay()
                                                            } else {
                                                                val firstTrack = activeLibraryTracks.firstOrNull()
                                                                if (firstTrack != null) {
                                                                    if (UserPlaylistStore.isOnlineKey(firstTrack.path)) {
                                                                        onPlayOnlinePlaylistTrack(firstTrack)
                                                                    } else {
                                                                        val mIdx = tracks.indexOfFirst { it.id == firstTrack.id }
                                                                        if (mIdx != -1) onPlayTrack(mIdx)
                                                                    }
                                                                }
                                                            }
                                                        },
                                                    contentAlignment = Alignment.Center
                                                ) {
                                                    Icon(
                                                        imageVector = if (isPlaying) Icons.Default.Pause else Icons.Default.PlayArrow,
                                                        contentDescription = "Oynat",
                                                        tint = pal.onGreen,
                                                        modifier = Modifier.size(26.dp)
                                                    )
                                                }
                                            }

                                            // Sınırsız Çalma Listeleri yatay şeridi ("Tüm Şarkılar" + özel listeler + "+ Yeni Liste")
                                            LazyRow(
                                                contentPadding = PaddingValues(horizontal = 16.dp),
                                                horizontalArrangement = Arrangement.spacedBy(8.dp),
                                                modifier = Modifier
                                                    .fillMaxWidth()
                                                    .padding(bottom = 10.dp)
                                            ) {
                                                item(key = "pl_chip_all") {
                                                    val isAllSelected = (activePlaylistId == null)
                                                    Surface(
                                                        onClick = {
                                                            isMultiSelectMode = false
                                                            selectedTrackIds = emptySet()
                                                            onSelectPlaylist(null)
                                                        },
                                                        shape = CircleShape,
                                                        color = if (isAllSelected) pal.greenAccent else pal.bgCard,
                                                        border = BorderStroke(1.dp, if (isAllSelected) pal.greenAccent else pal.border)
                                                    ) {
                                                        Text(
                                                            text = "Tüm Şarkılar (${tracks.size})",
                                                            color = if (isAllSelected) pal.onGreen else pal.textPri,
                                                            fontSize = 12.sp,
                                                            fontWeight = FontWeight.SemiBold,
                                                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                                                        )
                                                    }
                                                }

                                                items(userPlaylists, key = { it.id }) { pl ->
                                                    val isSel = (activePlaylistId == pl.id)
                                                    Surface(
                                                        onClick = {
                                                            isMultiSelectMode = false
                                                            selectedTrackIds = emptySet()
                                                            onSelectPlaylist(pl.id)
                                                        },
                                                        shape = CircleShape,
                                                        color = if (isSel) pal.greenAccent else pal.bgCard,
                                                        border = BorderStroke(1.dp, if (isSel) pal.greenAccent else pal.border)
                                                    ) {
                                                        Text(
                                                            text = "${pl.name} (${pl.trackKeys.size})",
                                                            color = if (isSel) pal.onGreen else pal.textPri,
                                                            fontSize = 12.sp,
                                                            fontWeight = FontWeight.SemiBold,
                                                            maxLines = 1,
                                                            overflow = TextOverflow.Ellipsis,
                                                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                                                        )
                                                    }
                                                }

                                                item(key = "pl_chip_new") {
                                                    Surface(
                                                        onClick = {
                                                            createPlaylistPendingTracks = emptyList()
                                                            createPlaylistInput = ""
                                                            showCreatePlaylistDialog = true
                                                        },
                                                        shape = CircleShape,
                                                        color = pal.greenSoftPill,
                                                        border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.55f))
                                                    ) {
                                                        Text(
                                                            text = "+ Yeni Liste",
                                                            color = pal.greenText,
                                                            fontSize = 12.sp,
                                                            fontWeight = FontWeight.Bold,
                                                            modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                                                        )
                                                    }
                                                }
                                            }

                                            Row(
                                                modifier = Modifier
                                                    .fillMaxWidth()
                                                    .padding(horizontal = 18.dp, vertical = 6.dp),
                                                verticalAlignment = Alignment.CenterVertically
                                            ) {
                                                Text("#", color = pal.textMuted, fontSize = 11.sp, fontWeight = FontWeight.Bold, modifier = Modifier.width(28.dp), textAlign = TextAlign.Center)
                                                Spacer(modifier = Modifier.width(8.dp))
                                                Text("BAŞLIK", color = pal.textMuted, fontSize = 11.sp, fontWeight = FontWeight.Bold, letterSpacing = 0.8.sp, modifier = Modifier.weight(1f))
                                                Text("SÜRE", color = pal.textMuted, fontSize = 11.sp, fontWeight = FontWeight.Bold, letterSpacing = 0.8.sp, modifier = Modifier.padding(end = 44.dp))
                                            }
                                            HorizontalDivider(
                                                color = pal.divider,
                                                thickness = 0.5.dp,
                                                modifier = Modifier.padding(horizontal = 14.dp)
                                            )
                                            Spacer(modifier = Modifier.height(4.dp))
                                        }
                                    }

                                    if (activeLibraryTracks.isEmpty() && activePlaylist != null) {
                                        item(key = "empty_custom_playlist") {
                                            Surface(
                                                shape = RoundedCornerShape(14.dp),
                                                color = pal.bgCard,
                                                border = BorderStroke(0.75.dp, pal.border),
                                                modifier = Modifier
                                                    .fillMaxWidth()
                                                    .padding(horizontal = 16.dp, vertical = 18.dp)
                                            ) {
                                                Column(
                                                    horizontalAlignment = Alignment.CenterHorizontally,
                                                    modifier = Modifier.padding(horizontal = 18.dp, vertical = 22.dp)
                                                ) {
                                                    Icon(Icons.AutoMirrored.Filled.PlaylistAdd, contentDescription = null, tint = pal.greenText, modifier = Modifier.size(30.dp))
                                                    Spacer(modifier = Modifier.height(10.dp))
                                                    Text(
                                                        text = "\"${activePlaylist.name}\" Henüz Boş",
                                                        color = pal.textPri,
                                                        fontSize = 15.sp,
                                                        fontWeight = FontWeight.Bold,
                                                        textAlign = TextAlign.Center
                                                    )
                                                    Spacer(modifier = Modifier.height(4.dp))
                                                    Text(
                                                        text = "Tüm Şarkılar'dan herhangi bir parçanın ⋮ menüsüne basarak bu listeye ekleyebilirsin.",
                                                        color = pal.textDim,
                                                        fontSize = 12.sp,
                                                        textAlign = TextAlign.Center
                                                    )
                                                    Spacer(modifier = Modifier.height(12.dp))
                                                    OutlinedButton(
                                                        onClick = { onSelectPlaylist(null) },
                                                        shape = CircleShape,
                                                        border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.7f))
                                                    ) {
                                                        Text("Tüm Şarkılar'a Dön", color = pal.greenText, fontSize = 12.sp, fontWeight = FontWeight.Bold)
                                                    }
                                                }
                                            }
                                        }
                                    } else {
                                        itemsIndexed(activeLibraryTracks, key = { _, track -> track.id }) { index, track ->
                                            val isCurrent = (track.id == currentPlayingTrackId)
                                            val isDragging = (track.id == draggingTrackId)
                                            val isSelected = (track.id in selectedTrackIds)
                                            TrackRowItem(
                                                index = index,
                                                track = track,
                                                isCurrent = isCurrent,
                                                isPlaying = isPlaying,
                                                isDragging = isDragging,
                                                dragOffsetY = if (isDragging) dragOffsetY else 0f,
                                                isMultiSelectMode = isMultiSelectMode,
                                                isSelected = isSelected,
                                                onClick = {
                                                    if (isMultiSelectMode) {
                                                        selectedTrackIds = if (isSelected) selectedTrackIds - track.id else selectedTrackIds + track.id
                                                    } else if (UserPlaylistStore.isOnlineKey(track.path)) {
                                                        onPlayOnlinePlaylistTrack(track)
                                                    } else {
                                                        val masterIdx = tracks.indexOfFirst { it.id == track.id }
                                                        if (masterIdx != -1) onPlayTrack(masterIdx)
                                                    }
                                                },
                                                onOpenMenu = {
                                                    if (!isMultiSelectMode) {
                                                        contextMenuTrack = track
                                                    }
                                                },
                                                onDownloadTrack = if (UserPlaylistStore.isOnlineKey(track.path)) {
                                                    { onDownloadOnlineTrack(track) }
                                                } else null,
                                                onDragStartRoot = { rootY ->
                                                    if (!isMultiSelectMode) {
                                                        val curInfo = lazyListState.layoutInfo.visibleItemsInfo.firstOrNull { it.key == track.id }
                                                        draggingTrackId = track.id
                                                        dragPointerRootY = rootY
                                                        dragGrabOffsetY = if (curInfo != null) {
                                                            (curInfo.offset + curInfo.size * 0.5f) - (rootY - lazyRootTopY)
                                                        } else {
                                                            0f
                                                        }
                                                        dragOffsetY = 0f
                                                        haptic.performHapticFeedback(HapticFeedbackType.LongPress)
                                                    }
                                                },
                                                onDragMoveRoot = { rootY ->
                                                    if (!isMultiSelectMode && draggingTrackId == track.id) {
                                                        dragPointerRootY = rootY
                                                        syncDragPositionAndReorder()
                                                    }
                                                },
                                                onDragEnd = {
                                                    if (draggingTrackId != null) {
                                                        draggingTrackId = null
                                                        dragOffsetY = 0f
                                                        dragGrabOffsetY = 0f
                                                        onMoveCommit()
                                                    }
                                                }
                                            )
                                        }
                                    }
                                }
                            }
                        }
                    }

                    1 -> {
                        val activeNowTrack = tracks.getOrNull(currentTrackIndex) ?: activeOnlineTrack
                        HybridSearchTab(
                            searchQuery = searchQuery,
                            onSearchQueryChange = { searchQuery = it },
                            tracks = tracks,
                            dlProgress = dlProgress,
                            currentPlayingTrack = activeNowTrack,
                            loadingStreamVideoId = loadingStreamVideoId,
                            isPlaying = isPlaying,
                            onPlayLocalTrack = { realIdx -> onPlayTrack(realIdx) },
                            onStreamYoutube = onStreamYoutube,
                            onDownloadYoutube = { res ->
                                val existingIdx = MusicScanner.findExactLocalTrackForYoutube(tracks, res.title, res.videoId)
                                if (existingIdx >= 0) {
                                    onPlayTrack(existingIdx)
                                } else {
                                    downloadManager.startDownload(res.videoId, res.title, res.artist)
                                }
                            },
                            onAddYoutubeToPlaylist = { res ->
                                val existingIdx = MusicScanner.findExactLocalTrackForYoutube(tracks, res.title, res.videoId)
                                val target = if (existingIdx >= 0) tracks[existingIdx]
                                    else UserPlaylistStore.buildOnlineYoutubeTrack(res.videoId, res.title, res.artist)
                                if (target != null) {
                                    playlistPickerTracks = listOf(target)
                                }
                            }
                        )
                    }

                    else -> {
                        FriendsPanelScreen(
                            friendsManager = friendsManager,
                            isEmbedded = true,
                            onSetJamKeepDownloads = onSetJamKeepDownloads,
                            onClose = { activeTab = 0 }
                        )
                    }
                }
            }

            // 3. ALT SABİT MİNİ-PLAYER + 3 SEKMELİ NAVİGASYON BAR
            val activePlaybackTrack = tracks.getOrNull(currentTrackIndex) ?: activeOnlineTrack
            Column(
                modifier = Modifier
                    .fillMaxWidth()
                    .background(pal.bgShell)
                    .navigationBarsPadding()
            ) {
                MiniPlayerDock(
                    track = activePlaybackTrack,
                    isPlaying = isPlaying,
                    isJamActive = roomActiveOrInviting,
                    currentPositionFlow = currentPositionFlow,
                    durationFlow = durationFlow,
                    onOpenNowPlaying = { showNowPlayingSheet = true },
                    onTogglePlay = onTogglePlay,
                    onNext = onNext,
                    onPrev = onPrev
                )

                SpotifyBottomBar(
                    activeTab = activeTab,
                    pendingCount = pendingRequests.size,
                    isJamActive = roomActiveOrInviting,
                    onSelectTab = { activeTab = it }
                )
            }
        }

        // TAM PANEL AYARLAR EKRANI (← Geri ile önceki ekrana döner)
        AnimatedVisibility(
            visible = showSettingsScreen,
            enter = slideInHorizontally(initialOffsetX = { it }) + fadeIn(tween(180)),
            exit = slideOutHorizontally(targetOffsetX = { it }) + fadeOut(tween(150)),
            modifier = Modifier.fillMaxSize()
        ) {
            SettingsScreen(
                installedVersion = installedVersion,
                hasCustomFolder = hasCustomFolder,
                isLightTheme = isLightTheme,
                trackCount = tracks.size,
                tracks = tracks.toList(),
                userPlaylists = userPlaylists,
                friendsManager = friendsManager,
                onBack = { showSettingsScreen = false },
                onSetLightTheme = onSetLightTheme,
                onOpenFolderDialog = { isFolderDialogOpen = true },
                onImportPlaylist = { showSettingsScreen = false; onImportPlaylist() },
                onImportSpotifyPlaylist = { spData, dlAll ->
                    showSettingsScreen = false
                    activeTab = 0
                    onImportSpotifyPlaylist(spData, dlAll)
                },
                onExportPlaylist = { pl -> showSettingsScreen = false; onExportPlaylist(pl) },
                onClearList = { showSettingsScreen = false; onClearTracks() },
                onCheckUpdates = { isUpdateDialogOpen = true }
            )
        }

        // TAM EKRAN ŞİMDİ ÇALIYOR MODALI (Mini-Player'a Dokununca Açılır)
        AnimatedVisibility(
            visible = showNowPlayingSheet,
            enter = slideInVertically(initialOffsetY = { it }) + fadeIn(tween(180)),
            exit = slideOutVertically(targetOffsetY = { it }) + fadeOut(tween(150)),
            modifier = Modifier.fillMaxSize()
        ) {
            NowPlayingSheet(
                track = tracks.getOrNull(currentTrackIndex) ?: activeOnlineTrack,
                isPlaying = isPlaying,
                isShuffle = isShuffle,
                repeatMode = repeatMode,
                isMuted = isMuted,
                isJamActive = jamState.isActive || jamState.isInviting,
                jamParticipants = jamState.totalParticipantCount,
                currentPositionFlow = currentPositionFlow,
                durationFlow = durationFlow,
                onDismiss = { showNowPlayingSheet = false },
                onTogglePlay = onTogglePlay,
                onNext = onNext,
                onPrev = onPrev,
                onToggleShuffle = onToggleShuffle,
                onToggleRepeat = onToggleRepeat,
                onToggleMute = onToggleMute,
                onSeek = onSeek,
                onOpenMenu = { tracks.getOrNull(currentTrackIndex)?.let { contextMenuTrack = it } },
                onOpenJam = {
                    showNowPlayingSheet = false
                    activeTab = 2
                },
                onShare = { tracks.getOrNull(currentTrackIndex)?.let(onShareSingleTrack) }
            )
        }

        // MÜZİK KLASÖRÜ SEÇİM DİYALOĞU (Özel koyu-mavi cam modal)
        if (isFolderDialogOpen) {
            AurnsGlassModal(
                onDismissRequest = { isFolderDialogOpen = false },
                title = {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Icon(Icons.Default.FolderOpen, contentDescription = null, tint = GlassTextAccent)
                        Spacer(modifier = Modifier.width(8.dp))
                        Text("Müzik Klasörü Seç", color = GlassTextPrimary, fontSize = 16.sp, fontWeight = FontWeight.Bold)
                    }
                },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                        Text(
                            text = if (hasCustomFolder) "Şu an özel seçilmiş bir klasörü dinliyorsunuz."
                                   else "Şu an cihazdaki tüm müzik arşivini tarıyorsunuz.",
                            color = GlassTextSecondary,
                            fontSize = 12.sp
                        )
                        Surface(
                            onClick = {
                                isFolderDialogOpen = false
                                onPickSpecificFolder()
                            },
                            shape = RoundedCornerShape(10.dp),
                            color = GlassCardBg,
                            border = BorderStroke(1.dp, GlassTextAccent)
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(12.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Icon(Icons.Default.FolderOpen, contentDescription = null, tint = GlassTextAccent)
                                Spacer(modifier = Modifier.width(10.dp))
                                Column(modifier = Modifier.weight(1f)) {
                                    Text("Belirli Klasör Seç", color = GlassTextPrimary, fontSize = 13.sp, fontWeight = FontWeight.Bold, maxLines = 1)
                                    Text("Yalnızca seçilen klasördeki parçaları yükler", color = GlassTextMuted, fontSize = 11.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                                }
                            }
                        }
                        Surface(
                            onClick = {
                                isFolderDialogOpen = false
                                onScanAllDeviceMusic()
                            },
                            shape = RoundedCornerShape(10.dp),
                            color = GlassCardBg,
                            border = BorderStroke(1.dp, GlassCardBorder)
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(12.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Icon(Icons.Default.LibraryMusic, contentDescription = null, tint = GlassTextAccent)
                                Spacer(modifier = Modifier.width(10.dp))
                                Column(modifier = Modifier.weight(1f)) {
                                    Text("Tüm Cihaz Müziklerini Tara", color = GlassTextPrimary, fontSize = 13.sp, fontWeight = FontWeight.Bold, maxLines = 1)
                                    Text("İndirilen ve yerel tüm müzikleri tarar", color = GlassTextMuted, fontSize = 11.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                                }
                            }
                        }
                    }
                },
                confirmButton = {
                    TextButton(onClick = { isFolderDialogOpen = false }) {
                        Text("Kapat", color = GlassTextMuted)
                    }
                }
            )
        }

        // PARÇA SAĞ TIK / UZUN BASMA MENÜSÜ
        contextMenuTrack?.let { selectedTrack ->
            val (dispSong, dispArtist) = remember(selectedTrack.id, selectedTrack.title, selectedTrack.artist) {
                splitDisplaySongAndArtist(selectedTrack)
            }
            ModalBottomSheet(
                onDismissRequest = { contextMenuTrack = null },
                containerColor = pal.bgSurface,
                dragHandle = { BottomSheetDefaults.DragHandle(color = pal.border) }
            ) {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .navigationBarsPadding()
                        .padding(horizontal = 16.dp, vertical = 6.dp)
                ) {
                    Text(
                        text = dispSong,
                        color = pal.textPri,
                        fontSize = 15.sp,
                        fontWeight = FontWeight.Bold,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                    Text(
                        text = dispArtist,
                        color = pal.greenText,
                        fontSize = 12.sp,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                    Spacer(modifier = Modifier.height(12.dp))
                    HorizontalDivider(color = pal.divider, thickness = 0.5.dp)
                    Spacer(modifier = Modifier.height(6.dp))

                    TrackContextActionRow(
                        icon = Icons.Default.PlayArrow,
                        label = "Şimdi Çal",
                        tint = pal.greenText
                    ) {
                        val realIdx = tracks.indexOfFirst { it.id == selectedTrack.id }
                        contextMenuTrack = null
                        if (realIdx != -1) onPlayTrack(realIdx)
                    }

                    TrackContextActionRow(
                        icon = Icons.AutoMirrored.Filled.PlaylistAdd,
                        label = "Çalma Listesine Ekle",
                        tint = pal.greenText
                    ) {
                        val tr = selectedTrack
                        contextMenuTrack = null
                        playlistPickerTracks = listOf(tr)
                    }

                    if (activePlaylist != null) {
                        TrackContextActionRow(
                            icon = Icons.Default.PlaylistRemove,
                            label = "Bu Çalma Listesinden Çıkar",
                            tint = pal.textDim
                        ) {
                            val tr = selectedTrack
                            contextMenuTrack = null
                            onRemoveTrackFromActivePlaylist(tr)
                        }
                    }

                    TrackContextActionRow(
                        icon = Icons.Default.Checklist,
                        label = "Birden Fazla Seç",
                        tint = pal.greenText
                    ) {
                        val tr = selectedTrack
                        contextMenuTrack = null
                        isMultiSelectMode = true
                        selectedTrackIds = setOf(tr.id)
                    }

                    TrackContextActionRow(
                        icon = Icons.Default.Share,
                        label = "Parçayı Paylaş",
                        tint = pal.greenText
                    ) {
                        val tr = selectedTrack
                        contextMenuTrack = null
                        onShareSingleTrack(tr)
                    }

                    TrackContextActionRow(
                        icon = Icons.Default.PlaylistRemove,
                        label = "Kitaplıktan Kaldır",
                        tint = pal.textDim
                    ) {
                        val tr = selectedTrack
                        contextMenuTrack = null
                        onRemoveTrackFromList(tr)
                    }

                    TrackContextActionRow(
                        icon = Icons.Default.DeleteForever,
                        label = "Cihazdan Sil",
                        tint = pal.danger
                    ) {
                        val tr = selectedTrack
                        contextMenuTrack = null
                        confirmDeleteTrack = tr
                    }

                    Spacer(modifier = Modifier.height(12.dp))
                }
            }
        }

        // ÇALMA LİSTESİNE EKLE SEÇİCİ DİYALOĞU
        playlistPickerTracks?.let { pendingTracks ->
            AurnsGlassModal(
                onDismissRequest = { playlistPickerTracks = null },
                title = {
                    Text(
                        text = if (pendingTracks.size == 1) "Çalma Listesine Ekle" else "${pendingTracks.size} Parçayı Listeye Ekle",
                        color = GlassTextPrimary,
                        fontSize = 16.sp,
                        fontWeight = FontWeight.Bold
                    )
                },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Surface(
                            onClick = {
                                playlistPickerTracks = null
                                createPlaylistPendingTracks = pendingTracks
                                createPlaylistInput = ""
                                showCreatePlaylistDialog = true
                            },
                            shape = RoundedCornerShape(10.dp),
                            color = GlassCardSelectedBg,
                            border = BorderStroke(1.dp, GlassTextAccent)
                        ) {
                            Row(
                                modifier = Modifier.fillMaxWidth().padding(12.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Icon(Icons.AutoMirrored.Filled.PlaylistAdd, contentDescription = null, tint = GlassTextAccent, modifier = Modifier.size(20.dp))
                                Spacer(modifier = Modifier.width(10.dp))
                                Text("+ Yeni Çalma Listesi Oluştur", color = GlassTextAccent, fontSize = 13.sp, fontWeight = FontWeight.Bold)
                            }
                        }

                        if (userPlaylists.isEmpty()) {
                            Text("Henüz özel çalma listen yok. Yukarıdan yeni bir liste oluşturabilirsin.", color = GlassTextMuted, fontSize = 12.sp)
                        } else {
                            userPlaylists.forEach { pl ->
                                val alreadyAll = pendingTracks.isNotEmpty() && pendingTracks.all { tr ->
                                    val k = UserPlaylistStore.trackKeyFor(tr)
                                    k in pl.trackKeys || tr.uri.toString() in pl.trackKeys
                                }
                                Surface(
                                    onClick = {
                                        onAddTracksToPlaylist(pl.id, pendingTracks)
                                        playlistPickerTracks = null
                                        if (isMultiSelectMode) {
                                            isMultiSelectMode = false
                                            selectedTrackIds = emptySet()
                                        }
                                    },
                                    shape = RoundedCornerShape(10.dp),
                                    color = if (alreadyAll) GlassCardSelectedBg else GlassCardBg,
                                    border = BorderStroke(1.dp, if (alreadyAll) GlassTextAccent else GlassCardBorder)
                                ) {
                                    Row(
                                        modifier = Modifier.fillMaxWidth().padding(12.dp),
                                        verticalAlignment = Alignment.CenterVertically
                                    ) {
                                        Icon(
                                            imageVector = if (alreadyAll) Icons.Default.Check else Icons.AutoMirrored.Filled.QueueMusic,
                                            contentDescription = null,
                                            tint = if (alreadyAll) GlassTextAccent else GlassTextSecondary,
                                            modifier = Modifier.size(18.dp)
                                        )
                                        Spacer(modifier = Modifier.width(10.dp))
                                        Text(pl.name, color = GlassTextPrimary, fontSize = 13.sp, fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1f), maxLines = 1, overflow = TextOverflow.Ellipsis)
                                        Text("${pl.trackKeys.size}", color = GlassTextMuted, fontSize = 12.sp)
                                    }
                                }
                            }
                        }
                    }
                },
                confirmButton = {
                    TextButton(onClick = { playlistPickerTracks = null }) {
                        Text("Kapat", color = GlassTextMuted)
                    }
                }
            )
        }

        // YENİ ÇALMA LİSTESİ OLUŞTURMA DİYALOĞU
        if (showCreatePlaylistDialog) {
            AurnsGlassModal(
                onDismissRequest = {
                    showCreatePlaylistDialog = false
                    createPlaylistPendingTracks = emptyList()
                },
                title = { Text("Yeni Çalma Listesi", color = GlassTextPrimary, fontWeight = FontWeight.Bold) },
                text = {
                    OutlinedTextField(
                        value = createPlaylistInput,
                        onValueChange = { createPlaylistInput = it },
                        singleLine = true,
                        placeholder = { Text("Örn. Gece Sürüşü", color = GlassTextMuted) },
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedBorderColor = GlassTextAccent,
                            unfocusedBorderColor = GlassCardBorder,
                            focusedTextColor = GlassTextPrimary,
                            unfocusedTextColor = GlassTextPrimary
                        ),
                        modifier = Modifier.fillMaxWidth()
                    )
                },
                confirmButton = {
                    Button(
                        onClick = {
                            val name = createPlaylistInput.trim()
                            if (name.isNotEmpty()) {
                                onCreatePlaylist(name, createPlaylistPendingTracks)
                                showCreatePlaylistDialog = false
                                createPlaylistPendingTracks = emptyList()
                                if (isMultiSelectMode) {
                                    isMultiSelectMode = false
                                    selectedTrackIds = emptySet()
                                }
                            }
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                    ) {
                        Text("Oluştur", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = {
                        showCreatePlaylistDialog = false
                        createPlaylistPendingTracks = emptyList()
                    }) {
                        Text("Vazgeç", color = GlassTextMuted)
                    }
                }
            )
        }

        // ÇALMA LİSTESİ ADLANDIRMA DİYALOĞU
        renamePlaylistTarget?.let { targetPl ->
            AurnsGlassModal(
                onDismissRequest = { renamePlaylistTarget = null },
                title = { Text("Listeyi Adlandır", color = GlassTextPrimary, fontWeight = FontWeight.Bold) },
                text = {
                    OutlinedTextField(
                        value = renamePlaylistInput,
                        onValueChange = { renamePlaylistInput = it },
                        singleLine = true,
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedBorderColor = GlassTextAccent,
                            unfocusedBorderColor = GlassCardBorder,
                            focusedTextColor = GlassTextPrimary,
                            unfocusedTextColor = GlassTextPrimary
                        ),
                        modifier = Modifier.fillMaxWidth()
                    )
                },
                confirmButton = {
                    Button(
                        onClick = {
                            val name = renamePlaylistInput.trim()
                            if (name.isNotEmpty()) {
                                onRenamePlaylist(targetPl.id, name)
                                renamePlaylistTarget = null
                            }
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                    ) {
                        Text("Kaydet", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = { renamePlaylistTarget = null }) {
                        Text("Vazgeç", color = GlassTextMuted)
                    }
                }
            )
        }

        // ÇALMA LİSTESİNİ SİLME ONAYI
        deletePlaylistTarget?.let { targetPl ->
            AurnsGlassModal(
                onDismissRequest = { deletePlaylistTarget = null },
                title = { Text("Çalma Listesi Silinsin mi?", color = GlassTextPrimary, fontWeight = FontWeight.Bold) },
                text = {
                    Text(
                        "\"${targetPl.name}\" listesi silinecek. Müzik dosyaların cihazında korunmaya devam eder.",
                        color = GlassTextSecondary,
                        fontSize = 13.sp
                    )
                },
                confirmButton = {
                    Button(
                        onClick = {
                            onDeletePlaylist(targetPl.id)
                            deletePlaylistTarget = null
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.danger)
                    ) {
                        Text("Sil", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = { deletePlaylistTarget = null }) {
                        Text("Vazgeç", color = GlassTextMuted)
                    }
                }
            )
        }

        if (confirmDeleteMultipleTracks && selectedTrackIds.isNotEmpty()) {
            val count = selectedTrackIds.size
            AurnsGlassModal(
                onDismissRequest = { confirmDeleteMultipleTracks = false },
                title = { Text("Seçilen $count Parça Silinsin mi?", color = GlassTextPrimary, fontWeight = FontWeight.Bold) },
                text = {
                    Text(
                        "Seçtiğiniz $count müzik parçası cihazınızdan kalıcı olarak silinecek.",
                        color = GlassTextSecondary,
                        fontSize = 13.sp
                    )
                },
                confirmButton = {
                    Button(
                        onClick = {
                            val toDelete = tracks.filter { it.id in selectedTrackIds }
                            toDelete.forEach { onDeleteTrackFromDevice(it) }
                            selectedTrackIds = emptySet()
                            confirmDeleteMultipleTracks = false
                            isMultiSelectMode = false
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.danger)
                    ) {
                        Text("Cihazdan Sil ($count)", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = { confirmDeleteMultipleTracks = false }) {
                        Text("Vazgeç", color = GlassTextMuted)
                    }
                }
            )
        }

        confirmDeleteTrack?.let { target ->
            AurnsGlassModal(
                onDismissRequest = { confirmDeleteTrack = null },
                title = { Text("Cihazdan Silinsin mi?", color = GlassTextPrimary, fontWeight = FontWeight.Bold) },
                text = {
                    Text(
                        "'${target.title}' parçası cihazınızdan kalıcı olarak silinecek.",
                        color = GlassTextSecondary,
                        fontSize = 13.sp
                    )
                },
                confirmButton = {
                    Button(
                        onClick = {
                            val tr = target
                            confirmDeleteTrack = null
                            onDeleteTrackFromDevice(tr)
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.danger)
                    ) {
                        Text("Sil", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = { confirmDeleteTrack = null }) {
                        Text("Vazgeç", color = GlassTextMuted)
                    }
                }
            )
        }

        startupUpdateInfo?.let { (newVer, changelog) ->
            AurnsGlassModal(
                onDismissRequest = { startupUpdateInfo = null },
                title = {
                    Row(verticalAlignment = Alignment.CenterVertically) {
                        Icon(Icons.Default.SystemUpdate, contentDescription = null, tint = GlassTextAccent)
                        Spacer(modifier = Modifier.width(8.dp))
                        Text("ΛURNS Güncellemesi", color = GlassTextPrimary, fontSize = 16.sp, fontWeight = FontWeight.Bold)
                    }
                },
                text = {
                    Column {
                        Text(
                            "Yeni bir ΛURNS sürümü mevcut!\n\nMevcut Sürüm: v$installedVersion\nYeni Sürüm: v$newVer",
                            color = GlassTextAccent,
                            fontSize = 13.sp,
                            fontWeight = FontWeight.Bold
                        )
                        if (changelog.isNotBlank()) {
                            Spacer(modifier = Modifier.height(8.dp))
                            Text(changelog, color = GlassTextSecondary, fontSize = 12.sp)
                        }
                    }
                },
                confirmButton = {
                    Button(
                        onClick = {
                            startupUpdateInfo = null
                            onStartAppUpdate(newVer)
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                    ) {
                        Text("Şimdi Güncelle", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = { startupUpdateInfo = null }) {
                        Text("Daha Sonra", color = GlassTextMuted)
                    }
                }
            )
        }

        // JSON ÇALMA LİSTESİ İÇE AKTARMA SEÇİM MODALI (R3)
        pendingJsonImportChoices?.let { parsedJsonList ->
            val firstPl = parsedJsonList.first()
            val totalTracks = parsedJsonList.sumOf { it.rawEntries.size }
            AurnsGlassModal(
                onDismissRequest = onDismissJsonImport,
                title = {
                    Text(
                        text = if (parsedJsonList.size == 1) "\"${firstPl.name}\" ($totalTracks şarkı)" else "${parsedJsonList.size} Liste ($totalTracks şarkı)",
                        color = GlassTextPrimary,
                        fontWeight = FontWeight.Bold
                    )
                },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                        Text(
                            "Bu çalma listesi nasıl eklensin?\n\n• Sadece Ekle (İndirmeden Çal): Depolama harcamaz, tıklayınca çevrimiçi çalar.\n• İndir ve Listeye Ekle: Eksik şarkılar cihazına indirilir.",
                            color = GlassTextSecondary,
                            fontSize = 13.sp
                        )
                        Button(
                            onClick = { onConfirmJsonImport(parsedJsonList, false) },
                            colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Text("Sadece Ekle (İndirmeden Çal)", color = Color.White, fontWeight = FontWeight.Bold)
                        }
                        OutlinedButton(
                            onClick = { onConfirmJsonImport(parsedJsonList, true) },
                            border = BorderStroke(1.dp, GlassTextAccent),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Text("İndir ve Listeye Ekle", color = GlassTextAccent, fontWeight = FontWeight.Bold)
                        }
                    }
                },
                dismissButton = {
                    TextButton(onClick = onDismissJsonImport) {
                        Text("Vazgeç", color = GlassTextMuted)
                    }
                }
            )
        }

        // JAM SIRASINDA MÜZİK TERCİHİ SORMA MODALI (R1: 0=Bana Sor -> 1/2/3)
        pendingJamRuntimeAskTitle?.let { songTitle ->
            AurnsGlassModal(
                onDismissRequest = onDismissJamRuntimeAsk,
                title = {
                    Text("Jam Müzik Tercihi", color = GlassTextPrimary, fontWeight = FontWeight.Bold)
                },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text(
                            "\"$songTitle\" cihazınızda yok. Bu Jam oturumunda şarkılar nasıl çalınsın?",
                            color = GlassTextSecondary,
                            fontSize = 13.sp
                        )
                        val choices = listOf(
                            1 to "1: İndirmeden Akıştan Çal",
                            2 to "2: İndir ve Kütüphanede Kalsın",
                            3 to "3: İndir ama Jam Bitince Sil"
                        )
                        choices.forEach { (code, label) ->
                            Surface(
                                onClick = { onSelectJamRuntimePref(code) },
                                shape = RoundedCornerShape(10.dp),
                                color = GlassCardBg,
                                border = BorderStroke(1.dp, GlassCardBorder),
                                modifier = Modifier.fillMaxWidth()
                            ) {
                                Text(
                                    text = label,
                                    color = GlassTextPrimary,
                                    fontSize = 13.sp,
                                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp)
                                )
                            }
                        }
                    }
                },
                dismissButton = {
                    TextButton(onClick = onDismissJamRuntimeAsk) {
                        Text("Kapat", color = GlassTextMuted)
                    }
                }
            )
        }

        if (isUpdateDialogOpen) {
            LiveUpdateDialog(
                onDismiss = { isUpdateDialogOpen = false },
                onStartUpdate = { ver ->
                    isUpdateDialogOpen = false
                    onStartAppUpdate(ver)
                }
            )
        }
    }
}

@Composable
private fun TrackContextActionRow(
    icon: ImageVector,
    label: String,
    tint: Color,
    onClick: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .clickable(onClick = onClick)
            .padding(horizontal = 10.dp, vertical = 11.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Icon(icon, contentDescription = null, tint = tint, modifier = Modifier.size(20.dp))
        Spacer(modifier = Modifier.width(12.dp))
        Text(
            text = label,
            color = if (tint == pal.danger) tint else pal.textPri,
            fontSize = 14.sp,
            fontWeight = FontWeight.Medium
        )
    }
}

@Composable
fun LiveUpdateDialog(
    onDismiss: () -> Unit,
    onStartUpdate: (String) -> Unit
) {
    val pal = LocalAurnsPalette.current
    val context = LocalContext.current
    val installedVersion = remember(context) { resolveInstalledAppVersion(context) }
    var checking by remember { mutableStateOf(true) }
    var hasUpdate by remember { mutableStateOf(false) }
    var remoteVersion by remember { mutableStateOf(installedVersion) }
    var notes by remember { mutableStateOf("") }
    var checkError by remember { mutableStateOf(false) }

    LaunchedEffect(Unit) {
        val meta = withContext(Dispatchers.IO) { fetchRemoteUpdateMetadata(installedVersion) }
        if (meta != null) {
            remoteVersion = meta.version
            notes = meta.changelog
            hasUpdate = meta.hasUpdate
            checkError = false
        } else {
            checkError = true
        }
        checking = false
    }

    AurnsGlassModal(
        onDismissRequest = onDismiss,
        title = {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Default.SystemUpdate, contentDescription = null, tint = GlassTextAccent)
                Spacer(modifier = Modifier.width(8.dp))
                Text("Güncellemeleri Denetle", color = GlassTextPrimary, fontSize = 16.sp, fontWeight = FontWeight.Bold)
            }
        },
        text = {
            if (checking) {
                Row(verticalAlignment = Alignment.CenterVertically, modifier = Modifier.padding(vertical = 8.dp)) {
                    CircularProgressIndicator(modifier = Modifier.size(22.dp), color = GlassTextAccent, strokeWidth = 2.dp)
                    Spacer(modifier = Modifier.width(12.dp))
                    Text("Sunucudan son sürüm kontrol ediliyor...", color = GlassTextSecondary, fontSize = 13.sp)
                }
            } else if (checkError) {
                Text(
                    "Güncelleme sunucusuna şu an ulaşılamadı.\nMevcut sürümünüz: v$installedVersion",
                    color = GlassTextSecondary,
                    fontSize = 13.sp
                )
            } else if (hasUpdate) {
                Column {
                    Text(
                        "Yeni sürüm bulundu: v$remoteVersion (Mevcut: v$installedVersion)",
                        color = GlassTextAccent,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Bold
                    )
                    if (notes.isNotBlank()) {
                        Spacer(modifier = Modifier.height(8.dp))
                        Text(notes, color = GlassTextSecondary, fontSize = 12.sp)
                    }
                }
            } else {
                Column {
                    Text(
                        "✓ En güncel sürümü kullanıyorsunuz (v$installedVersion).",
                        color = GlassTextAccent,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Bold
                    )
                    if (notes.isNotBlank()) {
                        Spacer(modifier = Modifier.height(8.dp))
                        Text(notes, color = GlassTextSecondary, fontSize = 12.sp)
                    }
                }
            }
        },
        confirmButton = {
            if (!checking && hasUpdate) {
                Button(
                    onClick = { onStartUpdate(remoteVersion) },
                    colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                ) {
                    Text("Şimdi Güncelle", color = Color.White, fontWeight = FontWeight.Bold)
                }
            } else {
                TextButton(onClick = onDismiss) {
                    Text("Tamam", color = GlassTextAccent, fontWeight = FontWeight.Bold)
                }
            }
        },
        dismissButton = {
            if (!checking && hasUpdate) {
                TextButton(onClick = onDismiss) {
                    Text("Daha Sonra", color = GlassTextMuted)
                }
            }
        }
    )
}
