package com.aurns.player.downloader

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import com.aurns.player.MainActivity

class DownloadActionReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        val action = intent.action ?: return
        if (action !in setOf(
                DownloadNotificationHelper.ACTION_PAUSE,
                DownloadNotificationHelper.ACTION_RESUME,
                DownloadNotificationHelper.ACTION_CANCEL
            )
        ) return

        val activityIntent = Intent(context, MainActivity::class.java).apply {
            this.action = action
            addFlags(Intent.FLAG_ACTIVITY_NEW_TASK or Intent.FLAG_ACTIVITY_CLEAR_TOP or Intent.FLAG_ACTIVITY_SINGLE_TOP)
        }
        context.startActivity(activityIntent)
    }
}
