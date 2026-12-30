package com.hellovoid.liquiddock

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import com.hellovoid.liquiddock.os4.Os4ConfigSync
import com.hellovoid.liquiddock.os4.Os4LayoutSnapshotJobService
import com.hellovoid.liquiddock.os4.Os4LayoutSnapshotStore
import com.hellovoid.liquiddock.os4.Os4RootConfWriter
import java.util.concurrent.Executors

class LauncherPackageReceiver : BroadcastReceiver() {
    override fun onReceive(context: Context?, intent: Intent?) {
        if (context == null || intent == null) return
        val action = intent.action
        val pkg = intent.data?.schemeSpecificPart
        val isLockedBoot = action == Intent.ACTION_LOCKED_BOOT_COMPLETED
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
                || action == Intent.ACTION_BOOT_COMPLETED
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
                } finally {
                    pending.finish()
                }
            }
        }
    }

    private companion object {
        val executor = Executors.newSingleThreadExecutor { r ->
            Thread(r, "ld-pkg-sync").apply { isDaemon = true }
        }
    }
}
