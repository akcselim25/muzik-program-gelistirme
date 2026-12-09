package com.aurns.player.ui

import android.media.MediaMetadataRetriever
import android.util.LruCache
import androidx.compose.animation.core.*
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectHorizontalDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.gestures.detectDragGesturesAfterLongPress
import androidx.compose.ui.zIndex
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.VolumeOff
import androidx.compose.material.icons.automirrored.filled.VolumeUp
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.graphicsLayer
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.layout.LayoutCoordinates
import androidx.compose.ui.layout.onGloballyPositioned
import androidx.compose.ui.layout.onSizeChanged
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import coil.compose.AsyncImage
import coil.request.ImageRequest
import coil.size.Scale as CoilScale
import com.aurns.player.data.Track
import com.aurns.player.downloader.DownloadProgress
import com.aurns.player.ui.theme.*
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.delay
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.withContext
import java.io.File

// ==================== ÇEKMECE MENÜ & OYNATICI BİLEŞENLERİ ====================

// Görüntüleme Anında "Sanatçı - Şarkı" Ayırıcı (Windows Playlist_SplitArtistSong ile %100 Birebir)
internal fun splitDisplaySongAndArtist(track: Track): Pair<String, String> {
    val full = track.title.trim()
    val dash = full.indexOf(" - ")
    if (dash in 1 until (full.length - 3)) {
        val leftArtist = full.substring(0, dash).trim()
        val rightSong = full.substring(dash + 3).trim()
        if (rightSong.isNotEmpty()) {
            val dispArtist = if (
                track.artist.isNotBlank() &&
                track.artist != "Yerel Parça" &&
                track.artist != "İndirilen Parça"
            ) {
                track.artist
            } else {
                leftArtist
            }
            return rightSong to dispArtist
        }
    }
    val fallbackArtist = track.artist.ifBlank { "Yerel Parça" }
    return full to fallbackArtist
}

