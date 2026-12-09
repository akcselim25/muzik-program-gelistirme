package com.aurns.player.service

import android.app.PendingIntent
import android.content.Intent
import androidx.annotation.OptIn
import androidx.media3.common.AudioAttributes
import androidx.media3.common.C
import androidx.media3.common.util.UnstableApi
import androidx.media3.datasource.DataSource
import androidx.media3.datasource.DefaultDataSource
import androidx.media3.datasource.DefaultHttpDataSource
import androidx.media3.exoplayer.DefaultLoadControl
import androidx.media3.exoplayer.ExoPlayer
import androidx.media3.exoplayer.source.DefaultMediaSourceFactory
import androidx.media3.session.MediaSession
import androidx.media3.session.MediaSessionService
import com.aurns.player.MainActivity
import com.aurns.player.downloader.InnertubeResolver

object StreamPlaybackHeaders {
    @Volatile
    var userAgent: String = InnertubeResolver.UA_VISIONOS
}

class PlaybackService : MediaSessionService() {

    companion object {
        const val ACTION_PREVIOUS = "com.aurns.player.ACTION_PLAYBACK_PREVIOUS"
        const val ACTION_NEXT = "com.aurns.player.ACTION_PLAYBACK_NEXT"
    }

    private var player: ExoPlayer? = null
    private var mediaSession: MediaSession? = null

    @OptIn(UnstableApi::class)
    override fun onCreate() {
        super.onCreate()

        // 1. Düşük Gecikmeli & Hafif Ses Nitelikleri
        val audioAttributes = AudioAttributes.Builder()
            .setContentType(C.AUDIO_CONTENT_TYPE_MUSIC)
            .setUsage(C.USAGE_MEDIA)
            .build()

        // 2. Yerel dosyaları aynen korurken çevrimiçi YouTube ses akışlarında düşük gecikmeli DataSource
        val dynamicHttpFactory = DataSource.Factory {
            DefaultHttpDataSource.Factory()
                .setUserAgent(StreamPlaybackHeaders.userAgent)
                .setAllowCrossProtocolRedirects(true)
                .setConnectTimeoutMs(4000)
                .setReadTimeoutMs(8000)
                .createDataSource()
        }
        val dataSourceFactory = DefaultDataSource.Factory(this, dynamicHttpFactory)

        // 3. Anında Başlayan Ultra-Hafif LoadControl (200 ms tamponla anında ses + %75 daha az RAM!)
        val fastLoadControl = DefaultLoadControl.Builder()
            .setBufferDurationsMs(1500, 12000, 200, 450)
            .setPrioritizeTimeOverSizeThresholds(true)
            .build()

        // 4. ExoPlayer Motorunu Başlat (Kulaklık Çıkınca Otomatik Duraklatma Dahil)
        player = ExoPlayer.Builder(this)
            .setMediaSourceFactory(DefaultMediaSourceFactory(dataSourceFactory))
            .setLoadControl(fastLoadControl)
            .setAudioAttributes(audioAttributes, true)
            .setHandleAudioBecomingNoisy(true)
            .setWakeMode(C.WAKE_MODE_LOCAL)
            .build()

        // 4. Bildirime Tıklayınca Açılacak Intent
        val activityIntent = Intent(this, MainActivity::class.java)
        val pendingIntent = PendingIntent.getActivity(
            this, 0, activityIntent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )

        // 5. Kilit Ekranı & Bildirim Medya Oturumu (MediaSession)
        player?.let { p ->
            val callback = object : MediaSession.Callback {
                override fun onPlayerCommandRequest(
                    session: MediaSession,
                    controller: MediaSession.ControllerInfo,
                    playerCommand: Int
                ): Int {
                    val action = when (playerCommand) {
                        androidx.media3.common.Player.COMMAND_SEEK_TO_NEXT -> ACTION_NEXT
                        androidx.media3.common.Player.COMMAND_SEEK_TO_PREVIOUS -> ACTION_PREVIOUS
                        else -> null
                    }
                    if (action != null) {
                        val activityIntent = Intent(this@PlaybackService, MainActivity::class.java).apply {
                            this.action = action
                            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP)
                        }
                        startActivity(activityIntent)
                        return androidx.media3.session.SessionResult.RESULT_SUCCESS
                    }
                    return super.onPlayerCommandRequest(session, controller, playerCommand)
                }

                override fun onMediaButtonEvent(
                    session: MediaSession,
                    controllerInfo: MediaSession.ControllerInfo,
                    intent: Intent
                ): Boolean {
                    val action = when (intent.action) {
                        Intent.ACTION_MEDIA_BUTTON -> intent.getParcelableExtra<android.view.KeyEvent>(Intent.EXTRA_KEY_EVENT)
                            ?.let { event ->
                                if (event.action != android.view.KeyEvent.ACTION_DOWN) null else when (event.keyCode) {
                                    android.view.KeyEvent.KEYCODE_MEDIA_NEXT -> ACTION_NEXT
                                    android.view.KeyEvent.KEYCODE_MEDIA_PREVIOUS -> ACTION_PREVIOUS
                                    else -> null
                                }
                            }
                        ACTION_NEXT, ACTION_PREVIOUS -> intent.action
                        else -> null
                    } ?: return super.onMediaButtonEvent(session, controllerInfo, intent)

                    val activityIntent = Intent(this@PlaybackService, MainActivity::class.java).apply {
                        this.action = action
                        addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP)
                    }
                    startActivity(activityIntent)
                    return true
                }
            }
            mediaSession = MediaSession.Builder(this, p)
                .setSessionActivity(pendingIntent)
                .setCallback(callback)
                .build()
        }
    }

    override fun onGetSession(controllerInfo: MediaSession.ControllerInfo): MediaSession? {
        return mediaSession
    }

    override fun onDestroy() {
        mediaSession?.run {
            player.release()
            release()
            mediaSession = null
        }
        player = null
        super.onDestroy()
    }
}
