package com.aurns.player.ui

import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.widget.Toast
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.automirrored.filled.ArrowBack
import androidx.compose.material.icons.filled.*
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.aurns.player.friends.FriendItem
import com.aurns.player.friends.FriendRequest
import com.aurns.player.friends.FriendsManager
import com.aurns.player.ui.theme.*
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch

// ==================== ARKADAŞLAR & SINIRSIZ KİŞİLİK JAM PANELİ ====================

@Composable
fun FriendsPanelScreen(
    friendsManager: FriendsManager,
    isEmbedded: Boolean = false,
    onSetJamKeepDownloads: (Boolean) -> Unit = {},
    onClose: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    val context = LocalContext.current
    val myTag by friendsManager.myTag.collectAsState()
    val myName by friendsManager.myName.collectAsState()
    val friends by friendsManager.friends.collectAsState()
    val pendingRequests by friendsManager.pendingRequests.collectAsState()
    val jamState by friendsManager.jamState.collectAsState()
    val isConnected by friendsManager.isConnected.collectAsState()

    var selectedTab by remember { mutableIntStateOf(0) }
    var isCopied by remember { mutableStateOf(false) }
    var isRoomCodeCopied by remember { mutableStateOf(false) }
    var isEditingInline by remember { mutableStateOf(false) }
    var newNameInput by remember { mutableStateOf("") }
    var addTagInput by remember { mutableStateOf("") }
    var roomCodeInput by remember { mutableStateOf("") }
    var roomJoinError by remember { mutableStateOf<String?>(null) }
    var confirmRemoveFriend by remember { mutableStateOf<FriendItem?>(null) }
    val addScope = rememberCoroutineScope()
    var isCheckingUser by remember { mutableStateOf(false) }
    var checkStatusMessage by remember { mutableStateOf<String?>(null) }
    var isCheckError by remember { mutableStateOf(false) }
    var pendingJamPrefTag by remember { mutableStateOf<String?>(null) }
    var pendingJamPrefIsAccept by remember { mutableStateOf(false) }
    var editingJamPrefFriend by remember { mutableStateOf<FriendItem?>(null) }

    LaunchedEffect(isCopied) {
        if (isCopied) {
            delay(2000)
            isCopied = false
        }
    }
    LaunchedEffect(isRoomCodeCopied) {
        if (isRoomCodeCopied) {
            delay(2000)
            isRoomCodeCopied = false
        }
    }

    Surface(
        modifier = Modifier.fillMaxSize(),
        color = if (isEmbedded) Color.Transparent else pal.bgShell
    ) {
        Column(
            modifier = Modifier
                .fillMaxSize()
                .let { if (isEmbedded) it else it.statusBarsPadding().navigationBarsPadding() }
                .padding(horizontal = 14.dp, vertical = 10.dp)
        ) {
            // Üst Bar
            Row(
                modifier = Modifier.fillMaxWidth().height(42.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                if (!isEmbedded) {
                    Surface(
                        onClick = onClose,
                        shape = RoundedCornerShape(8.dp),
                        color = pal.bgInput,
                        border = BorderStroke(0.5.dp, pal.border)
                    ) {
                        Box(modifier = Modifier.size(32.dp), contentAlignment = Alignment.Center) {
                            Icon(
                                Icons.AutoMirrored.Filled.ArrowBack,
                                contentDescription = "Geri",
                                tint = pal.textPri,
                                modifier = Modifier.size(16.dp)
                            )
                        }
                    }
                    Spacer(modifier = Modifier.width(10.dp))
                }

                Text(
                    text = "Arkadaşlar & Jam",
                    fontSize = 20.sp,
                    fontWeight = FontWeight.ExtraBold,
                    color = pal.textPri
                )

                Spacer(modifier = Modifier.weight(1f))

                Box(
                    modifier = Modifier
                        .size(8.dp)
                        .clip(CircleShape)
                        .background(if (isConnected) pal.greenAccent else pal.danger)
                )
                Spacer(modifier = Modifier.width(6.dp))
                Text(
                    text = if (isConnected) "Canlı" else "Bağlan..",
                    color = if (isConnected) pal.greenText else pal.danger,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.SemiBold
                )

                Spacer(modifier = Modifier.width(4.dp))

                IconButton(onClick = { friendsManager.requestAllStatuses() }, modifier = Modifier.size(32.dp)) {
                    Icon(Icons.Default.Refresh, contentDescription = "Yenile", tint = pal.textDim, modifier = Modifier.size(17.dp))
                }
            }

            Spacer(modifier = Modifier.height(6.dp))

            // SENİN ETİKETİN KARTI
            Surface(
                shape = RoundedCornerShape(12.dp),
                color = pal.bgCard,
                border = BorderStroke(1.dp, if (isEditingInline) pal.greenAccent else pal.border),
                modifier = Modifier.fillMaxWidth()
            ) {
                if (isEditingInline) {
                    Column(modifier = Modifier.padding(12.dp)) {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text(
                                text = "ADINI DÜZENLE (#${myTag.substringAfter("#", "0000")} SABİT)",
                                color = pal.greenText,
                                fontSize = 10.sp,
                                fontWeight = FontWeight.Bold,
                                letterSpacing = 0.5.sp
                            )
                            Text(
                                text = "#${myTag.substringAfter("#", "0000")}",
                                color = pal.greenText,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold
                            )
                        }
                        Spacer(modifier = Modifier.height(8.dp))
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            OutlinedTextField(
                                value = newNameInput,
                                onValueChange = { newNameInput = it.replace("#", "").take(20) },
                                singleLine = true,
                                placeholder = { Text("Yeni kullanıcı adın...", color = pal.textMuted, fontSize = 12.sp) },
                                modifier = Modifier.weight(1f),
                                shape = RoundedCornerShape(8.dp),
                                colors = OutlinedTextFieldDefaults.colors(
                                    focusedTextColor = pal.textPri,
                                    unfocusedTextColor = pal.textPri,
                                    focusedBorderColor = pal.greenAccent,
                                    unfocusedBorderColor = pal.border,
                                    focusedContainerColor = pal.bgInput,
                                    unfocusedContainerColor = pal.bgInput
                                )
                            )
                            Spacer(modifier = Modifier.width(6.dp))
                            Surface(
                                onClick = {
                                    if (newNameInput.isNotBlank()) {
                                        friendsManager.updateMyName(newNameInput.trim())
                                        isEditingInline = false
                                    }
                                },
                                shape = RoundedCornerShape(8.dp),
                                color = pal.greenAccent
                            ) {
                                Text(
                                    text = "✓ Kaydet",
                                    color = pal.onGreen,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.Bold,
                                    modifier = Modifier.padding(horizontal = 10.dp, vertical = 9.dp)
                                )
                            }
                            Spacer(modifier = Modifier.width(4.dp))
                            Surface(
                                onClick = { isEditingInline = false },
                                shape = RoundedCornerShape(8.dp),
                                color = pal.bgElevated,
                                border = BorderStroke(0.5.dp, pal.border)
                            ) {
                                Text(
                                    text = "İptal",
                                    color = pal.textDim,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    modifier = Modifier.padding(horizontal = 8.dp, vertical = 9.dp)
                                )
                            }
                        }
                    }
                } else {
                    Row(
                        modifier = Modifier.padding(12.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Box(
                            modifier = Modifier
                                .size(42.dp)
                                .clip(CircleShape)
                                .background(pal.greenSoftPill),
                            contentAlignment = Alignment.Center
                        ) {
                            Text(
                                text = (myName.firstOrNull() ?: myTag.firstOrNull() ?: 'U').uppercase(),
                                color = pal.greenText,
                                fontSize = 17.sp,
                                fontWeight = FontWeight.Bold
                            )
                            Box(
                                modifier = Modifier
                                    .size(10.dp)
                                    .clip(CircleShape)
                                    .background(pal.greenAccent)
                                    .align(Alignment.BottomEnd)
                            )
                        }

                        Spacer(modifier = Modifier.width(10.dp))

                        Column(modifier = Modifier.weight(1f)) {
                            Row(verticalAlignment = Alignment.CenterVertically) {
                                Text(
                                    text = "SENİN ETİKETİN",
                                    color = pal.textMuted,
                                    fontSize = 10.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    letterSpacing = 0.8.sp
                                )
                                Spacer(modifier = Modifier.width(5.dp))
                                Icon(
                                    Icons.Default.Edit,
                                    contentDescription = "Adı Düzenle",
                                    tint = pal.greenText,
                                    modifier = Modifier
                                        .size(13.dp)
                                        .clickable {
                                            newNameInput = myName
                                            isEditingInline = true
                                        }
                                )
                            }
                            Text(
                                text = myTag,
                                color = pal.greenText,
                                fontSize = 14.sp,
                                fontWeight = FontWeight.Bold,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis
                            )
                        }

                        Row(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalAlignment = Alignment.CenterVertically) {
                            Surface(
                                onClick = {
                                    newNameInput = myName
                                    isEditingInline = true
                                },
                                shape = RoundedCornerShape(8.dp),
                                color = pal.bgElevated,
                                border = BorderStroke(0.5.dp, pal.border)
                            ) {
                                Text(
                                    text = "Düzenle",
                                    color = pal.textPri,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    modifier = Modifier.padding(horizontal = 8.dp, vertical = 6.dp)
                                )
                            }

                            Surface(
                                onClick = {
                                    val inviteLink = android.net.Uri.Builder()
                                        .scheme("aurns")
                                        .authority("friend")
                                        .appendPath("add")
                                        .appendQueryParameter("tag", myTag)
                                        .build()
                                        .toString()
                                    val clipboard = context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                                    clipboard.setPrimaryClip(ClipData.newPlainText("Aurns davet bağlantısı", inviteLink))
                                    isCopied = true
                                    Toast.makeText(context, "Arkadaş davet bağlantısı kopyalandı", Toast.LENGTH_SHORT).show()
                                },
                                shape = RoundedCornerShape(8.dp),
                                color = pal.greenSoftPill,
                                border = BorderStroke(0.5.dp, pal.greenAccent)
                            ) {
                                Text(
                                    text = "Linki Paylaş",
                                    color = pal.greenText,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)
                                )
                            }

                            Surface(
                                onClick = {
                                    val clipboard = context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                                    clipboard.setPrimaryClip(ClipData.newPlainText("Aurns Tag", myTag))
                                    isCopied = true
                                    Toast.makeText(context, "Etiket kopyalandı!", Toast.LENGTH_SHORT).show()
                                },
                                shape = RoundedCornerShape(8.dp),
                                color = if (isCopied) pal.greenAccent else pal.bgElevated,
                                border = BorderStroke(0.5.dp, if (isCopied) pal.greenAccent else pal.border)
                            ) {
                                Text(
                                    text = if (isCopied) "✓ Kopyalandı" else "Kopyala",
                                    color = if (isCopied) pal.onGreen else pal.textPri,
                                    fontSize = 11.sp,
                                    fontWeight = FontWeight.SemiBold,
                                    modifier = Modifier.padding(horizontal = 10.dp, vertical = 6.dp)
                                )
                            }
                        }
                    }
                }
            }

            // Gelen Canlı Jam Daveti Kartı
            if (jamState.hasIncomingInvite) {
                Spacer(modifier = Modifier.height(8.dp))
                Surface(
                    shape = RoundedCornerShape(14.dp),
                    color = pal.greenSoftCard,
                    border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.72f)),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 12.dp, vertical = 9.dp),
                        verticalAlignment = Alignment.CenterVertically
                    ) {
                        Column(modifier = Modifier.weight(1f)) {
                            Text(
                                text = "🎧 CANLI JAM DAVETİ",
                                color = pal.greenText,
                                fontSize = 10.sp,
                                fontWeight = FontWeight.Bold,
                                letterSpacing = 0.6.sp
                            )
                            Text(
                                text = "${jamState.inviterName.ifBlank { jamState.inviterTag }} seni ortak dinlemeye çağırıyor!",
                                color = pal.textPri,
                                fontSize = 12.sp,
                                fontWeight = FontWeight.SemiBold,
                                maxLines = 1,
                                overflow = TextOverflow.Ellipsis
                            )
                        }
                        Spacer(modifier = Modifier.width(8.dp))
                        Box(
                            modifier = Modifier
                                .clip(CircleShape)
                                .background(pal.greenAccent)
                                .clickable { friendsManager.acceptJamInvite() }
                                .padding(horizontal = 12.dp, vertical = 6.dp),
                            contentAlignment = Alignment.Center
                        ) {
                            Text("Katıl", color = pal.onGreen, fontSize = 11.sp, fontWeight = FontWeight.ExtraBold)
                        }
                        Spacer(modifier = Modifier.width(6.dp))
                        Surface(
                            onClick = { friendsManager.rejectJamInvite() },
                            shape = RoundedCornerShape(8.dp),
                            color = pal.bgElevated,
                            border = BorderStroke(0.5.dp, pal.border)
                        ) {
                            Text(
                                text = "✕",
                                color = pal.textDim,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.Bold,
                                modifier = Modifier.padding(horizontal = 8.dp, vertical = 6.dp)
                            )
                        }
                    }
                }
            }

            // Aktif Jam Odası Katılımcı Özeti & Paylaşılabilir Oda Kodu Kartı
            if (jamState.isActive || jamState.isInviting) {
                Spacer(modifier = Modifier.height(8.dp))
                Surface(
                    shape = RoundedCornerShape(14.dp),
                    color = pal.greenSoftCard,
                    border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.72f)),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(modifier = Modifier.padding(horizontal = 12.dp, vertical = 9.dp)) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Column(modifier = Modifier.weight(1f)) {
                                Text(
                                    text = jamState.formatHeadline(),
                                    color = pal.textPri,
                                    fontSize = 12.sp,
                                    fontWeight = FontWeight.Bold
                                )
                                if (jamState.roomDisplayCode.isNotBlank()) {
                                    Text(
                                        text = "ODA KODU: ${jamState.roomDisplayCode}",
                                        color = pal.greenText,
                                        fontSize = 13.sp,
                                        fontWeight = FontWeight.ExtraBold,
                                        letterSpacing = 1.sp
                                    )
                                }
                                Text(
                                    text = "Kodu paylaş — arkadaş ekli olmasa da bu kodla katılabilir.",
                                    color = pal.textMuted,
                                    fontSize = 10.sp
                                )
                            }
                            Spacer(modifier = Modifier.width(6.dp))
                            if (jamState.roomDisplayCode.isNotBlank()) {
                                Surface(
                                    onClick = {
                                        val clipboard = context.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
                                        clipboard.setPrimaryClip(ClipData.newPlainText("Aurns Room Code", jamState.roomDisplayCode))
                                        isRoomCodeCopied = true
                                        Toast.makeText(context, "Oda kodu kopyalandı: ${jamState.roomDisplayCode}", Toast.LENGTH_SHORT).show()
                                    },
                                    shape = CircleShape,
                                    color = if (isRoomCodeCopied) pal.greenAccent else pal.bgElevated,
                                    border = BorderStroke(0.5.dp, pal.greenAccent)
                                ) {
                                    Text(
                                        text = if (isRoomCodeCopied) "✓ Kopyalandı" else "Kopyala",
                                        color = if (isRoomCodeCopied) pal.onGreen else pal.textPri,
                                        fontSize = 11.sp,
                                        fontWeight = FontWeight.Bold,
                                        modifier = Modifier.padding(horizontal = 10.dp, vertical = 5.dp)
                                    )
                                }
                                Spacer(modifier = Modifier.width(6.dp))
                            }
                            Surface(
                                onClick = { friendsManager.leaveJamRoom() },
                                shape = CircleShape,
                                color = pal.dangerBg,
                                border = BorderStroke(0.5.dp, pal.danger)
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
            }

            // Oda Oluştur & Oda Adı/Kodu ile Katıl Kartları
            if (!jamState.isActive && !jamState.isInviting) {
                val submitJoinRoom = {
                    val trimmed = roomCodeInput.trim().trimStart('#')
                    if (trimmed.isBlank()) {
                        roomJoinError = "Oda kodu veya adı girin (Örn: K7M9P2)"
                    } else if (!friendsManager.joinJamRoomByCode(trimmed)) {
                        roomJoinError = "En az 2 geçerli harf/rakam içeren bir kod girin"
                    } else {
                        roomJoinError = null
                        roomCodeInput = ""
                        Toast.makeText(context, "Odaya katılınıyor...", Toast.LENGTH_SHORT).show()
                    }
                }

                Spacer(modifier = Modifier.height(8.dp))
                Surface(
                    onClick = {
                        roomJoinError = null
                        val createdId = friendsManager.createJamRoom()
                        val dispCode = com.aurns.player.friends.FriendsProtocol.formatRoomDisplayCode(createdId)
                        Toast.makeText(context, "Oda oluşturuldu: $dispCode", Toast.LENGTH_SHORT).show()
                    },
                    shape = RoundedCornerShape(14.dp),
                    color = pal.greenSoftCard,
                    border = BorderStroke(1.dp, pal.greenAccent.copy(alpha = 0.72f)),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Row(
                        modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp),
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
                                text = "Oda Oluştur",
                                color = pal.textPri,
                                fontSize = 13.sp,
                                fontWeight = FontWeight.Bold
                            )
                            Text(
                                text = "Kodu paylaş, herkes doğrudan bağlansın",
                                color = pal.greenText,
                                fontSize = 10.sp
                            )
                        }
                        Spacer(modifier = Modifier.width(6.dp))
                        Surface(
                            shape = CircleShape,
                            color = pal.greenAccent
                        ) {
                            Text(
                                text = "+ Oluştur",
                                color = pal.onGreen,
                                fontSize = 11.sp,
                                fontWeight = FontWeight.ExtraBold,
                                modifier = Modifier.padding(horizontal = 12.dp, vertical = 6.dp)
                            )
                        }
                    }
                }

                Spacer(modifier = Modifier.height(8.dp))
                Surface(
                    shape = RoundedCornerShape(12.dp),
                    color = pal.bgCard,
                    border = BorderStroke(0.5.dp, pal.border),
                    modifier = Modifier.fillMaxWidth()
                ) {
                    Column(modifier = Modifier.padding(horizontal = 12.dp, vertical = 9.dp)) {
                        Text(
                            text = "ODA ADI / KODU İLE KATIL",
                            color = pal.textMuted,
                            fontSize = 10.sp,
                            fontWeight = FontWeight.SemiBold,
                            letterSpacing = 0.6.sp
                        )
                        Spacer(modifier = Modifier.height(6.dp))
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            OutlinedTextField(
                                value = roomCodeInput,
                                onValueChange = {
                                    roomCodeInput = it
                                    if (roomJoinError != null) roomJoinError = null
                                },
                                placeholder = { Text("Örn: K7M9P2", color = pal.textDim, fontSize = 12.sp) },
                                singleLine = true,
                                keyboardOptions = KeyboardOptions(imeAction = ImeAction.Done),
                                keyboardActions = KeyboardActions(onDone = { submitJoinRoom() }),
                                shape = RoundedCornerShape(10.dp),
                                colors = OutlinedTextFieldDefaults.colors(
                                    focusedTextColor = pal.textPri,
                                    unfocusedTextColor = pal.textPri,
                                    focusedBorderColor = pal.greenAccent,
                                    unfocusedBorderColor = pal.border,
                                    focusedContainerColor = pal.bgInput,
                                    unfocusedContainerColor = pal.bgInput
                                ),
                                modifier = Modifier.weight(1f)
                            )
                            Spacer(modifier = Modifier.width(8.dp))
                            Button(
                                onClick = submitJoinRoom,
                                colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent),
                                shape = CircleShape,
                                contentPadding = PaddingValues(horizontal = 18.dp, vertical = 12.dp)
                            ) {
                                Text("Katıl", color = pal.onGreen, fontSize = 12.sp, fontWeight = FontWeight.ExtraBold)
                            }
                        }
                        roomJoinError?.let { err ->
                            Spacer(modifier = Modifier.height(4.dp))
                            Text(text = err, color = pal.danger, fontSize = 11.sp)
                        }
                    }
                }
            }

            Spacer(modifier = Modifier.height(10.dp))

            // SEGMENTED CONTROL SEKMELER
            Surface(
                shape = RoundedCornerShape(10.dp),
                color = pal.bgCard,
                border = BorderStroke(0.5.dp, pal.border),
                modifier = Modifier.fillMaxWidth()
            ) {
                Row(
                    modifier = Modifier.padding(3.dp),
                    horizontalArrangement = Arrangement.SpaceEvenly
                ) {
                    val tabs = listOf(
                        "Liste (${friends.size})",
                        if (pendingRequests.isNotEmpty()) "İstek (${pendingRequests.size})" else "İstekler",
                        "+ Ekle"
                    )
                    tabs.forEachIndexed { index, label ->
                        val isSelected = (selectedTab == index)
                        Surface(
                            onClick = { selectedTab = index },
                            shape = RoundedCornerShape(8.dp),
                            color = if (isSelected) pal.selBg else Color.Transparent,
                            modifier = Modifier.weight(1f)
                        ) {
                            Text(
                                text = label,
                                color = if (isSelected) pal.selFg else pal.textDim,
                                fontSize = 12.sp,
                                fontWeight = if (isSelected) FontWeight.Bold else FontWeight.Normal,
                                textAlign = TextAlign.Center,
                                modifier = Modifier.padding(vertical = 7.dp)
                            )
                        }
                    }
                }
            }

            Spacer(modifier = Modifier.height(10.dp))

            when (selectedTab) {
                0 -> {
                    if (friends.isEmpty()) {
                        Box(
                            modifier = Modifier.fillMaxWidth().weight(1f),
                            contentAlignment = Alignment.Center
                        ) {
                            Column(horizontalAlignment = Alignment.CenterHorizontally) {
                                Icon(Icons.Default.PersonAdd, contentDescription = null, tint = pal.textMuted, modifier = Modifier.size(40.dp))
                                Spacer(modifier = Modifier.height(6.dp))
                                Text("Henüz arkadaş eklemediniz", color = pal.textDim, fontSize = 13.sp, fontWeight = FontWeight.SemiBold)
                                Spacer(modifier = Modifier.height(2.dp))
                                Text("'+ Ekle' sekmesinden arkadaşının etiketini girerek davet gönder.", color = pal.textMuted, fontSize = 11.sp, textAlign = TextAlign.Center)
                            }
                        }
                    } else {
                        val roomOpen = jamState.isActive || jamState.isInviting
                        LazyColumn(modifier = Modifier.fillMaxSize()) {
                            items(friends, key = { FriendsManager.extractTagId(it.tag).ifBlank { it.tag } }) { friend ->
                                val inRoom = jamState.isFriendInRoom(friend.tag)
                                val isInvitingOnly = jamState.isInviting && !jamState.isActive && inRoom
                                FriendRowItem(
                                    friend = friend,
                                    isInJamRoom = inRoom,
                                    isInvitingWaiting = isInvitingOnly,
                                    isRoomOpen = roomOpen,
                                    onInviteJam = {
                                        if (isInvitingOnly && jamState.members.isEmpty()) {
                                            friendsManager.leaveJamRoom()
                                        } else if (!inRoom) {
                                            friendsManager.requestAllStatuses()
                                            friendsManager.inviteFriendToJam(friend.tag, friend.name)
                                            Toast.makeText(
                                                context,
                                                "🎧 ${friend.name} Jam odasına davet edildi!",
                                                Toast.LENGTH_SHORT
                                            ).show()
                                        }
                                    },
                                    onEditJamPref = { editingJamPrefFriend = friend },
                                    onRemove = { confirmRemoveFriend = friend }
                                )
                                Spacer(modifier = Modifier.height(6.dp))
                            }
                        }
                    }
                }

                1 -> {
                    if (pendingRequests.isEmpty()) {
                        Box(
                            modifier = Modifier.fillMaxWidth().weight(1f),
                            contentAlignment = Alignment.Center
                        ) {
                            Text("Bekleyen arkadaşlık isteği yok", color = pal.textMuted, fontSize = 13.sp)
                        }
                    } else {
                        LazyColumn(modifier = Modifier.fillMaxSize()) {
                            items(pendingRequests, key = { it.tag }) { req ->
                                PendingRequestItem(
                                    request = req,
                                    onAccept = {
                                        pendingJamPrefIsAccept = true
                                        pendingJamPrefTag = req.tag
                                    },
                                    onReject = { friendsManager.rejectFriendRequest(req.tag) }
                                )
                                Spacer(modifier = Modifier.height(6.dp))
                            }
                        }
                    }
                }

                2 -> {
                    Column(
                        modifier = Modifier.fillMaxWidth().weight(1f)
                    ) {
                        Text(
                            text = "Arkadaş Ekle",
                            color = pal.textPri,
                            fontSize = 14.sp,
                            fontWeight = FontWeight.Bold
                        )
                        Spacer(modifier = Modifier.height(4.dp))
                        Text(
                            text = "Arkadaşının etiketini yaz (ör. Ahmet#4821 veya #4821)",
                            color = pal.textMuted,
                            fontSize = 12.sp
                        )

                        Spacer(modifier = Modifier.height(12.dp))

                        OutlinedTextField(
                            value = addTagInput,
                            onValueChange = {
                                addTagInput = it.take(30)
                                checkStatusMessage = null
                            },
                            placeholder = { Text("KullanıcıAdı#1234 veya #1234", color = pal.textMuted) },
                            singleLine = true,
                            enabled = !isCheckingUser,
                            modifier = Modifier.fillMaxWidth(),
                            shape = RoundedCornerShape(10.dp),
                            colors = OutlinedTextFieldDefaults.colors(
                                focusedTextColor = pal.textPri,
                                unfocusedTextColor = pal.textPri,
                                focusedBorderColor = pal.greenAccent,
                                unfocusedBorderColor = pal.border,
                                focusedContainerColor = pal.bgInput,
                                unfocusedContainerColor = pal.bgInput,
                                cursorColor = pal.greenAccent
                            )
                        )

                        Spacer(modifier = Modifier.height(12.dp))

                        Button(
                            onClick = {
                                if (addTagInput.isBlank()) {
                                    checkStatusMessage = "Lütfen bir kullanıcı etiketi girin!"
                                    isCheckError = true
                                    return@Button
                                }
                                val preCheck = friendsManager.validateTargetTag(addTagInput)
                                if (preCheck.isFailure) {
                                    checkStatusMessage = preCheck.exceptionOrNull()?.message
                                        ?: "Geçersiz kullanıcı etiketi!"
                                    isCheckError = true
                                    return@Button
                                }
                                checkStatusMessage = null
                                pendingJamPrefIsAccept = false
                                pendingJamPrefTag = addTagInput
                            },
                            enabled = !isCheckingUser,
                            colors = ButtonDefaults.buttonColors(containerColor = pal.greenAccent),
                            shape = CircleShape,
                            modifier = Modifier.fillMaxWidth().height(44.dp)
                        ) {
                            if (isCheckingUser) {
                                CircularProgressIndicator(
                                    modifier = Modifier.size(18.dp),
                                    color = pal.onGreen,
                                    strokeWidth = 2.dp
                                )
                                Spacer(modifier = Modifier.width(8.dp))
                                Text("Kullanıcı Aranıyor...", color = pal.onGreen, fontWeight = FontWeight.ExtraBold)
                            } else {
                                Text("İstek Gönder", color = pal.onGreen, fontWeight = FontWeight.ExtraBold)
                            }
                        }

                        if (checkStatusMessage != null) {
                            Spacer(modifier = Modifier.height(12.dp))
                            Surface(
                                shape = RoundedCornerShape(10.dp),
                                color = if (isCheckError) pal.dangerBg else pal.greenSoftCard,
                                border = BorderStroke(1.dp, if (isCheckError) pal.danger else pal.greenAccent),
                                modifier = Modifier.fillMaxWidth()
                            ) {
                                Row(
                                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 10.dp),
                                    verticalAlignment = Alignment.CenterVertically
                                ) {
                                    Icon(
                                        imageVector = if (isCheckError) Icons.Default.Close else Icons.Default.Check,
                                        contentDescription = null,
                                        tint = if (isCheckError) pal.danger else pal.greenText,
                                        modifier = Modifier.size(18.dp)
                                    )
                                    Spacer(modifier = Modifier.width(8.dp))
                                    Text(
                                        text = checkStatusMessage ?: "",
                                        color = if (isCheckError) pal.danger else pal.greenText,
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

        // ARKADAŞI KALDIRMA ONAY DİYALOĞU
        confirmRemoveFriend?.let { target ->
            AurnsGlassModal(
                onDismissRequest = { confirmRemoveFriend = null },
                title = { Text("Arkadaşı Kaldır", color = Color.White, fontWeight = FontWeight.Bold) },
                text = {
                    Text(
                        "${target.name} arkadaş listenden çıkarılsın mı?",
                        color = Color(0xFFD0D6E2),
                        fontSize = 13.sp
                    )
                },
                confirmButton = {
                    Button(
                        onClick = {
                            val tag = target.tag
                            confirmRemoveFriend = null
                            friendsManager.removeFriend(tag)
                        },
                        colors = ButtonDefaults.buttonColors(containerColor = pal.danger)
                    ) {
                        Text("Çıkar", color = Color.White, fontWeight = FontWeight.Bold)
                    }
                },
                dismissButton = {
                    TextButton(onClick = { confirmRemoveFriend = null }) {
                        Text("Vazgeç", color = Color(0xFF94A3B8))
                    }
                }
            )
        }

        // ARKADAŞ BAZLI JAM AYARLARI DİYALOĞU (0: Sor, 1: Akıştan Çal, 2: Kütüphanede Kalsın, 3: Jam Bitince Sil)
        editingJamPrefFriend?.let { target ->
            val curPref = friendsManager.getFriendJamPref(target.tag)
            AurnsGlassModal(
                onDismissRequest = { editingJamPrefFriend = null },
                title = { Text("⚙ Arkadaş Jam Ayarları", color = Color.White, fontWeight = FontWeight.Bold) },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text(
                            "${target.name} (${target.tag}) ile ortak Jam odasındayken şarkı tercihi:",
                            color = Color(0xFFD0D6E2),
                            fontSize = 13.sp
                        )
                        val prefs = listOf(
                            0 to "0: Her Jam Başladığında Bana Sor",
                            1 to "1: İndirmeden Akıştan Çal",
                            2 to "2: İndir ve Kütüphanede Kalsın",
                            3 to "3: İndir ama Jam Bitince Sil"
                        )
                        prefs.forEach { (code, label) ->
                            Surface(
                                onClick = {
                                    friendsManager.setFriendJamPref(target.tag, code)
                                    onSetJamKeepDownloads(code == 2)
                                    editingJamPrefFriend = null
                                    Toast.makeText(context, "✓ Tercih güncellendi: $label", Toast.LENGTH_SHORT).show()
                                },
                                shape = RoundedCornerShape(10.dp),
                                color = if (curPref == code) GlassCardSelectedBg else GlassCardBg,
                                border = BorderStroke(1.dp, if (curPref == code) GlassTextAccent else GlassCardBorder),
                                modifier = Modifier.fillMaxWidth()
                            ) {
                                Text(
                                    text = label,
                                    color = if (curPref == code) GlassTextAccent else GlassTextPrimary,
                                    fontSize = 13.sp,
                                    fontWeight = if (curPref == code) FontWeight.Bold else FontWeight.Normal,
                                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp)
                                )
                            }
                        }
                    }
                },
                dismissButton = {
                    TextButton(onClick = { editingJamPrefFriend = null }) {
                        Text("Kapat", color = Color(0xFF94A3B8))
                    }
                }
            )
        }

        // JAM MÜZİK TERCİHİ DİYALOĞU (İstek Gönder & Kabul Et)
        pendingJamPrefTag?.let { targetTag ->
            val isAcceptFlow = pendingJamPrefIsAccept
            val resolveJamChoice: (Int) -> Unit = { code ->
                friendsManager.setFriendJamPref(targetTag, code)
                onSetJamKeepDownloads(code == 2)
                pendingJamPrefTag = null
                if (isAcceptFlow) {
                    val wasLast = pendingRequests.size <= 1
                    friendsManager.acceptFriendRequest(targetTag)
                    if (wasLast) selectedTab = 0
                } else {
                    addScope.launch {
                        isCheckingUser = true
                        checkStatusMessage = null
                        val res = friendsManager.checkUserAndSendRequest(targetTag)
                        isCheckingUser = false
                        if (res.isSuccess) {
                            checkStatusMessage = "✓ İstek gönderildi!"
                            isCheckError = false
                            addTagInput = ""
                        } else {
                            checkStatusMessage = res.exceptionOrNull()?.message
                                ?: "Böyle bir kullanıcı bulunamadı!"
                            isCheckError = true
                        }
                    }
                }
            }

            AurnsGlassModal(
                onDismissRequest = { pendingJamPrefTag = null },
                title = { Text("Jam Müzik Tercihi", color = Color.White, fontWeight = FontWeight.Bold) },
                text = {
                    Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
                        Text(
                            "Bu arkadaşınızla Jam yaparken müzik tercihi ne olsun?",
                            color = Color(0xFFD0D6E2),
                            fontSize = 13.sp
                        )
                        val prefs = listOf(
                            0 to "0: Her Jam Başladığında Bana Sor",
                            1 to "1: İndirmeden Akıştan Çal",
                            2 to "2: İndir ve Kütüphanede Kalsın",
                            3 to "3: İndir ama Jam Bitince Sil"
                        )
                        prefs.forEach { (code, label) ->
                            Surface(
                                onClick = { resolveJamChoice(code) },
                                shape = RoundedCornerShape(10.dp),
                                color = GlassCardBg,
                                border = BorderStroke(1.dp, GlassCardBorder),
                                modifier = Modifier.fillMaxWidth()
                            ) {
                                Text(
                                    text = label,
                                    color = GlassTextPrimary,
                                    fontSize = 13.sp,
                                    fontWeight = FontWeight.Normal,
                                    modifier = Modifier.padding(horizontal = 14.dp, vertical = 10.dp)
                                )
                            }
                        }
                    }
                },
                dismissButton = {
                    TextButton(onClick = { pendingJamPrefTag = null }) {
                        Text("Vazgeç", color = Color(0xFF94A3B8))
                    }
                }
            )
        }
    }
}

