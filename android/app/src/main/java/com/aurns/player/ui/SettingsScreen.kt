package com.aurns.player.ui

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.widget.Toast
import androidx.activity.compose.BackHandler
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.automirrored.filled.PlaylistAdd
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.vector.ImageVector
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.aurns.player.data.Track
import com.aurns.player.data.UserPlaylist
import com.aurns.player.downloader.InnertubeResolver
import com.aurns.player.downloader.SpotifyPlaylistData
import com.aurns.player.friends.FriendsManager
import com.aurns.player.ui.theme.*
import kotlinx.coroutines.launch

@Composable
fun SettingsScreen(
    installedVersion: String,
    hasCustomFolder: Boolean,
    isLightTheme: Boolean,
    trackCount: Int,
    tracks: List<Track> = emptyList(),
    userPlaylists: List<UserPlaylist> = emptyList(),
    friendsManager: FriendsManager,
    onBack: () -> Unit,
    onSetLightTheme: (Boolean) -> Unit,
    onOpenFolderDialog: () -> Unit,
    onImportPlaylist: () -> Unit,
    onImportSpotifyPlaylist: (SpotifyPlaylistData, Boolean) -> Unit = { _, _ -> },
    onExportPlaylist: (UserPlaylist?) -> Unit,
    onClearList: () -> Unit,
    onCheckUpdates: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    val context = LocalContext.current
    val coroutineScope = rememberCoroutineScope()
    val syncState by friendsManager.deviceSyncState.collectAsState()
    var showSyncPairDialog by remember { mutableStateOf(false) }
    var syncCodeInput by remember { mutableStateOf("") }
    var showUnpairConfirm by remember { mutableStateOf(false) }
    var showInitialSyncPrompt by remember { mutableStateOf(false) }
    var showExportPickerDialog by remember { mutableStateOf(false) }
    var showSpotifyLinkDialog by remember { mutableStateOf(false) }
    var spotifyUrlInput by remember { mutableStateOf("") }
    var isFetchingSpotify by remember { mutableStateOf(false) }
    var fetchedSpotifyData by remember { mutableStateOf<SpotifyPlaylistData?>(null) }
    BackHandler(onBack = onBack)

    Column(
        modifier = Modifier
            .fillMaxSize()
            .background(pal.bgShell)
            .statusBarsPadding()
            .navigationBarsPadding()
    ) {
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .height(58.dp)
                .padding(horizontal = 14.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Surface(
                onClick = onBack,
                shape = CircleShape,
                color = pal.bgCard,
                border = BorderStroke(0.75.dp, pal.border)
            ) {
                Row(
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 7.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Icon(
                        Icons.AutoMirrored.Filled.ArrowBack,
                        contentDescription = "Geri",
                        tint = pal.textPri,
                        modifier = Modifier.size(16.dp)
                    )
                    Spacer(modifier = Modifier.width(5.dp))
                    Text(
                        text = "Geri",
                        color = pal.textPri,
                        fontSize = 13.sp,
                        fontWeight = FontWeight.SemiBold
                    )
                }
            }

            Spacer(modifier = Modifier.width(12.dp))

            Text(
                text = "Ayarlar",
                color = pal.textPri,
                fontSize = 20.sp,
                fontWeight = FontWeight.ExtraBold
            )
        }

        HorizontalDivider(color = pal.divider, thickness = 0.75.dp)

        LazyColumn(
            modifier = Modifier.fillMaxSize(),
            contentPadding = PaddingValues(horizontal = 16.dp, vertical = 16.dp),
            verticalArrangement = Arrangement.spacedBy(16.dp)
        ) {
            item(key = "sec_appearance") {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        text = "GÖRÜNÜM",
                        color = pal.textMuted,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        letterSpacing = 0.8.sp,
                        modifier = Modifier.padding(start = 4.dp)
                    )
                    Surface(
                        shape = RoundedCornerShape(14.dp),
                        color = pal.bgSurface,
                        border = BorderStroke(0.75.dp, pal.border),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Column(modifier = Modifier.padding(14.dp)) {
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                Column(modifier = Modifier.weight(1f)) {
                                    Text(
                                        text = "Uygulama Teması",
                                        color = pal.textPri,
                                        fontSize = 15.sp,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        text = if (isLightTheme) "Açık Tema aktif (Apple Sade)" else "Koyu Mat aktif (Obsidyen)",
                                        color = pal.textDim,
                                        fontSize = 12.sp
                                    )
                                }
                            }
                            Spacer(modifier = Modifier.height(12.dp))
                            Row(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .clip(RoundedCornerShape(10.dp))
                                    .background(pal.bgInput)
                                    .padding(3.dp),
                                horizontalArrangement = Arrangement.spacedBy(4.dp)
                            ) {
                                val options = listOf(
                                    Triple(false, "Koyu Mat", Icons.Default.DarkMode),
                                    Triple(true, "Açık Tema", Icons.Default.LightMode)
                                )
                                options.forEach { (lightVal, label, icon) ->
                                    val selected = (isLightTheme == lightVal)
                                    Surface(
                                        onClick = { onSetLightTheme(lightVal) },
                                        shape = RoundedCornerShape(8.dp),
                                        color = if (selected) pal.greenAccent else Color.Transparent,
                                        modifier = Modifier.weight(1f)
                                    ) {
                                        Row(
                                            modifier = Modifier.padding(vertical = 9.dp),
                                            horizontalArrangement = Arrangement.Center,
                                            verticalAlignment = Alignment.CenterVertically
                                        ) {
                                            Icon(
                                                imageVector = icon,
                                                contentDescription = null,
                                                tint = if (selected) pal.onGreen else pal.textDim,
                                                modifier = Modifier.size(16.dp)
                                            )
                                            Spacer(modifier = Modifier.width(6.dp))
                                            Text(
                                                text = label,
                                                color = if (selected) pal.onGreen else pal.textDim,
                                                fontSize = 13.sp,
                                                fontWeight = FontWeight.Bold
                                            )
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            item(key = "sec_device_sync") {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        text = "CİHAZ SENKRONİZASYONU (PC ↔ TELEFON)",
                        color = pal.textMuted,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        letterSpacing = 0.8.sp,
                        modifier = Modifier.padding(start = 4.dp)
                    )
                    Surface(
                        shape = RoundedCornerShape(14.dp),
                        color = pal.bgSurface,
                        border = BorderStroke(
                            0.75.dp,
                            if (syncState.isPaired) pal.greenAccent.copy(alpha = 0.55f) else pal.border
                        ),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Column(modifier = Modifier.padding(14.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
                            if (syncState.isPaired) {
                                Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
                                    Text(
                                        text = "Kalıcı Bağlantı Aktif  •  Kod: ${syncState.syncCode}",
                                        color = pal.greenText,
                                        fontSize = 14.sp,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        text = if (syncState.partnerLabel.isNotBlank()) {
                                            "Eşli cihaz: ${syncState.partnerLabel} • Bağlantıyı kesene kadar bağlı kalır"
                                        } else {
                                            "PC'de Ayarlar > Cihaz Senkronizasyonu bölümüne bu kodu girin"
                                        },
                                        color = pal.textDim,
                                        fontSize = 12.sp
                                    )
                                }
                                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                    Surface(
                                        onClick = {
                                            val cm = context.getSystemService(Context.CLIPBOARD_SERVICE) as? android.content.ClipboardManager
                                            cm?.setPrimaryClip(android.content.ClipData.newPlainText("AURNS Sync Code", syncState.syncCode))
                                            Toast.makeText(context, "Kod kopyalandı: ${syncState.syncCode}", Toast.LENGTH_SHORT).show()
                                        },
                                        shape = RoundedCornerShape(10.dp),
                                        color = pal.bgElevated,
                                        border = BorderStroke(0.75.dp, pal.border),
                                        modifier = Modifier.weight(1f)
                                    ) {
                                        Text(
                                            text = "Kodu Kopyala",
                                            color = pal.textPri,
                                            fontSize = 12.sp,
                                            fontWeight = FontWeight.Bold,
                                            textAlign = TextAlign.Center,
                                            modifier = Modifier.padding(vertical = 9.dp)
                                        )
                                    }
                                    Surface(
                                        onClick = { showUnpairConfirm = true },
                                        shape = RoundedCornerShape(10.dp),
                                        color = pal.danger.copy(alpha = 0.14f),
                                        border = BorderStroke(0.75.dp, pal.danger.copy(alpha = 0.4f)),
                                        modifier = Modifier.weight(1f)
                                    ) {
                                        Text(
                                            text = "Bağlantıyı Kes",
                                            color = pal.danger,
                                            fontSize = 12.sp,
                                            fontWeight = FontWeight.Bold,
                                            textAlign = TextAlign.Center,
                                            modifier = Modifier.padding(vertical = 9.dp)
                                        )
                                    }
                                }
                            } else {
                                Column(verticalArrangement = Arrangement.spacedBy(3.dp)) {
                                    Text(
                                        text = "Telefonla PC'yi Kalıcı Bağla",
                                        color = pal.textPri,
                                        fontSize = 15.sp,
                                        fontWeight = FontWeight.Bold
                                    )
                                    Text(
                                        text = "Bağlantıyı kesene kadar bağlı kalır; birinde internet kapalıyken inen şarkı açınca otomatik iner",
                                        color = pal.textDim,
                                        fontSize = 12.sp
                                    )
                                }
                                Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                                    Surface(
                                        onClick = {
                                            val newCode = friendsManager.generateAndPairDeviceSync()
                                            val cm = context.getSystemService(Context.CLIPBOARD_SERVICE) as? android.content.ClipboardManager
                                            cm?.setPrimaryClip(android.content.ClipData.newPlainText("AURNS Sync Code", newCode))
                                            Toast.makeText(context, "Kod oluşturuldu & kopyalandı: $newCode", Toast.LENGTH_LONG).show()
                                            showInitialSyncPrompt = true
                                        },
                                        shape = RoundedCornerShape(10.dp),
                                        color = pal.greenAccent,
                                        modifier = Modifier.weight(1f)
                                    ) {
                                        Text(
                                            text = "Kod Oluştur",
                                            color = pal.onGreen,
                                            fontSize = 12.sp,
                                            fontWeight = FontWeight.ExtraBold,
                                            textAlign = TextAlign.Center,
                                            modifier = Modifier.padding(vertical = 9.dp)
                                        )
                                    }
                                    Surface(
                                        onClick = {
                                            syncCodeInput = ""
                                            showSyncPairDialog = true
                                        },
                                        shape = RoundedCornerShape(10.dp),
                                        color = pal.bgElevated,
                                        border = BorderStroke(0.75.dp, pal.border),
                                        modifier = Modifier.weight(1f)
                                    ) {
                                        Text(
                                            text = "Kod Gir",
                                            color = pal.textPri,
                                            fontSize = 12.sp,
                                            fontWeight = FontWeight.Bold,
                                            textAlign = TextAlign.Center,
                                            modifier = Modifier.padding(vertical = 9.dp)
                                        )
                                    }
                                }
                            }

                            HorizontalDivider(color = pal.divider, thickness = 0.75.dp)

                            Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                                Text(
                                    text = "İndirilen Şarkıyı Diğer Cihaza Otomatik İndir",
                                    color = pal.textPri,
                                    fontSize = 14.sp,
                                    fontWeight = FontWeight.Bold
                                )
                                Text(
                                    text = if (syncState.autoDownload) "Açık — İnen şarkılar eşli cihaza otomatik iner" else "Kapalı — Bağlantı kalır ama otomatik indirme duraklatılır",
                                    color = pal.textDim,
                                    fontSize = 12.sp
                                )
                                Row(
                                    modifier = Modifier
                                        .fillMaxWidth()
                                        .clip(RoundedCornerShape(10.dp))
                                        .background(pal.bgInput)
                                        .padding(3.dp),
                                    horizontalArrangement = Arrangement.spacedBy(4.dp)
                                ) {
                                    listOf(true to "Açık", false to "Kapalı").forEach { (valBool, lbl) ->
                                        val sel = (syncState.autoDownload == valBool)
                                        Surface(
                                            onClick = { friendsManager.setDeviceSyncAutoDownload(valBool) },
                                            shape = RoundedCornerShape(8.dp),
                                            color = if (sel) pal.greenAccent else Color.Transparent,
                                            modifier = Modifier.weight(1f)
                                        ) {
                                            Text(
                                                text = lbl,
                                                color = if (sel) pal.onGreen else pal.textDim,
                                                fontSize = 13.sp,
                                                fontWeight = FontWeight.Bold,
                                                textAlign = TextAlign.Center,
                                                modifier = Modifier.padding(vertical = 8.dp)
                                            )
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }

            item(key = "sec_library") {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        text = "KİTAPLIK VE LİSTE",
                        color = pal.textMuted,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        letterSpacing = 0.8.sp,
                        modifier = Modifier.padding(start = 4.dp)
                    )
                    Surface(
                        shape = RoundedCornerShape(14.dp),
                        color = pal.bgSurface,
                        border = BorderStroke(0.75.dp, pal.border),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Column {
                            SettingsActionRow(
                                icon = Icons.Default.FolderOpen,
                                title = "Müzik Klasörü Seç",
                                subtitle = if (hasCustomFolder) "Özel klasör taraması aktif • Değiştir" else "Tüm cihaz taranıyor • Klasör belirle",
                                onClick = onOpenFolderDialog
                            )
                            HorizontalDivider(color = pal.divider, thickness = 0.75.dp, modifier = Modifier.padding(start = 56.dp))
                            SettingsActionRow(
                                icon = Icons.Default.LibraryMusic,
                                title = "Spotify Listesi İçe Aktar",
                                subtitle = "Spotify linkiyle aktar — indir veya indirmeden çal",
                                onClick = {
                                    spotifyUrlInput = ""
                                    showSpotifyLinkDialog = true
                                }
                            )
                            HorizontalDivider(color = pal.divider, thickness = 0.75.dp, modifier = Modifier.padding(start = 56.dp))
                            SettingsActionRow(
                                icon = Icons.AutoMirrored.Filled.PlaylistAdd,
                                title = "Çalma Listesini İçe Aktar (.m3u8)",
                                subtitle = "Yedeklenmiş çalma listesini geri yükle",
                                onClick = onImportPlaylist
                            )
                            HorizontalDivider(color = pal.divider, thickness = 0.75.dp, modifier = Modifier.padding(start = 56.dp))
                            SettingsActionRow(
                                icon = Icons.Default.Share,
                                title = "Çalma Listesini Dışa Aktar",
                                subtitle = "Hangi listeyi paylaşacağını seç (.m3u8)",
                                onClick = { showExportPickerDialog = true }
                            )
                            HorizontalDivider(color = pal.divider, thickness = 0.75.dp, modifier = Modifier.padding(start = 56.dp))
                            SettingsActionRow(
                                icon = Icons.Default.DeleteForever,
                                title = "Listeyi Temizle",
                                subtitle = "Kitaplık listesini sıfırla (dosyalar cihazda kalır)",
                                isDanger = true,
                                onClick = onClearList
                            )
                        }
                    }
                }
            }

            item(key = "sec_app") {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        text = "UYGULAMA",
                        color = pal.textMuted,
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Bold,
                        letterSpacing = 0.8.sp,
                        modifier = Modifier.padding(start = 4.dp)
                    )
                    Surface(
                        shape = RoundedCornerShape(14.dp),
                        color = pal.bgSurface,
                        border = BorderStroke(0.75.dp, pal.border),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Column {
                            SettingsActionRow(
                                icon = Icons.Default.SystemUpdate,
                                title = "Güncellemeleri Denetle",
                                subtitle = "Mevcut sürüm: v$installedVersion",
                                onClick = onCheckUpdates
                            )
                            HorizontalDivider(color = pal.divider, thickness = 0.75.dp, modifier = Modifier.padding(start = 56.dp))
                            Row(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .padding(horizontal = 14.dp, vertical = 12.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Text(
                                    text = "ΛURNS • Yapımcı: Muhammed Selim Akçelik",
                                    color = pal.textMuted,
                                    fontSize = 12.sp,
                                    fontWeight = FontWeight.Medium
                                )
                            }
                        }
                    }
                }
            }
        }
    }

    if (showSyncPairDialog) {
        AurnsGlassModal(
            onDismissRequest = { showSyncPairDialog = false },
            title = {
                Text("Cihaz Eşleştirme Kodu", color = GlassTextPrimary, fontWeight = FontWeight.Bold)
            },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        "PC'de Ayarlar > Cihaz Senkronizasyonu bölümünde oluşturulan 8 haneli kodu girin:",
                        color = GlassTextSecondary,
                        fontSize = 13.sp
                    )
                    OutlinedTextField(
                        value = syncCodeInput,
                        onValueChange = { if (it.length <= 12) syncCodeInput = it.uppercase() },
                        singleLine = true,
                        placeholder = { Text("Örn: K7M9X2P4", color = GlassTextMuted) },
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedTextColor = GlassTextPrimary,
                            unfocusedTextColor = GlassTextPrimary,
                            focusedBorderColor = GlassTextAccent,
                            unfocusedBorderColor = GlassCardBorder
                        ),
                        modifier = Modifier.fillMaxWidth()
                    )
                }
            },
            confirmButton = {
                Button(
                    onClick = {
                        val wasDifferent = !syncState.syncCode.equals(
                            friendsManager.normalizeDeviceSyncCode(syncCodeInput) ?: "",
                            ignoreCase = true
                        )
                        if (friendsManager.pairDeviceSync(syncCodeInput)) {
                            showSyncPairDialog = false
                            Toast.makeText(context, "✓ Cihazlar kalıcı olarak bağlandı!", Toast.LENGTH_SHORT).show()
                            if (wasDifferent) showInitialSyncPrompt = true
                        } else {
                            Toast.makeText(context, "En az 6 harf/rakam içeren geçerli bir kod girin", Toast.LENGTH_SHORT).show()
                        }
                    },
                    colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                ) {
                    Text("Bağlan", color = Color.White, fontWeight = FontWeight.Bold)
                }
            },
            dismissButton = {
                TextButton(onClick = { showSyncPairDialog = false }) {
                    Text("Vazgeç", color = GlassTextMuted)
                }
            }
        )
    }

    if (showInitialSyncPrompt) {
        AurnsGlassModal(
            onDismissRequest = { showInitialSyncPrompt = false },
            title = {
                Text(
                    "Mevcut Liste Eşitlensin mi?",
                    color = GlassTextPrimary,
                    fontWeight = FontWeight.Bold
                )
            },
            text = {
                Text(
                    "Cihaz eşleştirmesi kuruldu!\n\nŞu anda kitaplığınızda bulunan mevcut şarkılar eşli cihazla eşitlensin mi?\n\n• Evet: İki tarafta da eksik olan şarkılar otomatik indirilir.\n• Hayır: Yalnızca bundan sonra indirilecek yeni şarkılar eşitlenir.",
                    color = GlassTextSecondary,
                    fontSize = 13.sp
                )
            },
            confirmButton = {
                Button(
                    onClick = {
                        showInitialSyncPrompt = false
                        val sharedCount = friendsManager.enableInitialLibrarySync(tracks)
                        Toast.makeText(
                            context,
                            "✓ Mevcut liste eşitlemesi başlatıldı ($sharedCount parça paylaşıldı)",
                            Toast.LENGTH_LONG
                        ).show()
                    },
                    colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                ) {
                    Text("Evet, Eşitle", color = Color.White, fontWeight = FontWeight.Bold)
                }
            },
            dismissButton = {
                TextButton(onClick = { showInitialSyncPrompt = false }) {
                    Text("Hayır, Sadece Yeniler", color = GlassTextMuted)
                }
            }
        )
    }

    if (showExportPickerDialog) {
        AurnsGlassModal(
            onDismissRequest = { showExportPickerDialog = false },
            title = {
                Text(
                    "Hangi Çalma Listesi Dışa Aktarılsın?",
                    color = GlassTextPrimary,
                    fontWeight = FontWeight.Bold,
                    fontSize = 16.sp
                )
            },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        "Liste kendi ismiyle aktarılır; başkası içe aktarınca aynı isimle yeni liste oluşur.",
                        color = GlassTextSecondary,
                        fontSize = 12.sp
                    )
                    Surface(
                        onClick = {
                            showExportPickerDialog = false
                            onExportPlaylist(null)
                        },
                        shape = RoundedCornerShape(10.dp),
                        color = GlassCardBg,
                        border = BorderStroke(0.75.dp, GlassCardBorder),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .padding(horizontal = 12.dp, vertical = 11.dp),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Icon(Icons.Default.LibraryMusic, contentDescription = null, tint = GlassTextAccent, modifier = Modifier.size(18.dp))
                            Spacer(modifier = Modifier.width(10.dp))
                            Text(
                                text = "Tüm Şarkılar",
                                color = GlassTextPrimary,
                                fontSize = 14.sp,
                                fontWeight = FontWeight.SemiBold,
                                modifier = Modifier.weight(1f)
                            )
                            Text(
                                text = "$trackCount parça",
                                color = GlassTextMuted,
                                fontSize = 12.sp
                            )
                        }
                    }
                    userPlaylists.forEach { pl ->
                        Surface(
                            onClick = {
                                showExportPickerDialog = false
                                onExportPlaylist(pl)
                            },
                            shape = RoundedCornerShape(10.dp),
                            color = GlassCardBg,
                            border = BorderStroke(0.75.dp, GlassCardBorder),
                            modifier = Modifier.fillMaxWidth()
                        ) {
                            Row(
                                modifier = Modifier
                                    .fillMaxWidth()
                                    .padding(horizontal = 12.dp, vertical = 11.dp),
                                verticalAlignment = Alignment.CenterVertically
                            ) {
                                Icon(Icons.Default.MusicNote, contentDescription = null, tint = GlassTextAccent, modifier = Modifier.size(18.dp))
                                Spacer(modifier = Modifier.width(10.dp))
                                Text(
                                    text = pl.name,
                                    color = GlassTextPrimary,
                                    fontSize = 14.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    maxLines = 1,
                                    overflow = TextOverflow.Ellipsis,
                                    modifier = Modifier.weight(1f)
                                )
                                Text(
                                    text = "${pl.trackKeys.size} parça",
                                    color = GlassTextMuted,
                                    fontSize = 12.sp
                                )
                            }
                        }
                    }
                }
            },
            dismissButton = {
                TextButton(onClick = { showExportPickerDialog = false }) {
                    Text("Vazgeç", color = GlassTextMuted)
                }
            }
        )
    }

    if (showUnpairConfirm) {
        AurnsGlassModal(
            onDismissRequest = { showUnpairConfirm = false },
            title = {
                Text("Bağlantıyı Kes", color = GlassTextPrimary, fontWeight = FontWeight.Bold)
            },
            text = {
                Text(
                    "Eşli cihaz bağlantısını kesmek istiyor musunuz? Mevcut şarkılarınız cihazınızdan silinmez.",
                    color = GlassTextSecondary,
                    fontSize = 13.sp
                )
            },
            confirmButton = {
                Button(
                    onClick = {
                        friendsManager.unpairDeviceSync()
                        showUnpairConfirm = false
                        Toast.makeText(context, "Cihaz bağlantısı kesildi", Toast.LENGTH_SHORT).show()
                    },
                    colors = ButtonDefaults.buttonColors(containerColor = pal.danger)
                ) {
                    Text("Bağlantıyı Kes", color = Color.White, fontWeight = FontWeight.Bold)
                }
            },
            dismissButton = {
                TextButton(onClick = { showUnpairConfirm = false }) {
                    Text("Vazgeç", color = GlassTextMuted)
                }
            }
        )
    }

    if (showSpotifyLinkDialog) {
        AurnsGlassModal(
            onDismissRequest = { if (!isFetchingSpotify) showSpotifyLinkDialog = false },
            title = {
                Text("Spotify Listesi İçe Aktar", color = GlassTextPrimary, fontWeight = FontWeight.Bold)
            },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    Text(
                        "Herkese açık Spotify çalma listesi veya albüm bağlantısını yapıştırın:",
                        color = GlassTextSecondary,
                        fontSize = 13.sp
                    )
                    OutlinedTextField(
                        value = spotifyUrlInput,
                        onValueChange = { spotifyUrlInput = it },
                        singleLine = true,
                        enabled = !isFetchingSpotify,
                        placeholder = { Text("https://open.spotify.com/playlist/...", color = GlassTextMuted) },
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedTextColor = GlassTextPrimary,
                            unfocusedTextColor = GlassTextPrimary,
                            focusedBorderColor = GlassTextAccent,
                            unfocusedBorderColor = GlassCardBorder
                        ),
                        modifier = Modifier.fillMaxWidth()
                    )
                    if (isFetchingSpotify) {
                        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                            CircularProgressIndicator(color = GlassTextAccent, modifier = Modifier.size(16.dp), strokeWidth = 2.dp)
                            Text("Spotify listesi okunuyor...", color = GlassTextAccent, fontSize = 12.sp)
                        }
                    }
                }
            },
            confirmButton = {
                Button(
                    enabled = !isFetchingSpotify && spotifyUrlInput.isNotBlank(),
                    onClick = {
                        isFetchingSpotify = true
                        val url = spotifyUrlInput.trim()
                        coroutineScope.launch {
                            val data = InnertubeResolver.fetchSpotifyPlaylist(url)
                            isFetchingSpotify = false
                            if (data != null && data.tracks.isNotEmpty()) {
                                showSpotifyLinkDialog = false
                                fetchedSpotifyData = data
                            } else {
                                Toast.makeText(context, "Spotify listesi okunamadı, herkese açık bir link deneyin", Toast.LENGTH_LONG).show()
                            }
                        }
                    },
                    colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent)
                ) {
                    Text(if (isFetchingSpotify) "Alınıyor..." else "Devam Et", color = Color.White, fontWeight = FontWeight.Bold)
                }
            },
            dismissButton = {
                TextButton(enabled = !isFetchingSpotify, onClick = { showSpotifyLinkDialog = false }) {
                    Text("Vazgeç", color = GlassTextMuted)
                }
            }
        )
    }

    fetchedSpotifyData?.let { spData ->
        AurnsGlassModal(
            onDismissRequest = { fetchedSpotifyData = null },
            title = {
                Text("\"${spData.name}\" (${spData.tracks.size} şarkı)", color = GlassTextPrimary, fontWeight = FontWeight.Bold)
            },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                    Text(
                        "Bu Spotify çalma listesi nasıl eklensin?\n\n• Sadece Ekle (İndirmeden Çal): Depolama harcamaz, tıklayınca anında çevrimiçi çalar.\n• İndir ve Ekle: Eksik şarkılar cihazına indirilir ve çevrimdışı da dinlenir.",
                        color = GlassTextSecondary,
                        fontSize = 13.sp
                    )
                    Button(
                        onClick = {
                            fetchedSpotifyData = null
                            onImportSpotifyPlaylist(spData, false)
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text("Sadece Ekle (İndirmeden Çal)", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                    OutlinedButton(
                        onClick = {
                            fetchedSpotifyData = null
                            onImportSpotifyPlaylist(spData, true)
                        },
                        border = BorderStroke(1.dp, GlassTextAccent),
                        modifier = Modifier.fillMaxWidth()
                    ) {
                        Text("İndir ve Listeye Ekle", color = GlassTextAccent, fontWeight = FontWeight.Bold)
                    }
                }
            },
            dismissButton = {
                TextButton(onClick = { fetchedSpotifyData = null }) {
                    Text("Vazgeç", color = GlassTextMuted)
                }
            }
        )
    }
}

@Composable
private fun SettingsActionRow(
    icon: ImageVector,
    title: String,
    subtitle: String,
    isDanger: Boolean = false,
    onClick: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    Row(
        modifier = Modifier
            .fillMaxWidth()
            .clickable(onClick = onClick)
            .padding(horizontal = 14.dp, vertical = 12.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        Box(
            modifier = Modifier
                .size(32.dp)
                .clip(RoundedCornerShape(8.dp))
                .background(if (isDanger) pal.dangerBg else pal.greenSoftPill),
            contentAlignment = Alignment.Center
        ) {
            Icon(
                imageVector = icon,
                contentDescription = null,
                tint = if (isDanger) pal.danger else pal.greenText,
                modifier = Modifier.size(18.dp)
            )
        }
        Spacer(modifier = Modifier.width(12.dp))
        Column(modifier = Modifier.weight(1f)) {
            Text(
                text = title,
                color = if (isDanger) pal.danger else pal.textPri,
                fontSize = 14.sp,
                fontWeight = FontWeight.SemiBold
            )
            Text(
                text = subtitle,
                color = pal.textDim,
                fontSize = 11.sp,
                maxLines = 1,
                overflow = TextOverflow.Ellipsis
            )
        }
    }
}
