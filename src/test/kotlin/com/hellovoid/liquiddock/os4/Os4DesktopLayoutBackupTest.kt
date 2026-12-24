package com.hellovoid.liquiddock.os4

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test
import java.io.IOException

class Os4DesktopLayoutBackupTest {
    private val recovery = "recovery/liquiddock-layout-v3.bin.pre-stock-reflow"

    @Test
    fun recoveryIsCapturedButNeverRestored() {
        assertTrue(Os4DesktopLayoutBackup.isAllowedCaptureEntryName(recovery))
        assertFalse(Os4DesktopLayoutBackup.isAllowedRestoreEntryName(recovery))
    }

    @Test
    fun normalEntriesRemainRestorableAndUnexpectedPathsAreStillRejected() {
        val ordinary = listOf(
            "files/liquiddock-layout-v3.bin",
            "files/liquiddock-ws-desk-v3.bin",
            "files/liquiddock-ws-layout-v3.bin",
            "databases/launcher_rotatable8x4.db",
            "databases/laptop/launcher_rotatable6x4.db-wal",
        )
        ordinary.forEach {
            assertTrue(it, Os4DesktopLayoutBackup.isAllowedCaptureEntryName(it))
            assertTrue(it, Os4DesktopLayoutBackup.isAllowedRestoreEntryName(it))
        }
        listOf("files/liquiddock-layout-v3.bin.pre-stock-reflow", "recovery/other.bin", "recovery/../files/liquiddock-layout-v3.bin", "/$recovery").forEach {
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
        assertEquals(1, Os4DesktopLayoutBackup.requireRestorableEntries(listOf("files/liquiddock-layout-v3.bin", recovery)))
    }
}
