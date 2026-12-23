package com.hellovoid.liquiddock.os4

import android.content.Context
import android.content.SharedPreferences
import android.util.Log
import androidx.preference.PreferenceManager
import com.hellovoid.liquiddock.WidgetComponentStore
import com.hellovoid.liquiddock.WidgetComponentWhiteningPolicy
import com.hellovoid.liquiddock.config.ConfigSchema
import java.io.BufferedOutputStream
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.InputStream
import java.security.MessageDigest
import java.util.concurrent.TimeUnit

/** Owns the OS4-only MAML catalog and immutable Launcher-side shadow archives. */
object Os4WidgetMaterials {
    private const val TAG = "LiquidDock-OS4Widget"
    private const val PREFS = "os4_widget_materials"
    private const val SOURCES = "sources_v1"
    private const val PUBLISH_KEY = "publish_key"
    private const val LAST_GLASS_RELOAD_REQUESTED = "last_widget_glass_reload_requested"
    private const val CACHE_PREFIX = "shadow_"
    private const val TRANSFORM_VERSION = "maml-glass-clock-config-v17-bg-corner-clear"
    private const val CE_PREFIX = "/data/user/0/com.miui.home/files/maml/res/"
    private const val DE_PREFIX = "/data/user_de/0/com.miui.home/files/maml/res/"
    private const val SHADOW_DIR = "/data/user_de/0/com.miui.home/files/liquiddock-widget-shadows"
    private const val MAX_PATH = 511
    private const val MAX_WIDGETS = 64

    private data class Source(val path: String, val sha: String, val product: String, val basename: String, val file: File, val label: String = "")
    private data class Published(val source: Source, val shadowSha: String, val shadow: File)

    /** Manual discovery only. The inventory is populated by the Launcher after native widget load. */
    @JvmStatic
    @Synchronized
    fun scan(context: Context): Result<Int> = runCatching {
        val app = context.applicationContext
        val cache = File(app.filesDir, "os4-widget-sources").apply { mkdirs() }
        val entries = readInventory(cache)
        require(entries.sumOf { it.size } <= 256L * 1024 * 1024) { "Loaded MAML sources exceed the scan budget" }
        val sources = ArrayList<Source>()
        for (entry in entries) {
            val path = entry.path
            val size = entry.size
            val sha = entry.sha
            val product = Os4MamlArchive.productIdFromPath(path)
                ?: error("Could not determine MAML product id from source path")
            val base = path.substringAfterLast('/').removeSuffix(".zip")
            val local = File(cache, "$sha.zip")
            require(local.isFile && local.length() == size && sha256(local) == sha) { "Launcher MAML source changed during scan" }
            val sizeTag = base.removePrefix("widget_").replace('x', '×')
            val label = if (entry.title.isNotBlank()) "${entry.title} ($sizeTag)" else ""
            val source = Source(path, sha, product, base, local, label)
            sources += source
        }
        val prefs = app.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        val existingSources = prefs.getString(SOURCES, "").orEmpty()
        if (sources.isEmpty() && existingSources.isNotBlank()) {
            Log.w(TAG, "MAML inventory empty during scan; preserving cached sources and overrides")
            val remoteCatalog = Os4RemoteWidgetCatalog.scan(app)
            if (remoteCatalog.isNotEmpty()) {
                val catPrefs = app.getSharedPreferences(WidgetComponentStore.CATALOG_PREFS, Context.MODE_PRIVATE)
                val merged = catPrefs.getStringSet(WidgetComponentStore.CATALOG_KEY, emptySet()).orEmpty()
                    .filterNot { row ->
                        WidgetComponentStore.parseCatalog(row)?.owner?.startsWith(Os4RemoteWidgetCatalog.OWNER_PREFIX) == true
                    }.toMutableSet()
                merged.addAll(remoteCatalog)
                catPrefs.edit().putStringSet(WidgetComponentStore.CATALOG_KEY, merged).apply()
            }
            val ok = publish(app, PreferenceManager.getDefaultSharedPreferences(app), force = true)
            if (!ok) error("Could not publish cached MAML component overrides")
            return@runCatching app.getSharedPreferences(WidgetComponentStore.CATALOG_PREFS, Context.MODE_PRIVATE)
                .getStringSet(WidgetComponentStore.CATALOG_KEY, emptySet()).orEmpty().size
        }
        val catalog = LinkedHashSet<String>()
        for (source in sources) {
            val owner = owner(source)
            Os4MamlArchive.inspect(Os4MamlArchive.FileLike(source.file), owner).nodes
                .forEach { catalog += it.catalog(owner, source.label) }
        }
        catalog += Os4RemoteWidgetCatalog.scan(app)
        saveCatalog(app, catalog)
        prefs.edit().putString(SOURCES, encodeSources(sources)).remove(PUBLISH_KEY).apply()
        val ok = publish(app, PreferenceManager.getDefaultSharedPreferences(app), force = true)
        if (!ok) error("Could not publish MAML component overrides")
        catalog.size
    }.onFailure { error ->
        Log.e(TAG, "MAML scan failed; preserving existing mapping", error)
    }

