package com.hellovoid.liquiddock.os4

import android.content.ComponentName
import android.content.Context
import android.content.SharedPreferences
import android.util.Log
import com.hellovoid.liquiddock.WidgetComponentStore
import com.hellovoid.liquiddock.WidgetComponentWhiteningPolicy
import java.io.ByteArrayOutputStream
import java.util.concurrent.TimeUnit

/** Scans and deploys RemoteViews component hiding & whitening rules for OS4 Launcher's Dart AppWidgetHost. */
object Os4RemoteWidgetCatalog {
    private const val TAG = "LiquidDock-OS4Remote"
    private const val PREFS = "os4_remote_widgets"
    private const val ID_MAP_KEY = "id_map_v1"
    const val OWNER_PREFIX = "os4rv:"

    private const val KIND_VIEW = 0
    private const val KIND_TEXT = 1
    private const val KIND_IMAGE = 2

    private const val FLAG_CLEAR_BG = 1
    private const val FLAG_HIDE_VIEW = 2
    private const val FLAG_WHITEN = 4

    data class ObservedView(
        val appWidgetId: Int,
        val viewId: Int,
        val hasBg: Boolean,
        val kind: Int = KIND_VIEW,
        val depth: Int = -1,
        val lpW: Double = 0.0,
        val lpH: Double = 0.0,
        val elev: Double = 0.0,
    )