@Composable
fun TrackRowItem(
    index: Int,
    track: Track,
    isCurrent: Boolean,
    isPlaying: Boolean,
    isDragging: Boolean = false,
    dragOffsetY: Float = 0f,
    isMultiSelectMode: Boolean = false,
    isSelected: Boolean = false,
    onClick: () -> Unit,
    onOpenMenu: () -> Unit,
    onDownloadTrack: (() -> Unit)? = null,
    onDragStartRoot: (Float) -> Unit = {},
    onDragMoveRoot: (Float) -> Unit = {},
    onDragEnd: () -> Unit = {}
) {
    val pal = LocalAurnsPalette.current
    val (songName, artistName) = remember(track.id, track.title, track.artist) {
        splitDisplaySongAndArtist(track)
    }

    Row(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 8.dp, vertical = 1.dp)
            .height(54.dp)
            .zIndex(if (isDragging) 10f else 1f)
            .graphicsLayer {
                translationY = if (isDragging) dragOffsetY else 0f
                scaleX = if (isDragging) 1.02f else 1.0f
                scaleY = if (isDragging) 1.02f else 1.0f
                shadowElevation = if (isDragging) 16f else 0f
            }
            .clip(RoundedCornerShape(8.dp))
            .then(
                when {
                    isDragging -> Modifier
                        .background(pal.dragRowBg)
                        .border(1.2.dp, pal.greenAccent, RoundedCornerShape(8.dp))
                    isMultiSelectMode && isSelected -> Modifier
                        .background(pal.greenSoftCard)
                        .border(1.dp, pal.greenAccent, RoundedCornerShape(8.dp))
                    isCurrent -> Modifier
                        .background(pal.activeRowBg)
                    else -> Modifier
                }
            )
            .clickable(onClick = onClick)
            .padding(start = 10.dp, end = 2.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        if (isMultiSelectMode) {
            Box(
                modifier = Modifier
                    .size(22.dp)
                    .clip(CircleShape)
                    .background(if (isSelected) pal.greenAccent else Color.Transparent)
                    .border(1.5.dp, if (isSelected) pal.greenAccent else pal.border, CircleShape),
                contentAlignment = Alignment.Center
            ) {
                if (isSelected) {
                    Icon(
                        Icons.Default.Check,
                        contentDescription = null,
                        tint = pal.onGreen,
                        modifier = Modifier.size(13.dp)
                    )
                }
            }
            Spacer(modifier = Modifier.width(10.dp))
        } else {
            Box(
                modifier = Modifier.width(28.dp),
                contentAlignment = Alignment.Center
            ) {
                if (isCurrent && isPlaying) {
                    AppleEqualizerBars()
                } else {
                    Text(
                        text = "${index + 1}",
                        fontSize = 13.sp,
                        fontWeight = if (isCurrent) FontWeight.Bold else FontWeight.Normal,
                        color = if (isCurrent) pal.greenText else pal.textMuted,
                        textAlign = TextAlign.Center
                    )
                }
            }
            Spacer(modifier = Modifier.width(8.dp))
        }

        Column(modifier = Modifier.weight(1f)) {
            Text(
                text = songName,
                fontSize = 14.sp,
                fontWeight = if (isCurrent) FontWeight.Bold else FontWeight.Medium,
                color = if (isCurrent) pal.greenText else pal.textPri,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
            Text(
                text = artistName,
                fontSize = 12.sp,
                color = if (isCurrent) pal.textDim else pal.textMuted,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        }

        val isOnlineTrack = track.path.startsWith("aurns://")
        if (isOnlineTrack && !isMultiSelectMode) {
            Spacer(modifier = Modifier.width(6.dp))
            Surface(
                shape = RoundedCornerShape(6.dp),
                color = pal.greenSoftCard
            ) {
                Text(
                    text = "AKIŞ",
                    fontSize = 9.sp,
                    fontWeight = FontWeight.Bold,
                    color = pal.greenText,
                    modifier = Modifier.padding(horizontal = 5.dp, vertical = 2.dp)
                )
            }
            if (onDownloadTrack != null) {
                Spacer(modifier = Modifier.width(4.dp))
                Surface(
                    onClick = onDownloadTrack,
                    shape = CircleShape,
                    color = pal.greenSoftPill,
                    border = BorderStroke(0.75.dp, pal.greenAccent.copy(alpha = 0.5f))
                ) {
                    Text(
                        text = "⬇ İndir",
                        fontSize = 10.sp,
                        fontWeight = FontWeight.Bold,
                        color = pal.greenText,
                        modifier = Modifier.padding(horizontal = 7.dp, vertical = 3.dp)
                    )
                }
            }
        } else if (track.durationSec > 0) {
            Text(
                text = "%d:%02d".format(track.durationSec / 60, track.durationSec % 60),
                fontSize = 11.sp,
                color = pal.textMuted,
                modifier = Modifier.padding(end = 2.dp)
            )
        }

        if (!isMultiSelectMode) {
            IconButton(onClick = onOpenMenu, modifier = Modifier.size(28.dp)) {
                Icon(
                    Icons.Default.MoreVert,
                    contentDescription = "Parça Seçenekleri",
                    tint = pal.textMuted,
                    modifier = Modifier.size(17.dp)
                )
            }

            var handleCoords by remember { mutableStateOf<LayoutCoordinates?>(null) }
            val latestDragStart by rememberUpdatedState(onDragStartRoot)
            val latestDragMove by rememberUpdatedState(onDragMoveRoot)
            val latestDragEnd by rememberUpdatedState(onDragEnd)

            Box(
                modifier = Modifier
                    .width(38.dp)
                    .fillMaxHeight()
                    .onGloballyPositioned { handleCoords = it }
                    .pointerInput(track.id) {
                        detectDragGesturesAfterLongPress(
                            onDragStart = { startOffset ->
                                val rootY = handleCoords?.takeIf { it.isAttached }?.localToRoot(startOffset)?.y
                                if (rootY != null) latestDragStart(rootY)
                            },
                            onDrag = { change, _ ->
                                change.consume()
                                val rootY = handleCoords?.takeIf { it.isAttached }?.localToRoot(change.position)?.y
                                if (rootY != null) latestDragMove(rootY)
                            },
                            onDragEnd = { latestDragEnd() },
                            onDragCancel = { latestDragEnd() }
                        )
                    },
                contentAlignment = Alignment.Center
            ) {
                Icon(
                    Icons.Default.DragHandle,
                    contentDescription = "Sırayı Değiştir",
                    tint = if (isDragging) pal.greenAccent else pal.textMuted.copy(alpha = 0.55f),
                    modifier = Modifier.size(18.dp)
                )
            }
        }
    }
}

@Composable
fun AppleEqualizerBars() {
    val pal = LocalAurnsPalette.current
    val infiniteTransition = rememberInfiniteTransition(label = "spotifyEq")
    val p1 by infiniteTransition.animateFloat(
        initialValue = 0.35f,
        targetValue = 1.0f,
        animationSpec = infiniteRepeatable(tween(420, easing = FastOutSlowInEasing), RepeatMode.Reverse),
        label = "b1"
    )
    val p2 by infiniteTransition.animateFloat(
        initialValue = 1.0f,
        targetValue = 0.38f,
        animationSpec = infiniteRepeatable(tween(340, easing = FastOutSlowInEasing), RepeatMode.Reverse),
        label = "b2"
    )
    val p3 by infiniteTransition.animateFloat(
        initialValue = 0.45f,
        targetValue = 0.92f,
        animationSpec = infiniteRepeatable(tween(510, easing = FastOutSlowInEasing), RepeatMode.Reverse),
        label = "b3"
    )
    Row(
        horizontalArrangement = Arrangement.spacedBy(2.5.dp),
        verticalAlignment = Alignment.Bottom,
        modifier = Modifier.height(14.dp)
    ) {
        listOf(p1, p2, p3).forEach { frac ->
            Box(
                modifier = Modifier
                    .width(3.dp)
                    .height((14f * frac).dp)
                    .clip(RoundedCornerShape(1.5.dp))
                    .background(pal.greenAccent)
            )
        }
    }
}

private val embeddedArtCache = object : LruCache<Long, ByteArray>(24) {}

@Composable
fun TrackArtworkImage(
    track: Track?,
    sizePx: Int,
    iconSize: Dp,
    iconTint: Color,
    modifier: Modifier = Modifier
) {
    val context = LocalContext.current
    var artModel by remember(track?.id) {
        val initial: Any? = if (track == null) {
            null
        } else {
            val sidecar = track.path.takeIf { it.isNotBlank() && !it.startsWith("content:") }?.let { raw ->
                val base = raw.substringBeforeLast('.')
                listOf(".jpg", ".jpeg", ".png", ".webp")
                    .map { File("$base$it") }
                    .firstOrNull { it.exists() && it.length() > 256L }
            }
            sidecar
                ?: track.ytId?.takeIf { it.length == 11 }?.let { "https://i.ytimg.com/vi/$it/mqdefault.jpg" }
                ?: embeddedArtCache.get(track.id)
                ?: track.albumArtUri
        }
        mutableStateOf(initial)
    }

    LaunchedEffect(track?.id) {
        if (track == null) return@LaunchedEffect
        if (artModel != null && artModel != track.albumArtUri) return@LaunchedEffect
        val embedded = withContext(Dispatchers.IO) {
            try {
                val mmr = MediaMetadataRetriever()
                try {
                    if (track.path.isNotBlank() && File(track.path).exists()) {
                        mmr.setDataSource(track.path)
                    } else {
                        mmr.setDataSource(context, track.uri)
                    }
                    mmr.embeddedPicture
                } finally {
                    try { mmr.release() } catch (_: Exception) {}
                }
            } catch (_: Exception) {
                null
            }
        }
        if (embedded != null && embedded.isNotEmpty()) {
            embeddedArtCache.put(track.id, embedded)
            artModel = embedded
        }
    }

    var loadFailed by remember(track?.id, artModel) { mutableStateOf(false) }
    if (artModel != null && !loadFailed) {
        key(track?.id, artModel) {
            AsyncImage(
                model = ImageRequest.Builder(context)
                    .data(artModel)
                    .crossfade(false)
                    .size(sizePx, sizePx)
                    .scale(CoilScale.FILL)
                    .build(),
                contentDescription = track?.title,
                alignment = Alignment.Center,
                contentScale = ContentScale.Crop,
                onError = { loadFailed = true },
                onSuccess = { loadFailed = false },
                modifier = modifier
            )
        }
    } else {
        Icon(
            Icons.Default.MusicNote,
            contentDescription = null,
            tint = iconTint,
            modifier = Modifier.size(iconSize)
        )
    }
}

@Composable
fun MiniPlayerDock(
    track: Track?,
    isPlaying: Boolean,
    isJamActive: Boolean,
    currentPositionFlow: MutableStateFlow<Int>,
    durationFlow: MutableStateFlow<Int>,
    onOpenNowPlaying: () -> Unit,
    onTogglePlay: () -> Unit,
    onNext: () -> Unit,
    onPrev: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    val (dispSong, dispArtist) = remember(track?.id, track?.title, track?.artist) {
        if (track != null) splitDisplaySongAndArtist(track) else ("Hazır" to "Kitaplıktan bir parça seç")
    }
    val currentPos by currentPositionFlow.collectAsState()
    val duration by durationFlow.collectAsState()
    val frac = if (duration > 0) (currentPos.toFloat() / duration).coerceIn(0f, 1f) else 0f

    Surface(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 6.dp, vertical = 5.dp),
        shape = RoundedCornerShape(10.dp),
        color = pal.miniPlayerBg,
        border = BorderStroke(
            0.75.dp,
            if (isJamActive) pal.greenAccent.copy(alpha = 0.72f) else pal.border
        ),
        shadowElevation = if (pal.isLight) 4.dp else 0.dp
    ) {
        Column {
            Row(
                modifier = Modifier
                    .fillMaxWidth()
                    .clickable(onClick = onOpenNowPlaying)
                    .padding(horizontal = 10.dp, vertical = 7.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Box(
                    modifier = Modifier
                        .size(40.dp)
                        .clip(RoundedCornerShape(6.dp))
                        .background(pal.bgElevated),
                    contentAlignment = Alignment.Center
                ) {
                    TrackArtworkImage(
                        track = track,
                        sizePx = 128,
                        iconSize = 20.dp,
                        iconTint = if (track != null) pal.greenText else pal.textMuted,
                        modifier = Modifier.fillMaxSize()
                    )
                }

                Spacer(modifier = Modifier.width(10.dp))

                Column(modifier = Modifier.weight(1f)) {
                    Text(
                        text = dispSong,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.Bold,
                        color = pal.textPri,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                    Text(
                        text = dispArtist,
                        fontSize = 11.sp,
                        color = pal.textDim,
                        maxLines = 1,
                        overflow = TextOverflow.Ellipsis
                    )
                }

                IconButton(onClick = onPrev, modifier = Modifier.size(32.dp)) {
                    Icon(Icons.Default.SkipPrevious, contentDescription = "Önceki", tint = pal.textDim, modifier = Modifier.size(20.dp))
                }

                IconButton(
                    onClick = onTogglePlay,
                    modifier = Modifier
                        .size(34.dp)
                        .clip(CircleShape)
                        .background(pal.playBg)
                ) {
                    Icon(
                        if (isPlaying) Icons.Default.Pause else Icons.Default.PlayArrow,
                        contentDescription = "Oynat/Duraklat",
                        tint = pal.playFg,
                        modifier = Modifier.size(20.dp)
                    )
                }

                IconButton(onClick = onNext, modifier = Modifier.size(32.dp)) {
                    Icon(Icons.Default.SkipNext, contentDescription = "Sonraki", tint = pal.textDim, modifier = Modifier.size(20.dp))
                }
            }

            // Net 3dp Alt İlerleme Çubuğu
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(3.dp)
                    .background(pal.barTrack)
            ) {
                if (frac > 0f) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth(frac)
                            .fillMaxHeight()
                            .background(pal.greenAccent)
                    )
                }
            }
        }
    }
}