    /* MAML instances retain their parsed render tree after a mapping change.
     * Track a successful restart request separately from file publication, so
     * a failed config publish does not suppress the next reload attempt. */
    internal fun lastReloadRequestedGlass(context: Context): Boolean =
        context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
            .getBoolean(LAST_GLASS_RELOAD_REQUESTED, false)

    internal fun recordReloadRequested(context: Context, glass: Boolean) {
        context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit()
            .putBoolean(LAST_GLASS_RELOAD_REQUESTED, glass).apply()
    }

    internal fun isGlassRequested(preferences: SharedPreferences): Boolean =
        preferences.getBoolean(ConfigSchema.Core.ENABLED.name(), ConfigSchema.Core.ENABLED.uiDefault()) &&
            (preferences.getBoolean(ConfigSchema.Glass.ENABLED.name(), ConfigSchema.Glass.ENABLED.uiDefault()) ||
                preferences.getBoolean(ConfigSchema.Glass.SOFT_GLASS_ENABLED.name(), ConfigSchema.Glass.SOFT_GLASS_ENABLED.uiDefault())) &&
            preferences.getBoolean(ConfigSchema.Glass.WIDGET_GLASS.name(), ConfigSchema.Glass.WIDGET_GLASS.uiDefault())

    private fun rememberPublication(state: SharedPreferences, fingerprint: String) {
        state.edit().putString(PUBLISH_KEY, fingerprint).apply()
    }

