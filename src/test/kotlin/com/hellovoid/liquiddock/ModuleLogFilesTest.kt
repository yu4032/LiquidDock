package com.hellovoid.liquiddock

import java.nio.file.Files
import org.junit.Test
import org.junit.Assert.assertEquals

class ModuleLogFilesTest {
    @Test fun `native export includes previous rotation and current aggregate in order`() {
        val dir = Files.createTempDirectory("module-log-files").toFile()
        try {
            val native = "liquiddock4-boot.log"
            val previous = "$native.prev"
            val summary = "liquiddock-icon-shadow-diagnostics.log"
            dir.resolve(previous).writeText("previous detailed evidence\n")
            dir.resolve(native).writeText("current short post-rollover tail\n")
            dir.resolve(summary).writeText("rotation=2 fits=1 expanded=2 rejected=3\n")
            dir.resolve("liquiddock.log").writeText("unrelated Java log")
            assertEquals(listOf(previous, native, summary), ModuleLogFiles.read(dir, native).map { it.first })
            assertEquals(listOf("previous detailed evidence", "current short post-rollover tail", "rotation=2 fits=1 expanded=2 rejected=3"), ModuleLogFiles.read(dir, native).map { it.second })
            ModuleLogFiles.clear(dir, native)
            assertEquals(emptyList<Pair<String, String>>(), ModuleLogFiles.read(dir, native))
            assertEquals("unrelated Java log", dir.resolve("liquiddock.log").readText())
        } finally { dir.deleteRecursively() }
    }
}
