package com.aurns.player.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.itemsIndexed
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.PlaylistAdd
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.platform.LocalSoftwareKeyboardController
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import coil.compose.AsyncImage
import coil.request.ImageRequest
import coil.size.Scale as CoilScale
import com.aurns.player.data.MusicScanner
import com.aurns.player.data.Track
import com.aurns.player.data.SearchHistoryStore
import com.aurns.player.downloader.DownloadProgress
import com.aurns.player.downloader.InnertubeResolver
import com.aurns.player.downloader.SearchResult
import com.aurns.player.ui.theme.*
import kotlinx.coroutines.delay
import com.aurns.player.PlaylistHelpers

@Composable
fun HybridSearchTab(
    searchQuery: String,
    onSearchQueryChange: (String) -> Unit,
    tracks: List<Track>,
    dlProgress: DownloadProgress,
    currentPlayingTrack: Track?,
    loadingStreamVideoId: String?,
    isPlaying: Boolean,
    onPlayLocalTrack: (Int) -> Unit,
    onStreamYoutube: (SearchResult, List<SearchResult>) -> Unit,
    onDownloadYoutube: (SearchResult) -> Unit,
    onAddYoutubeToPlaylist: (SearchResult) -> Unit = {}
) {
    val pal = LocalAurnsPalette.current
    val keyboardController = LocalSoftwareKeyboardController.current
    val context = LocalContext.current
    val historyStore = remember(context) { SearchHistoryStore(context) }
    val searchHistory by historyStore.items.collectAsState()
    var ytResults by remember { mutableStateOf<List<SearchResult>>(emptyList()) }
    var isYtLoading by remember { mutableStateOf(false) }
    var hasYtSearched by remember { mutableStateOf(false) }
    var lastCompletedQuery by remember { mutableStateOf("") }
    var immediateTrigger by remember { mutableIntStateOf(0) }
    var lastHandledTrigger by remember { mutableIntStateOf(0) }

    val qYtId = remember(searchQuery) { MusicScanner.extractYouTubeId(searchQuery) }
    val localMatches = remember(searchQuery, tracks.toList(), ytResults) {
        val q = searchQuery.trim()
        if (q.isEmpty()) {
            emptyList()
        } else {
            val ytIdsInView = ytResults.mapNotNullTo(HashSet()) { it.videoId.takeIf(String::isNotBlank) }
            tracks.mapIndexedNotNull { idx, tr ->
                val matchedQuery = MusicScanner.matchesSearchTokens(tr.title, tr.artist, q)
                val matchedYtId = !tr.ytId.isNullOrBlank() && (
                    (qYtId != null && tr.ytId.equals(qYtId, ignoreCase = true)) ||
                    ytIdsInView.any { it.equals(tr.ytId, ignoreCase = true) }
                )
                if (matchedQuery || matchedYtId) idx to tr else null
            }
        }
    }

    LaunchedEffect(searchQuery, immediateTrigger) {
        val trimmed = searchQuery.trim()
        if (trimmed.isEmpty()) {
            ytResults = emptyList()
            isYtLoading = false
            hasYtSearched = false
            lastCompletedQuery = ""
            return@LaunchedEffect
        }
        if (trimmed == lastCompletedQuery && hasYtSearched) {
            return@LaunchedEffect
        }
        if (immediateTrigger == lastHandledTrigger) {
            delay(180L)
        } else {
            lastHandledTrigger = immediateTrigger
        }
        isYtLoading = true
        val res = InnertubeResolver.search(trimmed)
        ytResults = res
        isYtLoading = false
        hasYtSearched = true
        lastCompletedQuery = trimmed
        historyStore.add(trimmed)
        // İlk 3 YouTube sonucunun akışını ön-ısıt -> ▶ Çal anında (0ms bekleme!)
        res.take(3).forEach { hit -> InnertubeResolver.prefetchAudioStream(hit.videoId) }
    }

    Column(
        modifier = Modifier
            .fillMaxSize()
            .padding(horizontal = 12.dp, vertical = 12.dp)
    ) {
        Text(
            text = "Ara & İndir",
            color = pal.textPri,
            fontSize = 22.sp,
            fontWeight = FontWeight.ExtraBold
        )
        Spacer(modifier = Modifier.height(10.dp))

        OutlinedTextField(
            value = searchQuery,
            onValueChange = onSearchQueryChange,
            placeholder = {
                Text(
                    "Ne dinlemek veya indirmek istersin?",
                    color = pal.textMuted,
                    fontSize = 13.sp
                )
            },
            singleLine = true,
            leadingIcon = { Icon(Icons.Default.Search, contentDescription = null, tint = pal.textDim) },
            trailingIcon = {
                if (searchQuery.isNotEmpty()) {
                    IconButton(onClick = { onSearchQueryChange("") }) {
                        Icon(Icons.Default.Close, contentDescription = "Temizle", tint = pal.textDim)
                    }
                }
            },
            keyboardOptions = KeyboardOptions(imeAction = ImeAction.Search),
            keyboardActions = KeyboardActions(
                onSearch = {
                    keyboardController?.hide()
                    if (searchQuery.isNotBlank()) {
                        lastCompletedQuery = ""
                        immediateTrigger++
                    }
                }
            ),
            modifier = Modifier.fillMaxWidth(),
            shape = RoundedCornerShape(24.dp),
            colors = OutlinedTextFieldDefaults.colors(
                focusedContainerColor = pal.bgInput,
                unfocusedContainerColor = pal.bgInput,
                focusedBorderColor = pal.greenAccent,
                unfocusedBorderColor = Color.Transparent,
                focusedTextColor = pal.textPri,
                unfocusedTextColor = pal.textPri,
                cursorColor = pal.greenAccent
            )
        )

        Spacer(modifier = Modifier.height(12.dp))

        if (searchQuery.isBlank()) {
            if (searchHistory.isNotEmpty()) {
                Column(
                    modifier = Modifier
                        .fillMaxSize()
                        .padding(horizontal = 4.dp, vertical = 6.dp)
                ) {
                    Row(
                        modifier = Modifier.fillMaxWidth(),
                        horizontalArrangement = Arrangement.SpaceBetween,
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text(
                            text = "SON ARAMALAR",
                            color = pal.textMuted,
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold,
                            letterSpacing = 0.5.sp
                        )
                        TextButton(
                            onClick = { historyStore.clear() },
                            contentPadding = PaddingValues(horizontal = 8.dp, vertical = 4.dp)
                        ) {
                            Text("Geçmişi Temizle", color = pal.textDim, fontSize = 11.sp, fontWeight = FontWeight.SemiBold)
                        }
                    }

                    Spacer(modifier = Modifier.height(8.dp))

                    LazyColumn(
                        modifier = Modifier.fillMaxSize(),
                        verticalArrangement = Arrangement.spacedBy(6.dp)
                    ) {
                        itemsIndexed(searchHistory) { idx, queryText ->
                            Surface(
                                shape = RoundedCornerShape(12.dp),
                                color = pal.bgCard,
                                border = BorderStroke(0.75.dp, pal.border),
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .clickable { onSearchQueryChange(queryText) }
                            ) {
                                Row(
                                    modifier = Modifier
                                        .fillMaxWidth()
                                        .padding(horizontal = 14.dp, vertical = 10.dp),
                                    verticalAlignment = Alignment.CenterVertically,
                                    horizontalArrangement = Arrangement.SpaceBetween
                                ) {
                                    Row(
                                        verticalAlignment = Alignment.CenterVertically,
                                        modifier = Modifier.weight(1f)
                                    ) {
                                        Icon(
                                            Icons.Default.History,
                                            contentDescription = null,
                                            tint = pal.textMuted,
                                            modifier = Modifier.size(16.dp)
                                        )
                                        Spacer(modifier = Modifier.width(10.dp))
                                        Text(
                                            text = queryText,
                                            color = pal.textPri,
                                            fontSize = 13.sp,
                                            maxLines = 1,
                                            overflow = TextOverflow.Ellipsis
                                        )
                                    }
                                    IconButton(
                                        onClick = { historyStore.removeAt(idx) },
                                        modifier = Modifier.size(24.dp)
                                    ) {
                                        Text("×", color = pal.textMuted, fontSize = 16.sp, fontWeight = FontWeight.Bold)
                                    }
                                }
                            }
                        }
                    }
                }
            } else {
                Box(
                    modifier = Modifier.fillMaxSize(),
                    contentAlignment = Alignment.Center
                ) {
                    Column(horizontalAlignment = Alignment.CenterHorizontally, modifier = Modifier.padding(horizontal = 24.dp)) {
                        Box(
                            modifier = Modifier
                                .size(54.dp)
                                .clip(CircleShape)
                                .background(pal.greenSoftPill),
                            contentAlignment = Alignment.Center
                        ) {
                            Icon(Icons.Default.Search, contentDescription = null, tint = pal.greenText, modifier = Modifier.size(28.dp))
                        }
                        Spacer(modifier = Modifier.height(12.dp))
                        Text(
                            text = "Anında Yerel + YouTube Arama",
                            color = pal.textPri,
                            fontSize = 16.sp,
                            fontWeight = FontWeight.Bold,
                            textAlign = TextAlign.Center
                        )
                        Spacer(modifier = Modifier.height(6.dp))
                        Text(
                            text = "Yazdığın anda cihazındaki parçalar üstte, YouTube sonuçları ve yüksek hızda MP3/OPUS indirimi hemen altında listelenir.",
                            color = pal.textDim,
                            fontSize = 12.sp,
                            textAlign = TextAlign.Center
                        )
                    }
                }
            }
        } else {
            LazyColumn(
                modifier = Modifier.fillMaxSize(),
                contentPadding = PaddingValues(bottom = 16.dp)
            ) {
                if (localMatches.isNotEmpty()) {
                    item(key = "hdr_yerel") {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(bottom = 6.dp),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text(
                                text = "KİTAPLIĞINDAKİ PARÇALAR",
                                color = pal.textDim,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                letterSpacing = 0.8.sp,
                                modifier = Modifier.weight(1f)
                            )
                            Surface(
                                shape = CircleShape,
                                color = pal.greenSoftPill
                            ) {
                                Text(
                                    text = "YEREL • ${localMatches.size}",
                                    color = pal.greenText,
                                    fontSize = 10.sp,
                                    fontWeight = FontWeight.ExtraBold,
                                    modifier = Modifier.padding(horizontal = 8.dp, vertical = 3.dp)
                                )
                            }
                        }
                    }

                    itemsIndexed(localMatches, key = { _, (idx, tr) -> "loc_${tr.id}_$idx" }) { _, (realIdx, tr) ->
                        val (songName, artistName) = remember(tr.id, tr.title, tr.artist) {
                            splitDisplaySongAndArtist(tr)
                        }
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(8.dp))
                                .clickable { onPlayLocalTrack(realIdx) }
                                .padding(horizontal = 6.dp, vertical = 8.dp),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Box(
                                modifier = Modifier
                                    .size(38.dp)
                                    .clip(CircleShape)
                                    .background(pal.greenSoftPill),
                                contentAlignment = Alignment.Center
                            ) {
                                Icon(Icons.Default.PlayArrow, contentDescription = "Çal", tint = pal.greenText, modifier = Modifier.size(20.dp))
                            }
                            Spacer(modifier = Modifier.width(10.dp))
                            Column(modifier = Modifier.weight(1f)) {
                                Text(
                                    text = songName,
                                    color = pal.textPri,
                                    fontSize = 13.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                                Text(
                                    text = artistName,
                                    color = pal.textDim,
                                    fontSize = 11.sp,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                            }
                            Surface(
                                shape = CircleShape,
                                color = pal.greenSoftPill,
                                modifier = Modifier.padding(horizontal = 6.dp)
                            ) {
                                Text(
                                    text = "YEREL",
                                    color = pal.greenText,
                                    fontSize = 9.sp,
                                    fontWeight = FontWeight.ExtraBold,
                                    modifier = Modifier.padding(horizontal = 7.dp, vertical = 2.dp)
                                )
                            }
                            if (tr.durationSec > 0) {
                                Text(
                                    text = "%d:%02d".format(tr.durationSec / 60, tr.durationSec % 60),
                                    color = pal.textMuted,
                                    fontSize = 11.sp
                                )
                            }
                        }
                    }

                    item(key = "spacer_yerel_yt") {
                        Spacer(modifier = Modifier.height(10.dp))
                        HorizontalDivider(color = pal.divider, thickness = 0.75.dp)
                        Spacer(modifier = Modifier.height(10.dp))
                    }
                }

                item(key = "hdr_youtube") {
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .padding(bottom = 6.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Text(
                            text = "YOUTUBE'DA DİNLE VE İNDİR",
                            color = pal.textDim,
                            fontSize = 11.sp,
                            fontWeight = FontWeight.Bold,
                            letterSpacing = 0.8.sp,
                            modifier = Modifier.weight(1f)
                        )
                        Surface(
                            shape = CircleShape,
                            color = pal.bgCardHover
                        ) {
                            Text(
                                text = if (isYtLoading) "TARANIYOR" else "YOUTUBE • ${ytResults.size}",
                                color = if (isYtLoading) pal.greenText else pal.textDim,
                                fontSize = 10.sp,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 8.dp, vertical = 3.dp)
                            )
                        }
                    }
                }

                if (isYtLoading && ytResults.isEmpty()) {
                    item(key = "yt_loading") {
                        Box(
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(130.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                                CircularProgressIndicator(color = pal.greenAccent, modifier = Modifier.size(28.dp), strokeWidth = 2.5.dp)
                                Spacer(modifier = Modifier.height(8.dp))
                                Text("YouTube aranıyor...", color = pal.textDim, fontSize = 12.sp)
                            }
                        }
                    }
                } else if (hasYtSearched && ytResults.isEmpty()) {
                    item(key = "yt_empty") {
                        Box(
                            modifier = Modifier
                                .fillMaxWidth()
                                .height(90.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            Text("YouTube sonucu bulunamadı.", color = pal.textMuted, fontSize = 13.sp)
                        }
                    }
                } else {
                    itemsIndexed(ytResults, key = { _, item -> "yt_${item.videoId}" }) { _, item ->
                        val localMatchIdx = MusicScanner.findExactLocalTrackForYoutube(tracks, item.title, item.videoId)
                        val isThisDownloading = dlProgress.isRunning && dlProgress.activeVideoId == item.videoId
                        val isThisQueued = item.videoId in dlProgress.queuedVideoIds
                        val isThisDone = (localMatchIdx >= 0) ||
                            (!isThisDownloading && dlProgress.isDone && dlProgress.activeVideoId == item.videoId)
                        val isThisLoadingStream = loadingStreamVideoId.equals(item.videoId, ignoreCase = true)
                        val isThisActiveStream = currentPlayingTrack != null &&
                            (!currentPlayingTrack.ytId.isNullOrBlank() &&
                                currentPlayingTrack.ytId.equals(item.videoId, ignoreCase = true))
                        val isThisPlayingNow = isThisActiveStream && isPlaying

                        val handleDirectPlay: () -> Unit = {
                            onStreamYoutube(item, ytResults)
                        }
                        val handleDownloadTap: () -> Unit = {
                            when {
                                isThisDownloading || isThisQueued -> Unit
                                localMatchIdx >= 0 -> onPlayLocalTrack(localMatchIdx)
                                !isThisDone -> onDownloadYoutube(item)
                            }
                        }
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .clip(RoundedCornerShape(8.dp))
                                .clickable(onClick = handleDirectPlay)
                                .padding(horizontal = 4.dp, vertical = 7.dp),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            // Spotify Square Cover Thumb (44.dp tam merkezli 1:1 crop)
                            Box(
                                modifier = Modifier
                                    .size(44.dp)
                                    .clip(RoundedCornerShape(4.dp))
                                    .background(pal.bgInput),
                                contentAlignment = Alignment.Center
                            ) {
                                var thumbFailed by remember(item.thumbnailUrl) { mutableStateOf(false) }
                                if (!thumbFailed && item.thumbnailUrl.isNotBlank()) {
                                    key(item.thumbnailUrl) {
                                        AsyncImage(
                                            model = ImageRequest.Builder(LocalContext.current)
                                                .data(item.thumbnailUrl)
                                                .crossfade(false)
                                                .size(120, 120)
                                                .scale(CoilScale.FILL)
                                                .build(),
                                            contentDescription = null,
                                            alignment = Alignment.Center,
                                            contentScale = ContentScale.Crop,
                                            onError = { thumbFailed = true },
                                            onSuccess = { thumbFailed = false },
                                            modifier = Modifier.fillMaxSize()
                                        )
                                    }
                                } else {
                                    Icon(Icons.Default.MusicNote, contentDescription = null, tint = pal.textMuted, modifier = Modifier.size(18.dp))
                                }
                            }

                            Spacer(modifier = Modifier.width(10.dp))

                            Column(modifier = Modifier.weight(1f)) {
                                Text(
                                    text = item.title,
                                    color = if (isThisActiveStream || isThisLoadingStream) pal.greenText else pal.textPri,
                                    fontSize = 13.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                                val sub = if (item.durationText.isNotBlank()) "${item.artist} • ${item.durationText}" else item.artist
                                Text(
                                    text = sub,
                                    color = pal.textDim,
                                    fontSize = 11.sp,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis
                                )
                            }

                            Spacer(modifier = Modifier.width(6.dp))

                            // İndirmeden Çalma Listesine Ekle (+ Liste)
                            Surface(
                                onClick = { onAddYoutubeToPlaylist(item) },
                                shape = CircleShape,
                                color = pal.bgElevated,
                                border = BorderStroke(1.dp, pal.divider)
                            ) {
                                Icon(
                                    imageVector = Icons.AutoMirrored.Filled.PlaylistAdd,
                                    contentDescription = "İndirmeden Listeye Ekle",
                                    tint = pal.textPri,
                                    modifier = Modifier
                                        .padding(6.dp)
                                        .size(16.dp)
                                )
                            }

                            Spacer(modifier = Modifier.width(5.dp))

                            // İndirmeden Doğrudan Çal düğmesi (İndir'in hemen yanında)
                            Surface(
                                onClick = handleDirectPlay,
                                shape = CircleShape,
                                color = if (isThisActiveStream || isThisLoadingStream) pal.greenSoftPill else pal.bgElevated,
                                border = BorderStroke(
                                    1.dp,
                                    if (isThisActiveStream || isThisLoadingStream) pal.greenAccent.copy(alpha = 0.65f) else pal.divider
                                )
                            ) {
                                Row(
                                    modifier = Modifier.padding(horizontal = 9.dp, vertical = 5.dp),
                                    verticalAlignment = Alignment.CenterVertically
                                ) {
                                    if (isThisLoadingStream) {
                                        CircularProgressIndicator(
                                            color = pal.greenText,
                                            strokeWidth = 2.dp,
                                            modifier = Modifier.size(13.dp)
                                        )
                                    } else {
                                        Icon(
                                            imageVector = if (isThisPlayingNow) Icons.Default.Pause else Icons.Default.PlayArrow,
                                            contentDescription = if (isThisPlayingNow) "Duraklat" else "Direkt Çal",
                                            tint = if (isThisActiveStream) pal.greenText else pal.textPri,
                                            modifier = Modifier.size(15.dp)
                                        )
                                    }
                                    Spacer(modifier = Modifier.width(3.dp))
                                    Text(
                                        text = when {
                                            isThisLoadingStream -> "..."
                                            isThisPlayingNow -> "Dur"
                                            else -> "Çal"
                                        },
                                        color = if (isThisActiveStream || isThisLoadingStream) pal.greenText else pal.textPri,
                                        fontSize = 11.sp,
                                        fontWeight = FontWeight.Bold
                                    )
                                }
                            }

                            Spacer(modifier = Modifier.width(6.dp))

                            Surface(
                                onClick = handleDownloadTap,
                                enabled = !isThisDownloading && !isThisQueued,
                                shape = CircleShape,
                                color = when {
                                    isThisDone -> pal.greenSoftPill
                                    isThisDownloading -> pal.greenAccent.copy(alpha = 0.22f)
                                    isThisQueued -> pal.bgElevated
                                    else -> pal.greenAccent
                                }
                            ) {
                                Text(
                                    text = when {
                                        isThisDownloading -> "%${dlProgress.percent}"
                                        isThisQueued -> "Sırada"
                                        isThisDone -> "İndirildi ✓"
                                        else -> "İndir"
                                    },
                                    color = when {
                                        isThisDownloading -> pal.greenText
                                        isThisQueued -> pal.greenText
                                        isThisDone -> pal.greenText
                                        else -> pal.onGreen
                                    },
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.ExtraBold,
                                    modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)
                                )
                            }
                        }
                    }
                }
            }
        }
    }
}