    /** Rebuilds the active mapping from cached scan results and current exact M2 selections. */
    @JvmStatic
    @JvmOverloads
    @Synchronized
    fun publish(context: Context, preferences: SharedPreferences, force: Boolean = false): Boolean {
        val app = context.applicationContext
        if (!Os4RemoteWidgetCatalog.deployHiddenRules(app, preferences)) return false
        val state = app.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
        val selected = try {
            (preferences.all[WidgetComponentStore.SELECTION_KEY] as? Set<*>)
                ?.filterIsInstance<String>()?.toSet().orEmpty()
        } catch (_: Throwable) { emptySet() }
        val white = WidgetComponentWhiteningPolicy.withoutHiddenNodes(
            preferences.getStringSet(WidgetComponentStore.WHITE_SELECTION_KEY, emptySet()).orEmpty(), selected,
        )
        val active = preferences.getBoolean(ConfigSchema.Core.ENABLED.name(), ConfigSchema.Core.ENABLED.uiDefault())
        val glass = isGlassRequested(preferences)
        val sourceState = state.getString(SOURCES, "").orEmpty()
        val fingerprint = sha256(("permissions-v2\ntransform=" + TRANSFORM_VERSION + "\n" + sourceState + "\nselected=" + selected.sorted().joinToString("\n") +
            "\nwhite=" + white.sorted().joinToString("\n") + "\nglass=$glass\nactive=$active").toByteArray())
        if (!force && state.getString(PUBLISH_KEY, null) == fingerprint) return true
        val catalog = app.getSharedPreferences(WidgetComponentStore.CATALOG_PREFS, Context.MODE_PRIVATE)
            .getStringSet(WidgetComponentStore.CATALOG_KEY, emptySet()).orEmpty()
        val sourceList = try { decodeSources(sourceState, app.filesDir) }
            catch (error: Throwable) {
                Log.e(TAG, "Invalid cached MAML source list", error)
                clearMapping() // retire stale overrides, but this is not a published inventory
                return false
            }
        val knownSelectors = catalog.mapNotNull(WidgetComponentStore::parseCatalog)
            .filter { it.isExactMamlRender() }.associateBy { it.selectorKey() }
        val selectedPaths = LinkedHashMap<String, MutableSet<String>>()
        for (encoded in selected) {
            val descriptor = WidgetComponentStore.parseSelector(encoded) ?: continue
            if (!descriptor.isExactMamlRender() || !descriptor.owner.startsWith("os4:")) continue
            val known = knownSelectors[descriptor.selectorKey()] ?: continue
            if (!Os4MamlHidePolicy.shouldApply(known, glass)) continue
            val match = sourceList.firstOrNull { owner(it) == known.owner } ?: continue
            selectedPaths.getOrPut(match.sha) { linkedSetOf() } += known.hierarchyPath
        }
        /* Only background suppression belongs to widget glass. Other
         * explicitly hidden MAML nodes remain active across glass toggles. */
        val whitePaths = LinkedHashMap<String, MutableSet<String>>()
        for (encoded in white) {
            val known = knownSelectors[encoded] ?: continue
            if (!known.owner.startsWith("os4:") || !WidgetComponentWhiteningPolicy.supports(known)) continue
            val match = sourceList.firstOrNull { owner(it) == known.owner } ?: continue
            whitePaths.getOrPut(match.sha) { linkedSetOf() } += known.hierarchyPath
        }
        val rulesExist = selectedPaths.isNotEmpty() || whitePaths.isNotEmpty() || glass
        val cache = File(app.filesDir, "os4-widget-shadows")
        if (!active || !rulesExist) {
            val cleared = clearMapping()
            if (cleared) {
                rememberPublication(state, fingerprint)
                pruneShadowCache(cache, state, emptySet())
            }
            return cleared
        }
        return try {
            cache.mkdirs()
            val published = ArrayList<Published>()
            val activeKeys = HashSet<String>()
            for (source in sourceList) {
                val paths = selectedPaths[source.sha].orEmpty()
                val whites = whitePaths[source.sha].orEmpty()
                if (paths.isEmpty() && whites.isEmpty() && !glass) continue
                val key = sha256((TRANSFORM_VERSION + "\n" + source.sha + "\n" + paths.sorted().joinToString("\n") +
                    "\nwhite=" + whites.sorted().joinToString("\n") + "\nglass=$glass").toByteArray())
                activeKeys += key
                val shadow = File(cache, "$key.zip")
                val outputSha = state.getString(CACHE_PREFIX + key, null)
                val outSha = if (!shadow.exists() || outputSha == null || sha256(shadow) != outputSha) {
                    val changed = Os4MamlArchive.rewrite(
                        Os4MamlArchive.FileLike(source.file), Os4MamlArchive.FileLike(shadow), paths, glass, whites,
                    )
                    if (!changed) {
                        shadow.delete()
                        continue
                    }
                    sha256(shadow).also { state.edit().putString(CACHE_PREFIX + key, it).apply() }
                } else {
                    outputSha
                }
                published += Published(source, outSha, shadow)
            }
            pruneShadowCache(cache, state, activeKeys)
            if (published.isEmpty()) {
                if (sourceList.isEmpty()) {
                    // The native inventory is first created when an injected Launcher
                    // loads a MAML widget. Waiting for it before the first restart can
                    // deadlock every native feature. Only permit a verified empty state;
                    // never replace a previous mapping or cache this deferred result.
                    return verifyEmptyMamlState()
                }
                val cleared = clearMapping()
                if (cleared) rememberPublication(state, fingerprint)
                cleared
            } else {
                val result = deploy(published)
                if (result) rememberPublication(state, fingerprint)
                result
            }
        } catch (error: Throwable) {
            Log.e(TAG, "MAML override generation failed; preserving existing mapping", error)
            false
        }
    }

    private fun saveCatalog(context: Context, os4Rows: Set<String>) {
        val prefs = context.getSharedPreferences(WidgetComponentStore.CATALOG_PREFS, Context.MODE_PRIVATE)
        val kept = prefs.getStringSet(WidgetComponentStore.CATALOG_KEY, emptySet()).orEmpty()
            .filterNot { row ->
                val o = WidgetComponentStore.parseCatalog(row)?.owner ?: ""
                o.startsWith("os4:") || o.startsWith(Os4RemoteWidgetCatalog.OWNER_PREFIX)
            }
            .toMutableSet()
        kept.addAll(os4Rows)
        prefs.edit().putStringSet(WidgetComponentStore.CATALOG_KEY, kept).apply()
    }

