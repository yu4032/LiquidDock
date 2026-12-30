package com.hellovoid.liquiddock

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.util.Log
import androidx.preference.PreferenceManager
import com.hellovoid.liquiddock.config.ConfigSchema
import com.hellovoid.liquiddock.os4.Os4ConfigSync
import com.hellovoid.liquiddock.os4.Os4LayoutSnapshotJobService
import com.hellovoid.liquiddock.os4.Os4LayoutSnapshotStore
import com.hellovoid.liquiddock.os4.Os4RootConfWriter
import java.util.concurrent.Executors
import java.util.concurrent.atomic.AtomicBoolean

class LauncherPackageReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context?, intent: Intent?) {
        if (context == null || intent == null) return
        val action = intent.action
        val pkg = intent.data?.schemeSpecificPart
        val isLockedBoot = action == Intent.ACTION_LOCKED_BOOT_COMPLETED
        val isBootCompleted = action == Intent.ACTION_BOOT_COMPLETED
        val isUserUnlocked = action == Intent.ACTION_USER_UNLOCKED
        val isModuleReplaced = action == Intent.ACTION_MY_PACKAGE_REPLACED
        val isLauncherReplaced = action == Intent.ACTION_PACKAGE_REPLACED && pkg == "com.miui.home"
        if (isLockedBoot) {
            val pending = goAsync()
            executor.execute {
                try {
                    Os4RootConfWriter.ensureLauncherMemlock()
                } finally {
                    pending.finish()
                }
            }
            return
        }
        val shouldSync = pkg == "com.miui.home"
                || isBootCompleted
                || isUserUnlocked
                || isModuleReplaced
        if (shouldSync) {
            val appContext = context.applicationContext
            (appContext as? LiquidDockApp)?.ensureUnlockedInit()
            val pending = goAsync()
            executor.execute {
                try {
                    if (isModuleReplaced || isLauncherReplaced) {
                        Os4LayoutSnapshotStore.capturePreUpdateIfNeeded(
                            appContext,
                            forceCheckVersion = false,
                        )
                    } else {
                        Os4LayoutSnapshotStore.captureIfOverdue(appContext)
                    }
                    Os4LayoutSnapshotJobService.syncSchedule(appContext)
                    Os4RootConfWriter.ensureLauncherMemlock()
                    Os4ConfigSync.syncIfLauncherChangedBlocking(appContext)
                    if (isBootCompleted || isUserUnlocked) {
                        recoverGridAfterBootIfNeeded(appContext)
                    }
                } finally {
                    pending.finish()
                }
            }
        }
    }

    private fun recoverGridAfterBootIfNeeded(appContext: Context) {
        if (!bootRecoveryAttempted.compareAndSet(false, true)) return
        val prefs = PreferenceManager.getDefaultSharedPreferences(appContext)
        val enabled = prefs.getBoolean(ConfigSchema.Core.ENABLED.name(), ConfigSchema.Core.ENABLED.uiDefault())
        val gridOn = prefs.getBoolean(ConfigSchema.Grid.ENABLED.name(), ConfigSchema.Grid.ENABLED.uiDefault())
        if (!enabled || !gridOn) return
        val status = Os4HookHealth.readStatus()
        if (status.isEmpty() || status["grid"] == true) return
        Log.i(TAG, "Post-boot grid hook inactive (grid=${status["grid"]}, boot_grid=${status["boot_grid"]}); republishing and restarting launcher once")
        if (Os4ConfigSync.prepareForManualLauncherRestart(appContext, requireNative = true)) {
            Os4RootConfWriter.restartLauncherForBootRecovery()
        }
    }

    private companion object {
        const val TAG = "LiquidDock-BootSync"
        val bootRecoveryAttempted = AtomicBoolean(false)
        val executor = Executors.newSingleThreadExecutor { r ->
            Thread(r, "ld-pkg-sync").apply { isDaemon = true }
        }
    }
}
