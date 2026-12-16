package com.pedrocamargo.waveod.core.update

import java.io.File
import java.nio.file.Files
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

class FirmwarePendingTest {
    private fun tempDir(): File = Files.createTempDirectory("waveod-pending").toFile()

    @Test fun theRecordRoundTrips() {
        val dir = tempDir()
        try {
            val p = FirmwarePending.Pending(
                "/x/waveod-v0.6.9.bin", "/d/pending.wvbak", "0.6.7", "2026-12-15T14:02:00",
            )
            FirmwarePending.save(dir, p)
            assertEquals(p, FirmwarePending.load(dir))
            assertEquals(File(dir, FirmwarePending.BACKUP), FirmwarePending.backupFile(dir))
            assertEquals(false, File(dir, "${FirmwarePending.JSON}.tmp").exists())
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test fun aRecordWithoutBackupRoundTrips() {
        val dir = tempDir()
        try {
            val p = FirmwarePending.Pending("/x/waveod-v0.6.9.bin", null, "0.6.7", "2026-12-15T14:02:00")
            FirmwarePending.save(dir, p)
            assertEquals(p, FirmwarePending.load(dir))
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test fun aCorruptRecordLoadsAsNull() {
        val dir = tempDir()
        try {
            File(dir, FirmwarePending.JSON).writeText("{")
            assertNull(FirmwarePending.load(dir))
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test fun clearingRemovesTheRecordAndItsBackup() {
        val dir = tempDir()
        try {
            FirmwarePending.save(dir, FirmwarePending.Pending("/x/a.bin", null, "0.6.7", "now"))
            FirmwarePending.backupFile(dir).writeText("backup")
            FirmwarePending.clear(dir)
            assertEquals(false, File(dir, FirmwarePending.JSON).exists())
            assertEquals(false, FirmwarePending.backupFile(dir).exists())
        } finally {
            dir.deleteRecursively()
        }
    }

    @Test fun missingFilesAreReported() {
        val p = FirmwarePending.Pending("/nao/existe.bin", null, "0.6.7", "2026-12-15T14:02:00")
        assertEquals(false, FirmwarePending.hasFile(p))
        assertEquals(false, FirmwarePending.hasBackup(p))
    }
}
