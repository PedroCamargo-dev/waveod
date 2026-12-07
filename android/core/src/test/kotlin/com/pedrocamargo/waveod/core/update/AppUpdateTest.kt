package com.pedrocamargo.waveod.core.update

import com.sun.net.httpserver.HttpServer
import java.io.File
import java.net.InetSocketAddress
import org.junit.Assert.assertArrayEquals
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class AppUpdateTest {
    private fun resource(name: String): ByteArray =
        checkNotNull(AppUpdateTest::class.java.getResourceAsStream("/golden/$name")) { "$name missing" }.readBytes()

    private fun feed() = resource("releases.json").toString(Charsets.UTF_8)
    private fun sums() = resource("SHA256SUMS.txt").toString(Charsets.UTF_8)
    private fun apk() = resource("update.apk")

    @Test fun versionsAreComparedNumerically() {
        assertEquals(listOf(0, 4, 2), AppUpdate.versionOf("v0.4.2"))
        assertEquals(listOf(0, 4, 2), AppUpdate.versionOf("0.4.2+build.7"))
        assertNull(AppUpdate.versionOf("nightly"))
        assertTrue(AppUpdate.isNewer(listOf(0, 4, 2), listOf(0, 4, 1)))
        assertTrue(AppUpdate.isNewer(listOf(1, 0, 0), listOf(0, 99, 99)))
        assertEquals(false, AppUpdate.isNewer(listOf(0, 4, 1), listOf(0, 4, 1)))
        assertEquals(false, AppUpdate.isNewer(listOf(0, 4, 0), listOf(0, 4, 1)))
    }

    @Test fun theNewestPublishedApkIsChosen() {
        val r = AppUpdate.select(feed(), "0.4.1")!!
        assertEquals("v0.5.0", r.tag)
        assertEquals("WaveOD_Studio_Android-v0.5.0.apk", r.apk.name)
        assertEquals("the newest release wins, drafts and prereleases never do", true, r.page.endsWith("/050"))
        assertNull(AppUpdate.select(feed(), "0.5.0"))
    }

    @Test fun theSumsFileWinsOverTheAssetDigest() {
        val r = AppUpdate.select(feed(), "0.4.1")!!
        assertEquals("f".repeat(64), r.apk.sha)
        val expected = AppUpdate.expectedHash(r, sums())
        assertEquals(AppUpdate.sha256(apk()), expected)
        assertEquals("f".repeat(64), AppUpdate.expectedHash(r, null))
        assertEquals(2, AppUpdate.parseSums(sums()).size)
    }

    @Test fun theDownloadIsVerifiedAndRefusedWhenItDiffers() {
        val server = HttpServer.create(InetSocketAddress("127.0.0.1", 0), 0)
        val body = apk()
        server.createContext("/apk") { ex ->
            ex.sendResponseHeaders(200, body.size.toLong())
            ex.responseBody.use { it.write(body) }
        }
        server.start()
        try {
            val url = "http://127.0.0.1:${server.address.port}/apk"
            val dir = java.nio.file.Files.createTempDirectory("waveod-update").toFile()
            try {
                val dest = File(dir, "update.apk")
                val got = AppUpdate.Http().download(url, dest, AppUpdate.sha256(body), body.size.toLong()) { _, _ -> }
                assertEquals(AppUpdate.sha256(body), got)
                assertArrayEquals(body, dest.readBytes())

                val bad = File(dir, "bad.apk")
                try {
                    AppUpdate.Http().download(url, bad, "0".repeat(64), body.size.toLong())
                    throw AssertionError("a wrong SHA-256 must be refused")
                } catch (e: IllegalStateException) {
                    assertEquals("studio.update.bad_sha", e.message)
                }
                assertEquals(false, bad.exists())
            } finally {
                dir.deleteRecursively()
            }
        } finally {
            server.stop(0)
        }
    }
}