    private fun owner(source: Source) = "os4:${source.product}:${source.basename}"

    private data class InventoryEntry(val path: String, val size: Long, val sha: String, val title: String)

    private fun readInventory(cache: File): List<InventoryEntry> {
        val command = """
            set -eu
            P="${'$'}(pidof -s com.miui.home || true)"
            case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
            nsenter -t "${'$'}P" -m -- sh -eu -c '
              D=/data/user_de/0/com.miui.home/files
              [ -d "${'$'}D" ] && [ -r "${'$'}D" ] && [ -x "${'$'}D" ] || exit 21
              ls -A "${'$'}D" >/dev/null || exit 21
              f="${'$'}D/liquiddock-widget-sources.txt"
              if [ ! -e "${'$'}f" ] && [ ! -L "${'$'}f" ]; then
                printf "WIDGETS1\nDONE\n"
                exit 0
              fi
              [ -f "${'$'}f" ] && [ ! -L "${'$'}f" ] || exit 21
              printf "WIDGETS1\n"
              n=0
              while IFS= read -r p || [ -n "${'$'}p" ]; do
                [ -n "${'$'}p" ] || continue
                n=${'$'}((n+1)); [ "${'$'}n" -le 64 ] || exit 22
                case "${'$'}p" in /data/user/0/com.miui.home/files/maml/res/*|/data/user_de/0/com.miui.home/files/maml/res/*) ;; *) exit 23 ;; esac
                case "${'$'}p" in *widget_[1-9]x[1-9]) ;; *) exit 23 ;; esac
                case "${'$'}p" in *..*|*//*|*[!a-zA-Z0-9_./-]*) exit 23 ;; esac
                [ "${'$'}{#p}" -le 511 ] && [ -f "${'$'}p" ] && [ ! -L "${'$'}p" ] || exit 24
                size="${'$'}(stat -c %s "${'$'}p")"
                [ "${'$'}size" -le 134217728 ] || exit 25
                hash="${'$'}(sha256sum "${'$'}p" | cut -d " " -f 1)"
                printf "FILE\t%s\t%s\t%s\n" "${'$'}p" "${'$'}size" "${'$'}hash"
                cat "${'$'}p"
                printf "\n"
                desc="${'$'}{p%/*}/description.xml"
                if [ -f "${'$'}desc" ] && [ ! -L "${'$'}desc" ]; then
                  dsize="${'$'}(stat -c %s "${'$'}desc")"
                  if [ "${'$'}dsize" -gt 0 ] && [ "${'$'}dsize" -le 1048576 ]; then
                    printf "DESC\t%s\n" "${'$'}dsize"
                    cat "${'$'}desc"
                    printf "\n"
                  else
                    printf "DESC\t0\n"
                  fi
                else
                  printf "DESC\t0\n"
                fi
              done < "${'$'}f"
              printf "DONE\n"
            '
        """.trimIndent()
        val process = ProcessBuilder("su", "-c", command).start()
        val stdout = process.inputStream.buffered()
        val stderrThread = Thread { runCatching { process.errorStream.use { it.copyTo(ByteArrayOutputStream()) } } }.apply { start() }
        try {
            val watchdog = Thread({
                if (!process.waitFor(60, TimeUnit.SECONDS)) process.destroyForcibly()
            }, "os4-widget-inventory-timeout").apply { isDaemon = true; start() }
            val first = readLineBounded(stdout, 64)
            require(first == "WIDGETS1") { "Invalid Launcher MAML inventory" }
            val rows = ArrayList<InventoryEntry>()
            var totalBytes = 0L
            while (true) {
                val line = readLineBounded(stdout, 1024)
                if (line == "DONE") break
                val fields = line.split('\t')
                require(fields.size == 4 && fields[0] == "FILE") { "Invalid MAML inventory row" }
                val path = fields[1]
                validateSourcePath(path)
                val size = fields[2].toLong().also { require(it in 1..Os4MamlArchive.MAX_ARCHIVE_BYTES) }
                totalBytes += size
                require(totalBytes <= 256L * 1024 * 1024) { "Loaded MAML sources exceed the scan budget" }
                require(fields[3].matches(Regex("[a-f0-9]{64}")))
                val bytes = readExactly(stdout, size.toInt())
                require(stdout.read() == '\n'.code) { "Bad MAML inventory framing" }
                val descLine = readLineBounded(stdout, 64)
                val descFields = descLine.split('\t')
                require(descFields.size == 2 && descFields[0] == "DESC") { "Invalid MAML description row" }
                val descSize = descFields[1].toInt().also { require(it in 0..1048576) }
                val title = if (descSize > 0) {
                    val descBytes = readExactly(stdout, descSize)
                    require(stdout.read() == '\n'.code) { "Bad MAML description framing" }
                    Os4MamlArchive.extractDescriptionTitle(descBytes)
                } else ""
                val sha = sha256(bytes)
                require(sha == fields[3]) { "Launcher MAML inventory hash mismatch" }
                val sink = File(cache, "$sha.zip")
                if (!sink.isFile || sha256(sink) != sha) sink.writeBytes(bytes)
                rows += InventoryEntry(path, size, sha, title)
                require(rows.size <= MAX_WIDGETS)
            }
            require(process.waitFor(60, TimeUnit.SECONDS) && process.exitValue() == 0) { "Launcher MAML inventory read failed" }
            watchdog.join(100)
            stderrThread.join(1000)
            return rows
        } catch (error: Throwable) {
            process.destroyForcibly()
            throw error
        }
    }