    @JvmStatic
    fun scan(context: Context): Set<String> {
        val app = context.applicationContext
        val raw = runSu("""
            echo "===VIEWS==="
            nsenter -t "${'$'}(pidof -s com.miui.home || true)" -m -- cat /data/user_de/0/com.miui.home/files/liquiddock-remote-views.txt 2>/dev/null || true
            echo "===WIDGETS==="
            dumpsys appwidget 2>/dev/null | grep -E "id=|host=|provider=" || true
        """.trimIndent()) ?: return emptySet()

        val mergedViews = LinkedHashMap<Pair<Int, Int>, ObservedView>()
        val idToProvider = LinkedHashMap<Int, ComponentName>()
        var section = ""
        var curId = -1
        var curHostHome = false
        for (line in raw.lineSequence()) {
            when (line.trim()) {
                "===VIEWS===" -> { section = "views"; continue }
                "===WIDGETS===" -> { section = "widgets"; continue }
            }
            if (section == "views") {
                val p = line.split('\t')
                if (p.size >= 3) {
                    val wid = p[0].toIntOrNull() ?: continue
                    val vid = p[1].toIntOrNull() ?: continue
                    val hasBg = p[2] == "1"
                    val kind = p.getOrNull(3)?.trim()?.toIntOrNull() ?: KIND_VIEW
                    val depth = p.getOrNull(4)?.trim()?.toIntOrNull() ?: -1
                    val lpW = p.getOrNull(5)?.trim()?.toDoubleOrNull() ?: 0.0
                    val lpH = p.getOrNull(6)?.trim()?.toDoubleOrNull() ?: 0.0
                    val elev = p.getOrNull(7)?.trim()?.toDoubleOrNull() ?: 0.0
                    if (wid > 0 && vid != 0) {
                        val key = wid to vid
                        val prev = mergedViews[key]
                        mergedViews[key] = if (prev == null) {
                            ObservedView(wid, vid, hasBg, kind, depth, lpW, lpH, elev)
                        } else {
                            ObservedView(
                                wid,
                                vid,
                                prev.hasBg || hasBg,
                                maxOf(prev.kind, kind),
                                if (prev.depth >= 0) prev.depth else depth,
                                if (prev.lpW != 0.0) prev.lpW else lpW,
                                if (prev.lpH != 0.0) prev.lpH else lpH,
                                if (prev.elev != 0.0) prev.elev else elev,
                            )
                        }
                    }
                }
            } else if (section == "widgets") {
                val t = line.trim()
                val idMatch = Regex("""\[\d+\]\s+id=(\d+)""").find(t)
                if (idMatch != null) {
                    curId = idMatch.groupValues[1].toIntOrNull() ?: -1
                    curHostHome = false
                } else if (t.startsWith("host=")) {
                    curHostHome = t.contains("pkg:com.miui.home")
                } else if (t.startsWith("provider=") && curId > 0 && curHostHome) {
                    val cmp = Regex("""ComponentInfo\{([^}]+)\}""").find(t)?.groupValues?.get(1)
                    val cn = cmp?.let(ComponentName::unflattenFromString)
                    if (cn != null) idToProvider[curId] = cn
                }
            }
        }

        if (idToProvider.isNotEmpty()) {
            val encoded = idToProvider.entries.joinToString("\n") { "${it.key}\t${it.value.flattenToString()}" }
            app.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putString(ID_MAP_KEY, encoded).apply()
        }

        val pm = app.packageManager
        val resCache = HashMap<String, android.content.res.Resources?>()
        val appLabelCache = HashMap<String, String>()
        val providerLabelCache = HashMap<ComponentName, String>()
        val pkgProviderCount = idToProvider.values.groupBy { it.packageName }.mapValues { it.value.distinct().size }
        val catalog = LinkedHashSet<String>()
        val viewsByWidget = mergedViews.values.groupBy { it.appWidgetId }
        val refSizeByWidget = HashMap<Int, Pair<Double, Double>>()
        for ((wid, list) in viewsByWidget) {
            val root = list.minByOrNull { if (it.depth >= 0) it.depth else Int.MAX_VALUE }
            val maxW = list.mapNotNull { it.lpW.takeIf { w -> w > 0.0 } }.maxOrNull() ?: 0.0
            val maxH = list.mapNotNull { it.lpH.takeIf { h -> h > 0.0 } }.maxOrNull() ?: 0.0
            val refW = if (root != null && root.lpW > 0.0) root.lpW else maxW
            val refH = if (root != null && root.lpH > 0.0) root.lpH else maxH
            refSizeByWidget[wid] = refW to refH
        }
        val ordinalByWidget = HashMap<Int, Int>()
        for (v in mergedViews.values) {
            val cn = idToProvider[v.appWidgetId] ?: continue
            val pkg = cn.packageName
            val owner = "$OWNER_PREFIX${cn.flattenToShortString()}"
            val renderOrdinal = ordinalByWidget[v.appWidgetId] ?: 0
            ordinalByWidget[v.appWidgetId] = renderOrdinal + 1
            val (refW, refH) = refSizeByWidget[v.appWidgetId] ?: (0.0 to 0.0)
            val wFrac = when {
                v.lpW == -1.0 -> 1.0f
                v.lpW > 0.0 && refW > 0.0 -> (v.lpW / refW).toFloat().coerceIn(0f, 1f)
                v.lpW == 0.0 -> if (v.hasBg) 0.5f else 0.25f
                v.depth == 0 -> 1.0f
                v.lpW == -2.0 -> if (v.hasBg) 0.5f else 0.3f
                else -> Float.NaN
            }
            val hFrac = when {
                v.lpH == -1.0 -> 1.0f
                v.lpH > 0.0 && refH > 0.0 -> (v.lpH / refH).toFloat().coerceIn(0f, 1f)
                v.lpH == 0.0 -> if (v.hasBg) 0.45f else 0.25f
                v.depth == 0 -> 1.0f
                v.lpH == -2.0 -> if (v.hasBg) 0.45f else 0.3f
                else -> Float.NaN
            }
            val areaRatio = if (!wFrac.isNaN() && !hFrac.isNaN()) {
                (wFrac * hFrac).coerceIn(0.01f, 1.0f)
            } else {
                Float.NaN
            }
            val effectiveZ = v.elev.toFloat()
            val appLabel = appLabelCache.getOrPut(pkg) {
                runCatching {
                    val ai = pm.getApplicationInfo(pkg, 0)
                    pm.getApplicationLabel(ai).toString()
                }.getOrDefault(pkg)
            }
            val ownerLabel = providerLabelCache.getOrPut(cn) {
                val pLabel = runCatching {
                    pm.getReceiverInfo(cn, 0).loadLabel(pm).toString().trim()
                }.getOrDefault("")
                when {
                    pLabel.isNotEmpty() && pLabel != appLabel -> "$appLabel · $pLabel"
                    (pkgProviderCount[pkg] ?: 0) > 1 -> "$appLabel · ${cn.className.substringAfterLast('.')}"
                    else -> appLabel
                }
            }
            val res = resCache.getOrPut(pkg) {
                runCatching { pm.getResourcesForApplication(pkg) }.getOrNull()
            }
            val resName = if (v.viewId < 0) {
                val ord = (-v.viewId) % 1000
                when (v.kind) {
                    KIND_TEXT -> "text_$ord"
                    KIND_IMAGE -> "image_$ord"
                    else -> if (v.hasBg) "bg_$ord" else "view_$ord"
                }
            } else if (res != null) {
                runCatching { res.getResourceEntryName(v.viewId) }.getOrDefault("0x${Integer.toHexString(v.viewId)}")
            } else {
                "0x${Integer.toHexString(v.viewId)}"
            }
            val className = when (v.kind) {
                KIND_TEXT -> "FlutterTextView"
                KIND_IMAGE -> "FlutterImageView"
                else -> "FlutterView"
            }
            if (v.hasBg) {
                WidgetComponentStore.remoteDescriptor(
                    owner,
                    WidgetComponentStore.ACTION_CLEAR_BACKGROUND,
                    resName,
                    className,
                    v.viewId.toString(),
                    WidgetComponentStore.TYPE_BACKGROUND,
                    ownerLabel,
                )?.withDiscoveryMetadata(renderOrdinal, v.depth, areaRatio, effectiveZ)
                    ?.let { catalog += it.encodeCatalog() }
            }
            when (v.kind) {
                KIND_TEXT -> WidgetComponentStore.remoteDescriptor(
                    owner,
                    WidgetComponentStore.ACTION_HIDE_VIEW,
                    resName,
                    "FlutterTextView",
                    v.viewId.toString(),
                    WidgetComponentStore.TYPE_TEXT,
                    ownerLabel,
                )?.withDiscoveryMetadata(renderOrdinal, v.depth, areaRatio, effectiveZ)
                    ?.let { catalog += it.encodeCatalog() }
                KIND_IMAGE -> WidgetComponentStore.remoteDescriptor(
                    owner,
                    WidgetComponentStore.ACTION_CLEAR_IMAGE,
                    resName,
                    "FlutterImageView",
                    v.viewId.toString(),
                    WidgetComponentStore.TYPE_IMAGE,
                    ownerLabel,
                )?.withDiscoveryMetadata(renderOrdinal, v.depth, areaRatio, effectiveZ)
                    ?.let { catalog += it.encodeCatalog() }
                else -> if (!v.hasBg) {
                    WidgetComponentStore.remoteDescriptor(
                        owner,
                        WidgetComponentStore.ACTION_HIDE_VIEW,
                        resName,
                        "FlutterView",
                        v.viewId.toString(),
                        WidgetComponentStore.TYPE_OTHER,
                        ownerLabel,
                    )?.withDiscoveryMetadata(renderOrdinal, v.depth, areaRatio, effectiveZ)
                        ?.let { catalog += it.encodeCatalog() }
                }
            }
        }
        return catalog
    }

