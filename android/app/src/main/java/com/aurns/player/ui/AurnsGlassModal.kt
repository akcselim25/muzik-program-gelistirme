package com.aurns.player.ui

import androidx.activity.compose.BackHandler
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.interaction.MutableInteractionSource
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.window.Dialog
import androidx.compose.ui.window.DialogProperties

// Koyu-mavi modern cam modal renkleri (Direct2D ve Aurns Gece Mavisi ile %100 Uyumlu)
val GlassModalBg = Color(0xF0101830)
val GlassModalBorder = Color(0x992652D7)
val GlassModalOverlay = Color(0x99000000)
val GlassCardBg = Color(0xFF162244)
val GlassCardSelectedBg = Color(0xFF1E3266)
val GlassCardBorder = Color(0x4D6B99FF)
val GlassTextPrimary = Color.White
val GlassTextSecondary = Color(0xFFD0D6E2)
val GlassTextMuted = Color(0xFF94A3B8)
val GlassTextAccent = Color(0xFF6B99FF)

@Composable
fun AurnsGlassModal(
    onDismissRequest: () -> Unit,
    title: @Composable (() -> Unit)? = null,
    text: @Composable (() -> Unit)? = null,
    confirmButton: @Composable (() -> Unit)? = null,
    dismissButton: @Composable (() -> Unit)? = null,
    modifier: Modifier = Modifier
) {
    BackHandler(onBack = onDismissRequest)

    Dialog(
        onDismissRequest = onDismissRequest,
        properties = DialogProperties(
            dismissOnBackPress = true,
            dismissOnClickOutside = true,
            usePlatformDefaultWidth = false
        )
    ) {
        Box(
            modifier = Modifier
                .fillMaxSize()
                .background(GlassModalOverlay)
                .clickable(
                    interactionSource = remember { MutableInteractionSource() },
                    indication = null,
                    onClick = onDismissRequest
                ),
            contentAlignment = Alignment.Center
        ) {
            Surface(
                modifier = modifier
                    .fillMaxWidth(0.90f)
                    .widthIn(max = 420.dp)
                    .clickable(
                        interactionSource = remember { MutableInteractionSource() },
                        indication = null,
                        onClick = {} // Tıklamayı yut
                    )
                    .clip(RoundedCornerShape(24.dp))
                    .border(BorderStroke(1.2.dp, GlassModalBorder), RoundedCornerShape(24.dp)),
                color = GlassModalBg,
                shape = RoundedCornerShape(24.dp),
                tonalElevation = 8.dp
            ) {
                Column(
                    modifier = Modifier
                        .padding(24.dp)
                        .fillMaxWidth()
                        .heightIn(max = 560.dp)
                        .verticalScroll(rememberScrollState())
                ) {
                    if (title != null) {
                        CompositionLocalProvider(LocalContentColor provides Color.White) {
                            title()
                        }
                        Spacer(modifier = Modifier.height(14.dp))
                    }

                    if (text != null) {
                        CompositionLocalProvider(LocalContentColor provides Color(0xFFD0D6E2)) {
                            text()
                        }
                        Spacer(modifier = Modifier.height(20.dp))
                    }

                    if (confirmButton != null || dismissButton != null) {
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.End,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            if (dismissButton != null) {
                                dismissButton()
                                Spacer(modifier = Modifier.width(8.dp))
                            }
                            if (confirmButton != null) {
                                confirmButton()
                            }
                        }
                    }
                }
            }
        }
    }
}

// Kolay ikame ve tam eşleşme için alternatif GlassModal alias'ı
@Composable
fun GlassModal(
    onDismissRequest: () -> Unit,
    title: @Composable (() -> Unit)? = null,
    text: @Composable (() -> Unit)? = null,
    confirmButton: @Composable (() -> Unit)? = null,
    dismissButton: @Composable (() -> Unit)? = null,
    modifier: Modifier = Modifier
) {
    AurnsGlassModal(
        onDismissRequest = onDismissRequest,
        title = title,
        text = text,
        confirmButton = confirmButton,
        dismissButton = dismissButton,
        modifier = modifier
    )
}
