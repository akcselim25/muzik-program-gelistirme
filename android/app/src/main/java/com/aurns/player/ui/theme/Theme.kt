package com.aurns.player.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.runtime.CompositionLocalProvider
import androidx.compose.ui.graphics.Color

private val DarkColorScheme = darkColorScheme(
    primary = MidnightBlue,
    secondary = MidnightBlueHover,
    tertiary = MidnightBlue,
    background = Color(0xFF000000),
    surface = Color(0xFF121212),
    onPrimary = Color.White,
    onSecondary = Color.White,
    onBackground = Color(0xFFFFFFFF),
    onSurface = Color(0xFFFFFFFF)
)

private val LightColorScheme = lightColorScheme(
    primary = MidnightBlue,
    secondary = MidnightBlueHover,
    tertiary = MidnightBlue,
    background = Color(0xFFEFF1F4),
    surface = Color(0xFFFFFFFF),
    onPrimary = Color.White,
    onSecondary = Color.White,
    onBackground = Color(0xFF111114),
    onSurface = Color(0xFF111114)
)

@Composable
fun AurnsTheme(
    lightTheme: Boolean = false,
    content: @Composable () -> Unit
) {
    val palette = if (lightTheme) LightAurnsPalette else DarkAurnsPalette
    val scheme = if (lightTheme) LightColorScheme else DarkColorScheme
    CompositionLocalProvider(LocalAurnsPalette provides palette) {
        MaterialTheme(
            colorScheme = scheme,
            content = content
        )
    }
}
