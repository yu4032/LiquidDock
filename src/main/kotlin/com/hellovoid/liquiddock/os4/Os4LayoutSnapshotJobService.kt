package com.hellovoid.liquiddock.os4

import android.app.job.JobInfo
import android.app.job.JobParameters
import android.app.job.JobScheduler
import android.app.job.JobService
import android.content.ComponentName
import android.content.Context
import android.util.Log
import androidx.preference.PreferenceManager
import java.util.concurrent.Executors

/**
 * Persisted periodic JobScheduler job that captures OS4 desktop layout snapshots when enabled.
 */
class Os4LayoutSnapshotJobService : JobService() {
    override fun onStartJob(params: JobParameters?): Boolean {
        val appContext = applicationContext
        executor.execute {
            try {
                Os4LayoutSnapshotStore.captureSnapshot(
                    appContext,
                    Os4LayoutSnapshotStore.REASON_AUTO,
                    skipIfUnchanged = true,
                )
            } finally {
                if (params != null) {
                    jobFinished(params, false)
                }
            }
        }
        return true
    }

    override fun onStopJob(params: JobParameters?): Boolean = false

    companion object {
        private const val TAG = "LiquidDock-LayoutJob"
        const val JOB_ID = 0x4C44534E

        private val executor = Executors.newSingleThreadExecutor { r ->
            Thread(r, "ld-layout-snapshot").apply { isDaemon = true }
        }

        @JvmStatic
        fun syncSchedule(context: Context) {
            val appContext = context.applicationContext ?: context
            if (!Os4LayoutSnapshotStore.isUserUnlocked(appContext)) return
            val scheduler = appContext.getSystemService(JobScheduler::class.java) ?: return
            val prefs = Os4LayoutSnapshotStore.snapshotPrefs(appContext)
            if (!Os4LayoutSnapshotStore.isAutoEnabled(prefs)) {
                scheduler.cancel(JOB_ID)
                return
            }
            val hours = Os4LayoutSnapshotStore.intervalHours(prefs)
            val periodMs = hours.toLong() * 3_600_000L
            val existing = scheduler.getPendingJob(JOB_ID)
            if (existing != null && existing.intervalMillis == periodMs) {
                return
            }
            val info = JobInfo.Builder(
                JOB_ID,
                ComponentName(appContext, Os4LayoutSnapshotJobService::class.java),
            )
                .setPeriodic(periodMs)
                .setPersisted(true)
                .build()
            val result = scheduler.schedule(info)
            Log.i(TAG, "Scheduled layout snapshot job every ${hours}h (result=$result)")
        }
    }
}