@Composable
fun SpotifyBottomBar(
    activeTab: Int,
    pendingCount: Int,
    isJamActive: Boolean,
    onSelectTab: (Int) -> Unit
) {
    val pal = LocalAurnsPalette.current
    Column(
        modifier = Modifier
            .fillMaxWidth()
            .background(pal.bgShell)
    ) {
        HorizontalDivider(color = pal.divider, thickness = 0.75.dp)
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .height(54.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            val tabs = listOf(
                Triple(0, "Kitaplık", Icons.Default.LibraryMusic),
                Triple(1, "Ara", Icons.Default.Search),
                Triple(2, "Jam", Icons.Default.Groups)
            )
            tabs.forEach { (idx, label, icon) ->
                val selected = (activeTab == idx)
                val tint = when {
                    selected -> pal.textPri
                    idx == 2 && isJamActive -> pal.greenText
                    else -> pal.textMuted
                }
                Column(
                    modifier = Modifier
                        .weight(1f)
                        .fillMaxHeight()
                        .clickable(
                            interactionSource = remember { MutableInteractionSource() },
                            indication = null
                        ) { onSelectTab(idx) },
                    horizontalAlignment = Alignment.CenterHorizontally,
                    verticalArrangement = Arrangement.Center
                ) {
                    Box {
                        Icon(
                            imageVector = icon,
                            contentDescription = label,
                            tint = tint,
                            modifier = Modifier.size(22.dp)
                        )
                        if (idx == 2 && (pendingCount > 0 || isJamActive)) {
                            Box(
                                modifier = Modifier
                                    .size(7.dp)
                                    .clip(CircleShape)
                                    .background(pal.greenAccent)
                                    .align(Alignment.TopEnd)
                            )
                        }
                    }
                    Spacer(modifier = Modifier.height(2.dp))
                    Text(
                        text = label,
                        color = tint,
                        fontSize = 10.sp,
                        fontWeight = if (selected) FontWeight.Bold else FontWeight.Medium
                    )
                }
            }
        }
    }
}

