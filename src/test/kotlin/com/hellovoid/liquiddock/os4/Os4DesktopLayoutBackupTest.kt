package com.hellovoid.liquiddock.os4

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.IOException

class Os4DesktopLayoutBackupTest {
    private val recovery = "recovery/liquiddock-layout.bin.pre-stock-reflow"

    @Test
    fun recoveryIsCapturedButNeverRestored() {
        assertTrue(Os4DesktopLayoutBackup.isAllowedCaptureEntryName(recovery))
        assertFalse(Os4DesktopLayoutBackup.isAllowedRestoreEntryName(recovery))
    }

    @Test
    fun normalEntriesRemainRestorableAndUnexpectedPathsAreStillRejected() {
        val ordinary = listOf(
            "files/liquiddock-layout.bin",
            "files/liquiddock-ws-desk.bin",
            "files/liquiddock-ws-layout.bin",
            "databases/launcher_rotatable8x4.db",
            "databases/laptop/launcher_rotatable6x4.db-wal",
        )
        ordinary.forEach {
            assertTrue(it, Os4DesktopLayoutBackup.isAllowedCaptureEntryName(it))
            assertTrue(it, Os4DesktopLayoutBackup.isAllowedRestoreEntryName(it))
        }
        assertTrue(Os4DesktopLayoutBackup.isAllowedRestoreEntryName("files/liquiddock-layout-v3.bin"))
        assertEquals(
            "files/liquiddock-layout.bin",
            Os4DesktopLayoutBackup.normalizeRestoreEntryName("files/liquiddock-layout-v3.bin"),
        )
        listOf("files/liquiddock-layout.bin.pre-stock-reflow", "recovery/other.bin", "recovery/../files/liquiddock-layout.bin", "/$recovery").forEach {
            assertFalse(it, Os4DesktopLayoutBackup.isAllowedCaptureEntryName(it))
            assertFalse(it, Os4DesktopLayoutBackup.isAllowedRestoreEntryName(it))
        }
    }

    @Test(expected = IOException::class)
    fun diagnosticOnlyArchiveCannotBeAdvertisedAsRestorableBackup() {
        Os4DesktopLayoutBackup.requireRestorableEntries(listOf(recovery))
    }

    @Test
    fun diagnosticDoesNotInflateRestorableFileCount() {
        assertEquals(1, Os4DesktopLayoutBackup.requireRestorableEntries(listOf("files/liquiddock-layout.bin", recovery)))
    }
}