    private fun deploy(items: List<Published>): Boolean {
        val valid = items.take(MAX_WIDGETS)
        val total = valid.sumOf { it.shadow.length() }
        if (valid.size != items.size || total > 256L * 1024 * 1024) return false
        val command = """
            set -eu
            P="${'$'}(pidof -s com.miui.home || true)"
            case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
            nsenter -t "${'$'}P" -m -- sh -eu -c '
              umask 077
              DE=/data/user_de/0/com.miui.home/files
              [ -d "${'$'}DE" ] || exit 21
              D="${'$'}DE/liquiddock-widget-shadows"
              [ ! -L "${'$'}D" ] || exit 21
              mkdir -p "${'$'}D"
              U="${'$'}(stat -c %u "${'$'}DE")"
              chown "${'$'}U:${'$'}U" "${'$'}D"; chmod 700 "${'$'}D"
              restorecon -F "${'$'}D"
              IFS= read -r head; [ "${'$'}head" = "WIDGETS1" ] || exit 22
              ROWS="${'$'}(mktemp "${'$'}DE/.liquiddock-widget-rows.XXXXXX")"
              trap "rm -f ${'$'}ROWS" EXIT
              n=0
              while IFS= read -r line; do
                [ "${'$'}line" = DONE ] && break
                IFS="$(printf "\t")" read -r srcsha outsha src dst shadow_src <<EOF
${'$'}line
EOF
                case "${'$'}srcsha" in *[!a-f0-9]*) exit 23 ;; esac
                case "${'$'}outsha" in *[!a-f0-9]*) exit 23 ;; esac
                [ "${'$'}{#srcsha}" -eq 64 ] && [ "${'$'}{#outsha}" -eq 64 ] || exit 23
                case "${'$'}src" in /data/user/0/com.miui.home/files/maml/res/*|/data/user_de/0/com.miui.home/files/maml/res/*) ;; *) exit 23 ;; esac
                case "${'$'}src" in *widget_[1-9]x[1-9]) ;; *) exit 23 ;; esac
                [ "${'$'}dst" = "${'$'}D/${'$'}outsha.zip" ] || exit 23
                case "${'$'}src" in *..*|*//*|*[!a-zA-Z0-9_./-]*) exit 23 ;; esac
                [ "${'$'}{#src}" -le 511 ] || exit 24
                [ -f "${'$'}src" ] && [ ! -L "${'$'}src" ] || exit 24
                [ "${'$'}(sha256sum "${'$'}src" | cut -d " " -f 1)" = "${'$'}srcsha" ] || exit 25
                [ -f "${'$'}shadow_src" ] && [ ! -L "${'$'}shadow_src" ] || exit 24
                t="${'$'}(mktemp "${'$'}D/.shadow.XXXXXX")"
                cat "${'$'}shadow_src" > "${'$'}t"
                [ "${'$'}(sha256sum "${'$'}t" | cut -d " " -f 1)" = "${'$'}outsha" ] || exit 26
                chown "${'$'}U:${'$'}U" "${'$'}t"; chmod 600 "${'$'}t"; restorecon -F "${'$'}t"; mv -f "${'$'}t" "${'$'}dst"
                printf "%s\t%s\t%s\t%s\n" "${'$'}srcsha" "${'$'}outsha" "${'$'}src" "${'$'}dst" >> "${'$'}ROWS"
                n=${'$'}((n+1)); [ "${'$'}n" -le 64 ] || exit 27
              done
              [ "${'$'}n" -le 64 ] || exit 27
              t="${'$'}(mktemp "${'$'}DE/.liquiddock-widget-map.XXXXXX")"
              { printf "version=1\n"; cat "${'$'}ROWS"; printf "end=1\n"; } > "${'$'}t"
              [ "${'$'}(stat -c %s "${'$'}t")" -le 65536 ] || exit 28
              chown "${'$'}U:${'$'}U" "${'$'}t"; chmod 600 "${'$'}t"; restorecon -F "${'$'}t"
              mv -f "${'$'}t" "${'$'}DE/liquiddock-widget-overrides.conf"
              for old in "${'$'}D"/*.zip; do
                [ -f "${'$'}old" ] || continue
                grep -Fq "${'$'}old" "${'$'}ROWS" || rm -f "${'$'}old"
              done
              echo RESULT_OK
            '
        """.trimIndent()
        val process = ProcessBuilder("su", "-c", command).redirectErrorStream(true).start()
        BufferedOutputStream(process.outputStream).use { out ->
            out.write("WIDGETS1\n".toByteArray())
            for (item in valid) {
                val dest = "$SHADOW_DIR/${item.shadowSha}.zip"
                out.write("${item.source.sha}\t${item.shadowSha}\t${item.source.path}\t$dest\t${item.shadow.absolutePath}\n".toByteArray())
            }
            out.write("DONE\n".toByteArray())
            out.flush()
        }
        val output = process.inputStream.bufferedReader().readText()
        return process.waitFor(90, TimeUnit.SECONDS) && process.exitValue() == 0 && output.lineSequence().any { it == "RESULT_OK" }
    }

