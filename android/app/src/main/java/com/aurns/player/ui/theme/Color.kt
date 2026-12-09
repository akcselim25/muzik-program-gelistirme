package com.aurns.player.ui.theme

import androidx.compose.runtime.Immutable
import androidx.compose.runtime.staticCompositionLocalOf
import androidx.compose.ui.graphics.Color

// Çekirdek Marka Vurgu Tokenları
val MidnightBlue      = Color(0xFF16358A)
val MidnightBlueHover = Color(0xFF2652D7)
val AccentAmber       = Color(0xFFFFB020)

@Immutable
data class AurnsPalette(
    val isLight: Boolean,
    val bgShell: Color,
    val bgSurface: Color,
    val bgCard: Color,
    val bgCardHover: Color,
    val bgElevated: Color,
    val bgInput: Color,
    val border: Color,
    val borderSubtle: Color,
    val divider: Color,
    val heroTop: Color,
    val nowPlayingTop: Color,
    val miniPlayerBg: Color,
    val textPri: Color,
    val textDim: Color,
    val textMuted: Color,
    val greenAccent: Color,
    val greenText: Color,
    val onGreen: Color,
    val playBg: Color,
    val playFg: Color,
    val selBg: Color,
    val selFg: Color,
    val greenSoftCard: Color,
    val greenSoftPill: Color,
    val activeRowBg: Color,
    val dragRowBg: Color,
    val danger: Color,
    val dangerBg: Color,
    val barTrack: Color
)

val DarkAurnsPalette = AurnsPalette(
    isLight       = false,
    bgShell       = Color(0xFF000000),
    bgSurface     = Color(0xFF121212),
    bgCard        = Color(0xFF181818),
    bgCardHover   = Color(0xFF242424),
    bgElevated    = Color(0xFF282828),
    bgInput       = Color(0xFF242424),
    border        = Color(0xFF2E2E2E),
    borderSubtle  = Color(0xFF1F1F1F),
    divider       = Color(0x14FFFFFF),
    heroTop       = Color(0xFF0B183D),
    nowPlayingTop = Color(0xFF0C1A42),
    miniPlayerBg  = Color(0xFF1E1E1E),
    textPri       = Color(0xFFFFFFFF),
    textDim       = Color(0xFFB3B3B3),
    textMuted     = Color(0xFF727272),
    greenAccent   = Color(0xFF16358A),
    greenText     = Color(0xFF6B99FF),
    onGreen       = Color(0xFFFFFFFF),
    playBg        = Color(0xFFFFFFFF),
    playFg        = Color(0xFF000000),
    selBg         = Color(0xFFFFFFFF),
    selFg         = Color(0xFF000000),
    greenSoftCard = Color(0xFF0E1A36),
    greenSoftPill = Color(0xFF13224A),
    activeRowBg   = Color(0xFF101B38),
    dragRowBg     = Color(0xFF16244A),
    danger        = Color(0xFFF15E6C),
    dangerBg      = Color(0xFF34181C),
    barTrack      = Color(0x29FFFFFF)
)

val LightAurnsPalette = AurnsPalette(
    isLight       = true,
    bgShell       = Color(0xFFEFF1F4),
    bgSurface     = Color(0xFFFFFFFF),
    bgCard        = Color(0xFFF4F6F9),
    bgCardHover   = Color(0xFFE8EBF0),
    bgElevated    = Color(0xFFDEE2E8),
    bgInput       = Color(0xFFE4E7EC),
    border        = Color(0x1A000000),
    borderSubtle  = Color(0x10000000),
    divider       = Color(0x14000000),
    heroTop       = Color(0xFFDDE6FC),
    nowPlayingTop = Color(0xFFD6E2FC),
    miniPlayerBg  = Color(0xFFFFFFFF),
    textPri       = Color(0xFF111114),
    textDim       = Color(0xFF52565C),
    textMuted     = Color(0xFF82868E),
    greenAccent   = Color(0xFF16358A),
    greenText     = Color(0xFF153488),
    onGreen       = Color(0xFFFFFFFF),
    playBg        = Color(0xFF121214),
    playFg        = Color(0xFFFFFFFF),
    selBg         = Color(0xFF121214),
    selFg         = Color(0xFFFFFFFF),
    greenSoftCard = Color(0xFFE6EDFE),
    greenSoftPill = Color(0xFFD4E0FD),
    activeRowBg   = Color(0xFFE8EEFD),
    dragRowBg     = Color(0xFFD7E2FC),
    danger        = Color(0xFFD22838),
    dangerBg      = Color(0xFFFDE8EB),
    barTrack      = Color(0xFFD2D6DC)
)

val LocalAurnsPalette = staticCompositionLocalOf { DarkAurnsPalette }