@Composable
fun FriendRowItem(
    friend: FriendItem,
    isInJamRoom: Boolean,
    isInvitingWaiting: Boolean,
    isRoomOpen: Boolean,
    onInviteJam: () -> Unit,
    onEditJamPref: () -> Unit,
    onRemove: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    Surface(
        shape = RoundedCornerShape(12.dp),
        color = if (isInJamRoom) pal.greenSoftCard else pal.bgCard,
        border = BorderStroke(0.75.dp, if (isInJamRoom) pal.greenAccent else pal.border),
        modifier = Modifier.fillMaxWidth()
    ) {
        Row(
            modifier = Modifier.padding(10.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Box(
                modifier = Modifier
                    .size(38.dp)
                    .clip(CircleShape)
                    .background(pal.greenSoftPill),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = (friend.name.firstOrNull() ?: 'U').uppercase(),
                    color = pal.greenText,
                    fontSize = 15.sp,
                    fontWeight = FontWeight.Bold
                )
                Box(
                    modifier = Modifier
                        .size(9.dp)
                        .clip(CircleShape)
                        .background(if (friend.isOnline) pal.greenAccent else pal.textMuted)
                        .align(Alignment.BottomEnd)
                )
            }

            Spacer(modifier = Modifier.width(10.dp))

            Column(modifier = Modifier.weight(1f)) {
                Text(
                    text = friend.name,
                    color = pal.textPri,
                    fontSize = 13.sp,
                    fontWeight = FontWeight.Bold,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
                Text(
                    text = friend.tag,
                    color = pal.textMuted,
                    fontSize = 10.sp,
                    maxLines = 1
                )
                val statusLabel = when {
                    !friend.isOnline -> "Çevrimdışı"
                    friend.isPlaying && friend.currentTrack.isNotBlank() -> "🎵 ${friend.currentTrack}"
                    else -> "Çevrimiçi"
                }
                val statusColor = when {
                    !friend.isOnline -> pal.textMuted
                    else -> pal.greenText
                }
                Text(
                    text = statusLabel,
                    color = statusColor,
                    fontSize = 11.sp,
                    fontWeight = if (friend.isPlaying) FontWeight.SemiBold else FontWeight.Normal,
                    maxLines = 1,
                    overflow = TextOverflow.Ellipsis
                )
            }

            // Jam Butonu Her Zaman Görünür ve Tıklanabilir
            Surface(
                onClick = onInviteJam,
                shape = CircleShape,
                color = when {
                    isInJamRoom -> pal.greenSoftPill
                    friend.isOnline -> pal.greenAccent
                    else -> pal.bgInput
                },
                border = BorderStroke(
                    0.75.dp,
                    when {
                        isInJamRoom -> pal.greenAccent
                        friend.isOnline -> pal.greenAccent
                        else -> pal.border
                    }
                ),
                modifier = Modifier.padding(end = 4.dp)
            ) {
                Text(
                    text = when {
                        isInvitingWaiting -> "Bekliyor"
                        isInJamRoom -> "Odada"
                        isRoomOpen -> "+ Davet"
                        else -> "Jam"
                    },
                    color = when {
                        isInJamRoom -> pal.greenText
                        friend.isOnline -> pal.onGreen
                        else -> pal.textDim
                    },
                    fontSize = 11.sp,
                    fontWeight = FontWeight.ExtraBold,
                    modifier = Modifier.padding(horizontal = 11.dp, vertical = 5.dp)
                )
            }

            IconButton(onClick = onEditJamPref, modifier = Modifier.size(28.dp)) {
                Icon(
                    Icons.Default.Settings,
                    contentDescription = "⚙ Jam Ayarları",
                    tint = pal.textDim,
                    modifier = Modifier.size(16.dp)
                )
            }

            IconButton(onClick = onRemove, modifier = Modifier.size(28.dp)) {
                Icon(Icons.Default.Close, contentDescription = "Arkadaşı Kaldır", tint = pal.textMuted, modifier = Modifier.size(15.dp))
            }
        }
    }
}

@Composable
fun PendingRequestItem(
    request: FriendRequest,
    onAccept: () -> Unit,
    onReject: () -> Unit
) {
    val pal = LocalAurnsPalette.current
    Surface(
        shape = RoundedCornerShape(12.dp),
        color = pal.bgCard,
        border = BorderStroke(0.75.dp, pal.border),
        modifier = Modifier.fillMaxWidth()
    ) {
        Row(
            modifier = Modifier.padding(10.dp),
            verticalAlignment = Alignment.CenterVertically
        ) {
            Column(modifier = Modifier.weight(1f)) {
                Text(text = request.name, color = pal.textPri, fontSize = 13.sp, fontWeight = FontWeight.Bold)
                Text(text = request.tag, color = pal.textDim, fontSize = 11.sp)
                Text(text = "Arkadaşlık isteği gönderdi", color = pal.greenText, fontSize = 10.sp)
            }

            Surface(
                onClick = onAccept,
                shape = CircleShape,
                color = pal.greenAccent
            ) {
                Text(
                    text = "Kabul",
                    color = pal.onGreen,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.ExtraBold,
                    modifier = Modifier.padding(horizontal = 12.dp, vertical = 5.dp)
                )
            }
            Spacer(modifier = Modifier.width(6.dp))
            Surface(
                onClick = onReject,
                shape = RoundedCornerShape(8.dp),
                color = pal.bgInput,
                border = BorderStroke(0.5.dp, pal.border)
            ) {
                Text(
                    text = "✕",
                    color = pal.textDim,
                    fontSize = 11.sp,
                    fontWeight = FontWeight.Bold,
                    modifier = Modifier.padding(horizontal = 8.dp, vertical = 5.dp)
                )
            }
        }
    }
}