    /** A clean first launch needs no MAML overrides yet. This is read-only. */
    private fun verifyEmptyMamlState(): Boolean {
        val command = """
            set -eu
            P="${'$'}(pidof -s com.miui.home || true)"
            case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
            nsenter -t "${'$'}P" -m -- sh -eu -c '
              D=/data/user_de/0/com.miui.home/files
              [ -d "${'$'}D" ] && [ -r "${'$'}D" ] && [ -x "${'$'}D" ] || exit 21
              ls -A "${'$'}D" >/dev/null || exit 21
              I="${'$'}D/liquiddock-widget-sources.txt"
              M="${'$'}D/liquiddock-widget-overrides.conf"
              if [ -e "${'$'}I" ] || [ -L "${'$'}I" ]; then
                [ -f "${'$'}I" ] && [ ! -L "${'$'}I" ] && [ -r "${'$'}I" ] && [ ! -s "${'$'}I" ] || exit 22
              fi
              if [ -e "${'$'}M" ] || [ -L "${'$'}M" ]; then
                [ -f "${'$'}M" ] && [ ! -L "${'$'}M" ] && [ -r "${'$'}M" ] || exit 23
                printf "version=1\nend=1\n" | cmp -s "${'$'}M" - || exit 23
              fi
              echo RESULT_OK
            '
        """.trimIndent()
        return try {
            val process = ProcessBuilder("su", "-c", command).redirectErrorStream(true).start()
            if (!process.waitFor(20, TimeUnit.SECONDS)) {
                process.destroyForcibly()
                Log.w(TAG, "Empty MAML state verification timed out")
                return false
            }
            val output = process.inputStream.bufferedReader().use { it.readText() }
            val exit = process.exitValue()
            val ok = exit == 0 && output.lineSequence().any { it == "RESULT_OK" }
            if (ok) {
                Log.i(TAG, "MAML inventory and mapping empty; deferred until widget discovery")
            } else {
                Log.w(TAG, "Cannot defer MAML publication: exit=$exit $output")
            }
            ok
        } catch (error: Exception) {
            if (error is InterruptedException) Thread.currentThread().interrupt()
            Log.w(TAG, "Empty MAML state verification failed", error)
            false
        }
    }