@Composable
fun NowPlayingSheet(
    track: Track?,
    isPlaying: Boolean,
    isShuffle: Boolean,
    repeatMode: Int,
    isMuted: Boolean,
    isJamActive: Boolean,
    jamParticipants: Int,
    currentPositionFlow: MutableStateFlow<Int>,
    durationFlow: MutableStateFlow<Int>,
    onDismiss: () -> Unit,
    onTogglePlay: () -> Unit,
    onNext: () -> Unit,
    onPrev: () -> Unit,
    onToggleShuffle: () -> Unit,
    onToggleRepeat: () -> Unit,
    onToggleMute: () -> Unit,
    onSeek: (Int) -> Unit,
    onOpenMenu: () -> Unit,
    onOpenJam: () -> Unit,
    onShare: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    val (dispSong, dispArtist) = remember(track?.id, track?.title, track?.artist) {
        if (track != null) splitDisplaySongAndArtist(track) else ("Şarkı Seçilmedi" to "Kitaplıktan bir parça çal")
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(
                Brush.verticalGradient(
                    listOf(pal.nowPlayingTop, pal.bgSurface, pal.bgShell)
                )
            )
            .statusBarsPadding()
            .navigationBarsPadding()
            .padding(horizontal = 22.dp, vertical = 12.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth().height(44.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            IconButton(onClick = onDismiss, modifier = Modifier.size(36.dp)) {
                Icon(Icons.Default.KeyboardArrowDown, contentDescription = "Küçült", tint = pal.textPri, modifier = Modifier.size(28.dp))
            }

            Column(
                modifier = Modifier.weight(1f),
                horizontalAlignment = Alignment.CenterHorizontally
            ) {
                Text(
                    text = if (isJamActive) "CANLI JAM ($jamParticipants KİŞİ)" else "ŞİMDİ ÇALIYOR",
                    color = if (isJamActive) pal.greenText else pal.textDim,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    letterSpacing = 1.sp
                )
            }

            IconButton(
                onClick = onOpenMenu,
                enabled = track != null,
                modifier = Modifier.size(36.dp)
            ) {
                Icon(Icons.Default.MoreVert, contentDescription = "Seçenekler", tint = if (track != null) pal.textPri else pal.textMuted)
            }
        }

        Spacer(modifier = Modifier.weight(0.6f))

        Box(
            modifier = Modifier
                .size(260.dp)
                .align(Alignment.CenterHorizontally)
                .clip(RoundedCornerShape(14.dp))
                .background(Brush.linearGradient(listOf(pal.greenSoftCard, pal.bgCard)))
                .border(0.75.dp, pal.border, RoundedCornerShape(14.dp)),
            contentAlignment = Alignment.Center
        ) {
            TrackArtworkImage(
                track = track,
                sizePx = 512,
                iconSize = 84.dp,
                iconTint = pal.greenAccent,
                modifier = Modifier.fillMaxSize()
            )
        }

        Spacer(modifier = Modifier.weight(0.6f))

        Text(
            text = dispSong,
            color = pal.textPri,
            fontSize = 20.sp,
            fontWeight = FontWeight.ExtraBold,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis
        )
        Spacer(modifier = Modifier.height(3.dp))
        Text(
            text = dispArtist,
            color = pal.textDim,
            fontSize = 14.sp,
            maxLines = 1,
            overflow = TextOverflow.Ellipsis
        )

        Spacer(modifier = Modifier.height(18.dp))

        PlayerProgressSlider(
            currentPositionFlow = currentPositionFlow,
            durationFlow = durationFlow,
            onSeek = onSeek
        )

        Spacer(modifier = Modifier.height(14.dp))

        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            Box(modifier = Modifier.size(40.dp), contentAlignment = Alignment.Center) {
                IconButton(onClick = onToggleShuffle, modifier = Modifier.size(38.dp)) {
                    Icon(
                        Icons.Default.Shuffle,
                        contentDescription = "Karışık",
                        tint = if (isShuffle) pal.greenAccent else pal.textDim,
                        modifier = Modifier.size(22.dp)
                    )
                }
                if (isShuffle) {
                    Box(
                        modifier = Modifier
                            .align(Alignment.BottomCenter)
                            .size(4.dp)
                            .clip(CircleShape)
                            .background(pal.greenAccent)
                    )
                }
            }

            IconButton(onClick = onPrev, modifier = Modifier.size(48.dp)) {
                Icon(Icons.Default.SkipPrevious, contentDescription = "Önceki", tint = pal.textPri, modifier = Modifier.size(34.dp))
            }

            IconButton(
                onClick = onTogglePlay,
                modifier = Modifier
                    .size(64.dp)
                    .clip(CircleShape)
                    .background(pal.playBg)
            ) {
                Icon(
                    if (isPlaying) Icons.Default.Pause else Icons.Default.PlayArrow,
                    contentDescription = "Oynat/Duraklat",
                    tint = pal.playFg,
                    modifier = Modifier.size(34.dp)
                )
            }

            IconButton(onClick = onNext, modifier = Modifier.size(48.dp)) {
                Icon(Icons.Default.SkipNext, contentDescription = "Sonraki", tint = pal.textPri, modifier = Modifier.size(34.dp))
            }

            Box(modifier = Modifier.size(40.dp), contentAlignment = Alignment.Center) {
                IconButton(onClick = onToggleRepeat, modifier = Modifier.size(38.dp)) {
                    Icon(
                        if (repeatMode == 2) Icons.Default.RepeatOne else Icons.Default.Repeat,
                        contentDescription = "Tekrar",
                        tint = if (repeatMode > 0) pal.greenAccent else pal.textDim,
                        modifier = Modifier.size(22.dp)
                    )
                }
                if (repeatMode > 0) {
                    Box(
                        modifier = Modifier
                            .align(Alignment.BottomCenter)
                            .size(4.dp)
                            .clip(CircleShape)
                            .background(pal.greenAccent)
                    )
                }
            }
        }

        Spacer(modifier = Modifier.height(16.dp))

        Row(
            modifier = Modifier.fillMaxWidth(),
            horizontalArrangement = Arrangement.SpaceBetween,
            verticalAlignment = Alignment.CenterVertically
        ) {
            IconButton(onClick = onToggleMute, modifier = Modifier.size(36.dp)) {
                Icon(
                    if (isMuted) Icons.AutoMirrored.Filled.VolumeOff else Icons.AutoMirrored.Filled.VolumeUp,
                    contentDescription = "Ses",
                    tint = if (isMuted) pal.danger else pal.textDim,
                    modifier = Modifier.size(20.dp)
                )
            }

            Surface(
                onClick = onOpenJam,
                shape = CircleShape,
                color = if (isJamActive) pal.greenSoftPill else pal.bgCard,
                border = BorderStroke(0.75.dp, if (isJamActive) pal.greenAccent else pal.border)
            ) {
                Row(
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Icon(Icons.Default.Groups, contentDescription = null, tint = if (isJamActive) pal.greenText else pal.textDim, modifier = Modifier.size(15.dp))
                    Spacer(modifier = Modifier.width(6.dp))
                    Text(
                        text = if (isJamActive) "Jam Aktif ($jamParticipants)" else "Canlı Jam",
                        color = if (isJamActive) pal.greenText else pal.textDim,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.SemiBold
                    )
                }
            }

            IconButton(
                onClick = onShare,
                enabled = track != null,
                modifier = Modifier.size(36.dp)
            ) {
                Icon(Icons.Default.Share, contentDescription = "Paylaş", tint = if (track != null) pal.textDim else pal.textMuted, modifier = Modifier.size(20.dp))
            }
        }

        Spacer(modifier = Modifier.height(8.dp))
    }
}

