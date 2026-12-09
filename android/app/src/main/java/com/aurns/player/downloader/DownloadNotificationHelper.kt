package com.aurns.player.downloader

import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.os.Build
import androidx.core.app.NotificationCompat
import com.aurns.player.MainActivity

object DownloadNotificationHelper {

    const val CHANNEL_ID = "aurns_download_channel"
    const val NOTIFICATION_ID = 4040

    const val ACTION_PAUSE = "com.aurns.player.ACTION_DOWNLOAD_PAUSE"
    const val ACTION_RESUME = "com.aurns.player.ACTION_DOWNLOAD_RESUME"
    const val ACTION_CANCEL = "com.aurns.player.ACTION_DOWNLOAD_CANCEL"

    fun ensureChannel(context: Context) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            val manager = context.getSystemService(Context.NOTIFICATION_SERVICE) as? NotificationManager
            if (manager?.getNotificationChannel(CHANNEL_ID) == null) {
                val channel = NotificationChannel(
                    CHANNEL_ID,
                    "İndirmeler",
                    NotificationManager.IMPORTANCE_LOW
                ).apply {
                    description = "Müzik indirme ilerlemesi ve kontrolleri"
                    setShowBadge(false)
                }
                manager?.createNotificationChannel(channel)
            }
        }
    }

    fun showDownloadNotification(
        context: Context,
        title: String,
        percent: Int,
        isPaused: Boolean
    ) {
        try {
            ensureChannel(context)
            val manager = context.getSystemService(Context.NOTIFICATION_SERVICE) as? NotificationManager ?: return

            val openIntent = PendingIntent.getActivity(
                context,
                0,
                Intent(context, MainActivity::class.java),
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            )

            val pauseResumeIntent = PendingIntent.getBroadcast(
                context,
                1,
                Intent(if (isPaused) ACTION_RESUME else ACTION_PAUSE).setPackage(context.packageName),
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            )

            val cancelIntent = PendingIntent.getBroadcast(
                context,
                2,
                Intent(ACTION_CANCEL).setPackage(context.packageName),
                PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
            )

            val builder = NotificationCompat.Builder(context, CHANNEL_ID)
                .setSmallIcon(android.R.drawable.stat_sys_download)
                .setContentTitle(if (isPaused) "⏸ İndirme Duraklatıldı: $title" else "⬇ İndiriliyor: $title")
                .setContentText(if (isPaused) "Devam etmek için dokunun (%$percent)" else "%$percent tamamlandı")
                .setProgress(100, percent.coerceIn(0, 100), false)
                .setOngoing(!isPaused)
                .setContentIntent(openIntent)
                .addAction(
                    if (isPaused) android.R.drawable.ic_media_play else android.R.drawable.ic_media_pause,
                    if (isPaused) "Devam Et" else "Duraklat",
                    pauseResumeIntent
                )
                .addAction(
                    android.R.drawable.ic_menu_close_clear_cancel,
                    "İptal",
                    cancelIntent
                )

            manager.notify(NOTIFICATION_ID, builder.build())
        } catch (_: SecurityException) {
            // POST_NOTIFICATIONS izni verilmediğinde güvenli sessiz fallback
        } catch (_: Exception) {}
    }

    fun dismissNotification(context: Context) {
        try {
            val manager = context.getSystemService(Context.NOTIFICATION_SERVICE) as? NotificationManager
            manager?.cancel(NOTIFICATION_ID)
        } catch (_: Exception) {}
    }
}
