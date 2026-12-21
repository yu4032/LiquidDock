package com.hellovoid.liquiddock.os4

import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertNotNull
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Rule
import org.junit.Test
import org.junit.rules.TemporaryFolder
import java.io.File
import java.io.FileOutputStream
import java.util.zip.ZipEntry
import java.util.zip.ZipOutputStream

class Os4LayoutSnapshotStoreTest {
    @get:Rule
    val tempFolder = TemporaryFolder()

    @Test
    fun parseSnapshotFileNameAcceptsValidReasonsAndRejectsOthers() {
        val auto = Os4LayoutSnapshotStore.parseSnapshotFileName("snapshot_1700000000000_auto.zip")
        assertNotNull(auto)
        assertEquals(1700000000000L, auto?.first)
        assertEquals(Os4LayoutSnapshotStore.REASON_AUTO, auto?.second)

        val manual = Os4LayoutSnapshotStore.parseSnapshotFileName("snapshot_1700000000001_manual.zip")
        assertEquals(Os4LayoutSnapshotStore.REASON_MANUAL, manual?.second)

        val preUpdate = Os4LayoutSnapshotStore.parseSnapshotFileName("snapshot_1700000000002_pre_update.zip")
        assertEquals(Os4LayoutSnapshotStore.REASON_PRE_UPDATE, preUpdate?.second)

        assertNull(Os4LayoutSnapshotStore.parseSnapshotFileName("snapshot_abc_auto.zip"))
        assertNull(Os4LayoutSnapshotStore.parseSnapshotFileName("snapshot_1700000000000_unknown.zip"))
        assertNull(Os4LayoutSnapshotStore.parseSnapshotFileName("other.zip"))
    }

    @Test
    fun pruneOldSnapshotsKeepsNewestFilesWithinLimit() {
        val dir = tempFolder.newFolder("snapshots")
        for (i in 1..15) {
            File(dir, "snapshot_${1700000000000L + i * 1000L}_auto.zip").writeText("s$i")
        }
        val unrelated = File(dir, "keep-me.txt").apply { writeText("keep") }

        Os4LayoutSnapshotStore.pruneOldSnapshots(dir, 10)

        val remaining = dir.listFiles()!!.map { it.name }.toSet()
        assertTrue(unrelated.exists())
        assertEquals(11, remaining.size)
        for (i in 6..15) {
            assertTrue("expected snapshot $i to remain", remaining.contains("snapshot_${1700000000000L + i * 1000L}_auto.zip"))
        }
        for (i in 1..5) {
            assertTrue("expected snapshot $i to be pruned", !remaining.contains("snapshot_${1700000000000L + i * 1000L}_auto.zip"))
        }
    }

    @Test
    fun computeLayoutHashIsDeterministicAndSensitiveToContentAndGrid() {
        val entriesA = linkedMapOf(
            "databases/a.db" to byteArrayOf(1, 2, 3),
            "files/b.bin" to byteArrayOf(4, 5),
        )
        val entriesReordered = linkedMapOf(
            "files/b.bin" to byteArrayOf(4, 5),
            "databases/a.db" to byteArrayOf(1, 2, 3),
        )
        val entriesModified = linkedMapOf(
            "databases/a.db" to byteArrayOf(1, 2, 4),
            "files/b.bin" to byteArrayOf(4, 5),
        )

        val h1 = Os4DesktopLayoutBackup.computeLayoutHash("""{"cols":6}""", entriesA)
        val h2 = Os4DesktopLayoutBackup.computeLayoutHash("""{"cols":6}""", entriesReordered)
        val h3 = Os4DesktopLayoutBackup.computeLayoutHash("""{"cols":6}""", entriesModified)
        val h4 = Os4DesktopLayoutBackup.computeLayoutHash("""{"cols":5}""", entriesA)

        assertEquals(h1, h2)
        assertNotEquals(h1, h3)
        assertNotEquals(h1, h4)
    }

    @Test
    fun clampFunctionsEnforceBounds() {
        assertEquals(1, Os4LayoutSnapshotStore.clampIntervalHours(0))
        assertEquals(12, Os4LayoutSnapshotStore.clampIntervalHours(12))
        assertEquals(168, Os4LayoutSnapshotStore.clampIntervalHours(500))

        assertEquals(1, Os4LayoutSnapshotStore.clampMaxCount(0))
        assertEquals(10, Os4LayoutSnapshotStore.clampMaxCount(10))
        assertEquals(50, Os4LayoutSnapshotStore.clampMaxCount(100))
    }

    @Test
    fun readPreviewFromZipRoundTripsOptionalPreviewEntry() {
        val previewBytes = byteArrayOf(0xFF.toByte(), 0xD8.toByte(), 0xFF.toByte(), 0xE0.toByte(), 42, 7)

        val withPreview = File(tempFolder.root, "with_preview.zip")
        ZipOutputStream(FileOutputStream(withPreview)).use { zos ->
            zos.putNextEntry(ZipEntry("manifest.json"))
            zos.write("""{"has_preview":true}""".toByteArray(Charsets.UTF_8))
            zos.closeEntry()
            zos.putNextEntry(ZipEntry(Os4DesktopLayoutBackup.PREVIEW_ENTRY_NAME))
            zos.write(previewBytes)
            zos.closeEntry()
        }
        assertArrayEquals(previewBytes, Os4DesktopLayoutBackup.readPreviewFromZip(withPreview))

        val withoutPreview = File(tempFolder.root, "without_preview.zip")
        ZipOutputStream(FileOutputStream(withoutPreview)).use { zos ->
            zos.putNextEntry(ZipEntry("manifest.json"))
            zos.write("""{"has_preview":false}""".toByteArray(Charsets.UTF_8))
            zos.closeEntry()
        }
        assertNull(Os4DesktopLayoutBackup.readPreviewFromZip(withoutPreview))
        assertFalse(Os4DesktopLayoutBackup.isAllowedEntryName(Os4DesktopLayoutBackup.PREVIEW_ENTRY_NAME))
    }
}