    @JvmStatic
    fun deployHiddenRules(context: Context, preferences: SharedPreferences): Boolean {
        val app = context.applicationContext
        val selected = try {
            (preferences.all[WidgetComponentStore.SELECTION_KEY] as? Set<*>)
                ?.filterIsInstance<String>()?.toSet().orEmpty()
        } catch (_: Throwable) { emptySet() }
        val whiteRaw = try {
            (preferences.all[WidgetComponentStore.WHITE_SELECTION_KEY] as? Set<*>)
                ?.filterIsInstance<String>()?.toSet().orEmpty()
        } catch (_: Throwable) { emptySet() }
        val white = WidgetComponentWhiteningPolicy.withoutHiddenNodes(whiteRaw, selected)

        val mapRaw = app.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(ID_MAP_KEY, "").orEmpty()
        val providerToIds = LinkedHashMap<String, MutableList<Int>>()
        val pkgToIds = LinkedHashMap<String, MutableList<Int>>()
        for (line in mapRaw.lineSequence()) {
            val p = line.split('\t')
            if (p.size != 2) continue
            val wid = p[0].toIntOrNull() ?: continue
            val cn = ComponentName.unflattenFromString(p[1]) ?: continue
            providerToIds.getOrPut(cn.flattenToShortString()) { ArrayList() } += wid
            pkgToIds.getOrPut(cn.packageName) { ArrayList() } += wid
        }

        val ruleFlags = LinkedHashMap<Pair<Int, Int>, Int>()
        fun addRule(encoded: String, flagProvider: (WidgetComponentStore.Descriptor) -> Int) {
            val d = WidgetComponentStore.parseSelector(encoded) ?: return
            if (!d.isRemoteViews || !d.owner.startsWith(OWNER_PREFIX)) return
            val ownerKey = d.owner.removePrefix(OWNER_PREFIX)
            val viewId = d.hierarchyPath.toIntOrNull() ?: return
            val flag = flagProvider(d)
            if (flag == 0) return
            val targetIds = if (ownerKey.contains('/')) {
                val normalized = ComponentName.unflattenFromString(ownerKey)?.flattenToShortString() ?: ownerKey
                providerToIds[normalized].orEmpty()
            } else {
                pkgToIds[ownerKey].orEmpty()
            }
            for (wid in targetIds) {
                val key = wid to viewId
                ruleFlags[key] = (ruleFlags[key] ?: 0) or flag
            }
        }

        for (encoded in selected) {
            addRule(encoded) { d ->
                when (d.action) {
                    WidgetComponentStore.ACTION_CLEAR_BACKGROUND -> FLAG_CLEAR_BG
                    WidgetComponentStore.ACTION_HIDE_VIEW,
                    WidgetComponentStore.ACTION_CLEAR_IMAGE -> FLAG_HIDE_VIEW
                    else -> FLAG_HIDE_VIEW
                }
            }
        }
        for (encoded in white) {
            addRule(encoded) { d ->
                if (d.action == WidgetComponentStore.ACTION_HIDE_VIEW ||
                    d.action == WidgetComponentStore.ACTION_CLEAR_IMAGE) {
                    FLAG_WHITEN
                } else 0
            }
        }

        val lines = ruleFlags.entries.map { (k, flags) -> "${k.first}\t${k.second}\t$flags" }
        val body = lines.joinToString("\n") + if (lines.isEmpty()) "" else "\n"
        val ok = writeLauncherFile(body)
        if (!ok) Log.w(TAG, "Failed to deploy OS4 RemoteViews rules")
        return ok
    }