@Composable
fun PlayerProgressSlider(
    currentPositionFlow: MutableStateFlow<Int>,
    durationFlow: MutableStateFlow<Int>,
    onSeek: (Int) -> Unit
) {
    val pal = LocalAurnsPalette.current
    val currentPos by currentPositionFlow.collectAsState()
    val duration by durationFlow.collectAsState()
    var isDragging by remember { mutableStateOf(false) }
    var dragFraction by remember { mutableFloatStateOf(0f) }
    var barWidthPx by remember { mutableFloatStateOf(1f) }

    val activeFraction = if (isDragging) {
        dragFraction
    } else if (duration > 0) {
        (currentPos.toFloat() / duration).coerceIn(0f, 1f)
    } else {
        0f
    }
    val displayedSec = if (isDragging && duration > 0) {
        (dragFraction * duration).toInt()
    } else {
        currentPos
    }

    Row(
        modifier = Modifier.fillMaxWidth(),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Text(
            text = "%d:%02d".format(displayedSec / 60, displayedSec % 60),
            fontSize = 11.sp,
            fontWeight = if (isDragging) FontWeight.Bold else FontWeight.Medium,
            color = if (isDragging) pal.textPri else pal.textDim,
            textAlign = TextAlign.End,
            modifier = Modifier.width(36.dp)
        )

        Spacer(modifier = Modifier.width(8.dp))

        Box(
            modifier = Modifier
                .weight(1f)
                .height(24.dp)
                .onSizeChanged { sz -> barWidthPx = sz.width.coerceAtLeast(1).toFloat() }
                .pointerInput(duration) {
                    detectTapGestures { offset ->
                        if (duration > 0) {
                            val frac = (offset.x / barWidthPx).coerceIn(0f, 1f)
                            onSeek((frac * duration).toInt())
                        }
                    }
                }
                .pointerInput(duration) {
                    detectHorizontalDragGestures(
                        onDragStart = { offset ->
                            if (duration > 0) {
                                isDragging = true
                                dragFraction = (offset.x / barWidthPx).coerceIn(0f, 1f)
                            }
                        },
                        onHorizontalDrag = { change, _ ->
                            if (duration > 0) {
                                change.consume()
                                dragFraction = (change.position.x / barWidthPx).coerceIn(0f, 1f)
                            }
                        },
                        onDragEnd = {
                            if (isDragging && duration > 0) {
                                onSeek((dragFraction * duration).toInt())
                            }
                            isDragging = false
                        },
                        onDragCancel = {
                            isDragging = false
                        }
                    )
                },
            contentAlignment = Alignment.CenterStart
        ) {
            Box(
                modifier = Modifier
                    .fillMaxWidth()
                    .height(if (isDragging) 6.dp else 5.dp)
                    .clip(RoundedCornerShape(3.dp))
                    .background(pal.barTrack)
            ) {
                if (activeFraction > 0f) {
                    Box(
                        modifier = Modifier
                            .fillMaxWidth(activeFraction)
                            .fillMaxHeight()
                            .background(if (isDragging) MidnightBlueHover else pal.greenAccent)
                    )
                }
            }

            if (duration > 0) {
                BoxWithConstraints(modifier = Modifier.fillMaxWidth()) {
                    val outerSize = 18.dp
                    val dotSize = if (isDragging) 13.dp else 10.dp
                    val maxOffset = (maxWidth - outerSize).coerceAtLeast(0.dp)
                    Box(
                        modifier = Modifier
                            .offset(x = maxOffset * activeFraction)
                            .size(outerSize),
                        contentAlignment = Alignment.Center
                    ) {
                        if (isDragging) {
                            Box(
                                modifier = Modifier
                                    .size(outerSize)
                                    .clip(CircleShape)
                                    .background(pal.greenAccent.copy(alpha = 0.28f))
                            )
                        }
                        Box(
                            modifier = Modifier
                                .size(dotSize)
                                .clip(CircleShape)
                                .background(Color.White)
                                .border(
                                    width = if (isDragging) 2.dp else 1.5.dp,
                                    color = if (isDragging || pal.isLight) pal.greenAccent else Color.White,
                                    shape = CircleShape
                                )
                        )
                    }
                }
            }
        }

        Spacer(modifier = Modifier.width(8.dp))

        Text(
            text = "%d:%02d".format(duration / 60, duration % 60),
            fontSize = 11.sp,
            fontWeight = FontWeight.Medium,
            color = pal.textDim,
            modifier = Modifier.width(36.dp)
        )
    }
}