    private fun clearMapping(): Boolean {
        val command = """
            set -eu
            P="${'$'}(pidof -s com.miui.home || true)"
            case "${'$'}P" in ""|*[!0-9]*) exit 20 ;; esac
            nsenter -t "${'$'}P" -m -- sh -eu -c '
              D=/data/user_de/0/com.miui.home/files
              [ -d "${'$'}D" ] || exit 21
              U="${'$'}(stat -c %u "${'$'}D")"; umask 077
              t="${'$'}(mktemp "${'$'}D/.liquiddock-widget-clear.XXXXXX")"
              printf "version=1\nend=1\n" > "${'$'}t"
              chown "${'$'}U:${'$'}U" "${'$'}t"; chmod 600 "${'$'}t"; restorecon -F "${'$'}t"
              mv -f "${'$'}t" "${'$'}D/liquiddock-widget-overrides.conf"
              echo RESULT_OK
            '
        """.trimIndent()
        return runCatching {
            val process = ProcessBuilder("su", "-c", command).redirectErrorStream(true).start()
            val output = process.inputStream.bufferedReader().readText()
            process.waitFor(20, TimeUnit.SECONDS) && process.exitValue() == 0 && output.lineSequence().any { it == "RESULT_OK" }
        }.getOrDefault(false)
    }

    private fun pruneShadowCache(cache: File, state: SharedPreferences, activeKeys: Set<String>) {
        val activeFileNames = activeKeys.mapTo(HashSet(activeKeys.size)) { "$it.zip" }
        cache.listFiles()?.forEach { file ->
            if (file.isFile && file.name !in activeFileNames) {
                file.delete()
            }
        }
        val stalePrefs = state.all.keys.filter { key ->
            key.startsWith(CACHE_PREFIX) && key.removePrefix(CACHE_PREFIX) !in activeKeys
        }
        if (stalePrefs.isNotEmpty()) {
            state.edit().apply {
                stalePrefs.forEach { remove(it) }
            }.apply()
        }
    }

    private fun encodeSources(sources: List<Source>): String = sources.joinToString("\n") {
        listOf(it.sha, it.path, it.product, it.basename).joinToString("\t")
    }

    private fun decodeSources(value: String, filesDir: File): List<Source> {
        if (value.isBlank()) return emptyList()
        val rows = value.lineSequence().filter(String::isNotBlank).map { line ->
            val f = line.split('\t'); require(f.size == 4 && f[0].matches(Regex("[a-f0-9]{64}")))
            validateSourcePath(f[1]); require(f[2].isNotBlank() && f[3].matches(Regex("widget_[1-9]x[1-9]")))
            val file = File(filesDir, "os4-widget-sources/${f[0]}.zip")
            require(file.isFile && sha256(file) == f[0]) { "Cached MAML source missing or changed" }
            Source(f[1], f[0], f[2], f[3], file)
        }.toList()
        require(rows.size <= MAX_WIDGETS)
        return rows
    }

    private fun validateSourcePath(path: String) {
        require(path.length <= MAX_PATH && !path.contains("..") && !path.contains("//") && '\t' !in path && '\n' !in path)
        require((path.startsWith(CE_PREFIX) || path.startsWith(DE_PREFIX)) &&
            path.substringAfterLast('/').matches(Regex("widget_[1-9]x[1-9]"))) { "Unsafe MAML source path" }
    }

    private fun readLineBounded(input: InputStream, limit: Int): String {
        val out = ByteArrayOutputStream()
        while (true) {
            val byte = input.read(); require(byte >= 0) { "Truncated Launcher inventory" }
            if (byte == '\n'.code) break
            require(out.size() < limit) { "Inventory row too long" }; out.write(byte)
        }
        return out.toString(Charsets.UTF_8.name())
    }

    private fun readExactly(input: InputStream, length: Int): ByteArray {
        val out = ByteArray(length)
        var offset = 0
        while (offset < length) {
            val n = input.read(out, offset, length - offset); require(n > 0) { "Truncated MAML archive" }; offset += n
        }
        return out
    }

    private fun sha256(bytes: ByteArray): String = MessageDigest.getInstance("SHA-256")
        .digest(bytes).joinToString("") { "%02x".format(it) }
    private fun sha256(file: File): String = file.inputStream().use { input ->
        val digest = MessageDigest.getInstance("SHA-256")
        val buffer = ByteArray(64 * 1024); while (true) { val n = input.read(buffer); if (n < 0) break; digest.update(buffer, 0, n) }
        digest.digest().joinToString("") { "%02x".format(it) }
    }
}
