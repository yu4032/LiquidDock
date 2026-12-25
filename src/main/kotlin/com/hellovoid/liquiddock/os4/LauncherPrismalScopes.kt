package com.hellovoid.liquiddock.os4

import com.hellovoid.liquiddock.GlassEdgeEffects
import com.hellovoid.liquiddock.ScopedGlassOptics

/** Native scope names and their persisted edge-decoration namespaces are not always identical. */
internal object LauncherPrismalScopes {
    val edgeScopes = mapOf(
        ScopedGlassOptics.DOCK to GlassEdgeEffects.DOCK,
        ScopedGlassOptics.ICON to GlassEdgeEffects.ICON,
        ScopedGlassOptics.WIDGET to GlassEdgeEffects.WIDGET,
        ScopedGlassOptics.LARGE_FOLDER to GlassEdgeEffects.FOLDER,
        ScopedGlassOptics.POPUP to GlassEdgeEffects.POPUP,
    )

    /** Remove both representations when restoring inheritance, including legacy integer values. */
    fun edgeOverrideKeys(nativeScope: String): List<String> {
        val edgeScope = edgeScopes[nativeScope] ?: return emptyList()
        return GlassEdgeEffects.KEYS.flatMap { config ->
            val key = GlassEdgeEffects.key(edgeScope, config)
            listOf(key, "${key}_tenths")
        }
    }
}