@Composable
fun DownloadProgressBanner(
    dlProgress: DownloadProgress,
    onCancel: () -> Unit,
    onPause: () -> Unit = {},
    onResume: () -> Unit = {},
    onDismissFinished: () -> Unit = onCancel
) {
    val pal = LocalAurnsPalette.current
    LaunchedEffect(dlProgress.isDone, dlProgress.title) {
        if (dlProgress.isDone) {
            delay(2500)
            onDismissFinished()
        }
    }
    LaunchedEffect(dlProgress.error, dlProgress.title) {
        if (dlProgress.error != null) {
            delay(3500)
            onDismissFinished()
        }
    }

    val baseHeadline = when {
        dlProgress.error != null -> "HATA: ${dlProgress.error}"
        dlProgress.isPaused -> "⏸ DURAKLATILDI • ${dlProgress.headline.ifBlank { "İNDİRME" }}"
        dlProgress.headline.isNotBlank() -> dlProgress.headline
        dlProgress.isDone -> "✓ İNDİRME TAMAMLANDI"
        else -> "YOUTUBE'DAN İNDİRİLİYOR"
    }
    val bannerHeadline = if (dlProgress.isRunning && dlProgress.queueCount > 0) {
        "$baseHeadline (+${dlProgress.queueCount} sırada)"
    } else {
        baseHeadline
    }

    Column(
        modifier = Modifier
            .fillMaxWidth()
            .padding(horizontal = 8.dp, vertical = 4.dp)
            .clip(RoundedCornerShape(10.dp))
            .background(pal.bgCard)
            .border(
                0.75.dp,
                when {
                    dlProgress.error != null -> pal.danger
                    else -> pal.greenAccent.copy(alpha = 0.72f)
                },
                RoundedCornerShape(10.dp)
            )
            .padding(10.dp)
    ) {
        Row(
            modifier = Modifier.fillMaxWidth(),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = bannerHeadline,
                    fontSize = 9.sp,
                    fontWeight = FontWeight.Bold,
                    color = if (dlProgress.error != null) pal.danger else pal.greenText
                )
                Text(
                    text = dlProgress.title,
                    fontSize = 12.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = pal.textPri,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
            }
            Text(
                text = if (dlProgress.error != null) "!" else "%${dlProgress.percent}",
                fontSize = 14.sp,
                fontWeight = FontWeight.Bold,
                color = if (dlProgress.error != null) pal.danger else pal.greenText
            )
            if (dlProgress.isRunning || dlProgress.isPaused) {
                Spacer(modifier = Modifier.width(4.dp))
                IconButton(
                    onClick = if (dlProgress.isPaused) onResume else onPause,
                    modifier = Modifier.size(24.dp)
                ) {
                    Icon(
                        if (dlProgress.isPaused) Icons.Default.PlayArrow else Icons.Default.Pause,
                        contentDescription = if (dlProgress.isPaused) "Devam Et" else "Duraklat",
                        tint = pal.textPri
                    )
                }
                IconButton(onClick = onCancel, modifier = Modifier.size(24.dp)) {
                    Icon(Icons.Default.Close, contentDescription = "İptal", tint = pal.textMuted)
                }
            }
        }

        Spacer(modifier = Modifier.height(6.dp))

        Box(
            modifier = Modifier
                .fillMaxWidth()
                .height(4.dp)
                .clip(RoundedCornerShape(2.dp))
                .background(pal.barTrack)
        ) {
            Box(
                modifier = Modifier
                    .fillMaxWidth((dlProgress.percent / 100f).coerceIn(0f, 1f))
                    .fillMaxHeight()
                    .background(if (dlProgress.error != null) pal.danger else pal.greenAccent)
            )
        }
    }
}
