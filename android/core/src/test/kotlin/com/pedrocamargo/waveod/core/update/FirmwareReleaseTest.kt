package com.pedrocamargo.waveod.core.update

import com.sun.net.httpserver.HttpServer
import java.io.File
import java.net.InetSocketAddress
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class FirmwareReleaseTest {
    private fun feed() = """
        [
          {"tag_name": "v0.6.8", "draft": false, "prerelease": false, "html_url": "https://x/068",
           "assets": [
             {"name": "waveod-v0.6.8.bin", "browser_download_url": "https://x/waveod-v0.6.8.bin", "size": 100}
           ]},
          {"tag_name": "v0.6.9", "draft": false, "prerelease": false, "html_url": "https://x/069",
           "assets": [
             {"name": "waveod-v0.6.9.bin", "browser_download_url": "https://x/waveod-v0.6.9.bin", "size": 4050184},
             {"name": "waveod-full-v0.6.9.bin", "browser_download_url": "https://x/waveod-full-v0.6.9.bin", "size": 4772056},
             {"name": "SHA256SUMS.txt", "browser_download_url": "https://x/SHA256SUMS.txt", "size": 931}
           ]},
          {"tag_name": "v0.6.10", "draft": true, "prerelease": false, "html_url": "https://x/0610",
           "assets": [
             {"name": "waveod-v0.6.10.bin", "browser_download_url": "https://x/waveod-v0.6.10.bin", "size": 200}
           ]},
          {"tag_name": "v0.6.11", "draft": false, "prerelease": true, "html_url": "https://x/0611",
           "assets": [
             {"name": "waveod-v0.6.11.bin", "browser_download_url": "https://x/waveod-v0.6.11.bin", "size": 300}
           ]}
        ]
    """.trimIndent()

    private fun feedWithoutAssets() = """
        [
          {"tag_name": "v0.6.9", "draft": false, "prerelease": false, "html_url": "https://x/069",
           "assets": [
             {"name": "waveod-v0.6.9.bin", "browser_download_url": "https://x/waveod-v0.6.9.bin", "size": 4050184},
             {"name": "SHA256SUMS.txt", "browser_download_url": "https://x/SHA256SUMS.txt", "size": 931}
           ]},
          {"tag_name": "v0.6.10", "draft": false, "prerelease": false, "html_url": "https://x/0610",
           "assets": []}
        ]
    """.trimIndent()

    private fun sums() = "11".repeat(32) + "  waveod-full-v0.6.9.bin\n" +
        "22".repeat(32) + "  waveod-v0.6.9.bin\n"

    @Test fun theNewestPublishedReleaseWinsAndKeepsItsAssets() {
        val r = FirmwareRelease.select(feed())!!
        assertEquals("v0.6.9", r.tag)
        assertEquals("waveod-v0.6.9.bin", r.lite!!.name)
        assertEquals("waveod-full-v0.6.9.bin", r.full!!.name)
        assertEquals(4_050_184L, r.lite.size)
        assertEquals("https://x/SHA256SUMS.txt", r.sums!!.url)
    }

    @Test fun aReleaseWithoutAssetsIsStillTheLatest() {
        val r = FirmwareRelease.select(feedWithoutAssets())!!
        assertEquals("v0.6.10", r.tag)
        assertNull(r.lite)
        assertNull(r.full)
        assertNull(FirmwareRelease.target(r, FirmwareRelease.Build.LITE, sums()))
    }

    @Test fun theSumsLineIsRequired() {
        val r = FirmwareRelease.select(feed())!!
        val t = FirmwareRelease.target(r, FirmwareRelease.Build.FULL, sums())!!
        assertEquals("11".repeat(32), t.sha)
        assertEquals("waveod-full-v0.6.9.bin", t.asset.name)
        assertNull(FirmwareRelease.target(r, FirmwareRelease.Build.LITE, "34".repeat(32) + "  outro.bin"))
    }

    @Test fun aLocalBuildIsNeverEqualOrNewer() {
        val r = FirmwareRelease.select(feed())!!
        assertTrue(FirmwareRelease.isLocalBuild("0.6.7+5f4fb22"))
        assertEquals(false, FirmwareRelease.isLocalBuild("0.6.7"))
        assertEquals(false, FirmwareRelease.isSameVersion("0.6.7+5f4fb22", r))
        assertEquals(false, FirmwareRelease.isNewer("0.6.7+5f4fb22", r))
        assertEquals(true, FirmwareRelease.isSameVersion("0.6.9", r))
        assertEquals(false, FirmwareRelease.isNewer("0.6.9", r))
        assertEquals(true, FirmwareRelease.isNewer("0.6.8", r))
    }

    @Test fun aMalformedFeedIsNull() {
        assertNull(FirmwareRelease.select("{}"))
        assertNull(FirmwareRelease.select(""))
        assertNull(FirmwareRelease.select("[]"))
    }

    @Test fun theDownloadChecksTheShaAndCleansUp() {
        val body = "firmware bytes".toByteArray()
        val server = HttpServer.create(InetSocketAddress("127.0.0.1", 0), 0)
        server.createContext("/fw") { ex ->
            ex.sendResponseHeaders(200, body.size.toLong())
            ex.responseBody.use { it.write(body) }
        }
        server.start()
        try {
            val url = "http://127.0.0.1:${server.address.port}/fw"
            val release = FirmwareRelease.select(feed())!!
            val dir = java.nio.file.Files.createTempDirectory("waveod-fw").toFile()
            try {
                val good = FirmwareRelease.target(release, FirmwareRelease.Build.LITE, sums())!!.copy(
                    asset = FirmwareRelease.Asset("waveod-v0.6.9.bin", url, body.size.toLong()),
                    sha = AppUpdate.sha256(body),
                )
                val dest = File(dir, "fw.bin")
                FirmwareRelease.download(good, dest)
                assertArrayEquals(body, dest.readBytes())

                val bad = good.copy(sha = "0".repeat(64))
                val badDest = File(dir, "bad.bin")
                try {
                    FirmwareRelease.download(bad, badDest)
                    throw AssertionError("a wrong SHA-256 must be refused")
                } catch (e: IllegalStateException) {
                    assertEquals("studio.update.bad_sha", e.message)
                }
                assertEquals(false, badDest.exists())

                val cancelled = File(dir, "cancelled.bin")
                try {
                    FirmwareRelease.download(good, cancelled, cancel = { true })
                    throw AssertionError("a cancelled download must stop")
                } catch (_: FirmwareRelease.CancelledException) {
                }
                assertEquals(false, cancelled.exists())
                assertEquals(false, File(dir, "cancelled.bin.part").exists())
            } finally {
                dir.deleteRecursively()
            }
        } finally {
            server.stop(0)
        }
    }
}
