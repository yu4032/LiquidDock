package com.hellovoid.liquiddock

import java.io.File

/** Native bootlog is a capped, rotating pair. The small shadow summary is
 * a separate live aggregate and survives even if both boot logs roll over. */
internal object ModuleLogFiles {
    private const val NATIVE = "liquiddock4-boot.log"
    private const val SHADOW = "liquiddock-icon-shadow-diagnostics.log"

    fun names(fileName: String): List<String> = if (fileName == NATIVE) {
        listOf("$NATIVE.prev", NATIVE, SHADOW)
    } else listOf(fileName)

    fun read(dir: File, fileName: String): List<Pair<String, String>> = names(fileName).mapNotNull { name ->
        val content = runCatching {
            File(dir, name).takeIf { it.isFile && it.canRead() }?.readText().orEmpty()
        }.getOrDefault("")
        if (content.isBlank()) null else name to content.trimEnd()
    }

    /** Clearing a missing file is already satisfied; report any failed truncation. */
    fun clear(dir: File, fileName: String): Boolean {
        var succeeded = true
        for (name in names(fileName)) {
            val cleared = runCatching {
                val file = File(dir, name)
                if (file.exists()) file.writeText("")
            }.isSuccess
            succeeded = succeeded && cleared
        }
        return succeeded
    }
}