    private fun writeLauncherFile(content: String): Boolean {
        val b64 = android.util.Base64.encodeToString(content.toByteArray(Charsets.UTF_8), android.util.Base64.NO_WRAP)
        val cmd = """
            set -eu
            P="${'$'}(pidof -s com.miui.home || true)"
            case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
            nsenter -t "${'$'}P" -m -- sh -eu -c '
              D=/data/user_de/0/com.miui.home/files
              [ -d "${'$'}D" ] || exit 21
              U="${'$'}(stat -c %u "${'$'}D")"; umask 077
              t="${'$'}(mktemp "${'$'}D/.liquiddock-rv.XXXXXX")"
              printf "%s" "$b64" | base64 -d > "${'$'}t"
              chown "${'$'}U:${'$'}U" "${'$'}t"; chmod 600 "${'$'}t"; restorecon -F "${'$'}t"
              mv -f "${'$'}t" "${'$'}D/liquiddock-remote-hidden.conf"
            '
        """.trimIndent()
        return runSu(cmd) != null
    }

    private fun runSu(command: String): String? = runCatching {
        val process = ProcessBuilder("su", "-c", command).start()
        val err = Thread { runCatching { process.errorStream.use { it.copyTo(ByteArrayOutputStream()) } } }.apply { start() }
        val out = process.inputStream.bufferedReader().readText()
        val ok = process.waitFor(20, TimeUnit.SECONDS) && process.exitValue() == 0
        err.join(500)
        if (ok) out else null
    }.getOrNull()
}
