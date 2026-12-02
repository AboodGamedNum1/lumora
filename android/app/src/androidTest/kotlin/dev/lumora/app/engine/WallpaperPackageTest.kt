package dev.lumora.app.engine

import android.app.WallpaperManager
import android.content.ComponentName
import android.graphics.BitmapFactory
import androidx.test.ext.junit.runners.AndroidJUnit4
import androidx.test.platform.app.InstrumentationRegistry
import dev.lumora.app.NativeBridge
import org.junit.Assert.assertEquals
import org.junit.Assert.assertTrue
import org.junit.Assume.assumeTrue
import org.junit.Test
import org.junit.runner.RunWith
import java.io.FileInputStream

/**
 * Proves the wallpaper draws the packaged scene on screen. The packaged scene is the wallpaper's
 * primary content, so no test hook is needed: the service draws it as soon as its engine runs. The
 * test sets our wallpaper through the shell, restarts the engine so its drawn-frame log line is
 * fresh, captures the screen, and compares sample points against a reference buffer rendered on
 * the same device through NativeBridge.renderPackagePixels. What this proves: the pixels the CPU
 * renderer produced reached the display. It does not prove renderer correctness against a host
 * golden (the host render2d tests do that) and says nothing about a GPU. The RHI fallback branch
 * is not reachable here: the package is always bundled, so no test can reach it without a flag in
 * product code, and we do not ship those. Skips, never passes, when the shell refuses to set the
 * wallpaper (ServiceEndToEndTest precedent).
 */
@RunWith(AndroidJUnit4::class)
class WallpaperPackageTest {
    private val inst = InstrumentationRegistry.getInstrumentation()

    private fun shell(cmd: String): String {
        val pfd = inst.uiAutomation.executeShellCommand(cmd)
        return FileInputStream(pfd.fileDescriptor).use { it.readBytes().toString(Charsets.UTF_8) }
    }

    // Binary-safe variant: screencap output is a PNG, not text.
    private fun shellBytes(cmd: String): ByteArray {
        val pfd = inst.uiAutomation.executeShellCommand(cmd)
        return FileInputStream(pfd.fileDescriptor).use { it.readBytes() }
    }

    private fun packageBytes(): ByteArray =
        inst.context.assets.open("aurora.lumora").use { it.readBytes() }

    @Test
    fun renderPackagePixelsReturnsRgbaAndValidatesDimensions() {
        val bytes = packageBytes()
        val w = 128
        val h = 284
        val rgba = NativeBridge.renderPackagePixels(bytes, w, h)
        assertTrue("renderPackagePixels returned null", rgba != null)
        assertEquals(w * h * 4, rgba!!.size)
        // Dimensions are validated before allocation: non-positive or over the 1024 side cap is null.
        assertTrue(NativeBridge.renderPackagePixels(bytes, 0, h) == null)
        assertTrue(NativeBridge.renderPackagePixels(bytes, -3, h) == null)
        assertTrue(NativeBridge.renderPackagePixels(bytes, 1025, h) == null)
        assertTrue(NativeBridge.renderPackagePixels(bytes, w, 1025) == null)
    }

    @Test
    fun wallpaperDrawsThePackageOnScreen() {
        val ctx = inst.targetContext
        val component = ComponentName(ctx, LumoraWallpaperService::class.java)
        var out = ""
        inst.uiAutomation.adoptShellPermissionIdentity("android.permission.SET_WALLPAPER_COMPONENT")
        try {
            val wm = WallpaperManager.getInstance(ctx)
            val m = WallpaperManager::class.java.getMethod("setWallpaperComponent", ComponentName::class.java)
            out = "setWallpaperComponent returned " + m.invoke(wm, component)
        } catch (t: Throwable) {
            out = "setWallpaperComponent failed: $t"
        } finally {
            inst.uiAutomation.dropShellPermissionIdentity()
        }
        println("set wallpaper: $out")
        // Restart the engine after clearing the log, so the drawn-frame line below is produced by
        // a fresh engine during this test even if the wallpaper was already set and running.
        shell("logcat -c")
        shell("am force-stop ${ctx.packageName}")
        shell("input keyevent KEYCODE_HOME")
        // Hang guard, not a performance assertion: waits for the drawn-frame log line.
        var log = ""
        var info: ComponentName? = null
        val deadline = System.currentTimeMillis() + 60_000
        while (System.currentTimeMillis() < deadline) {
            info = WallpaperManager.getInstance(ctx).wallpaperInfo?.component
            log = shell("logcat -d -s LumoraEngine:I")
            if (log.contains("package frame drawn ")) break
            Thread.sleep(1000)
        }
        println("engine log:\n$log")
        // If the shell refused to set the wallpaper, this emulator cannot run the test: skip.
        assumeTrue("shell did not set the wallpaper: $out", info?.packageName == ctx.packageName)
        val match = Regex("package frame drawn (\\d+)x(\\d+)").find(log)
        assertTrue("no package frame drawn: $log", match != null)
        val w = match!!.groupValues[1].toInt()
        val h = match.groupValues[2].toInt()
        val reference = NativeBridge.renderPackagePixels(packageBytes(), w, h)
        assertTrue("reference render returned null for ${w}x${h}", reference != null)
        val png = shellBytes("screencap -p")
        val shot = BitmapFactory.decodeByteArray(png, 0, png.size)
        assertTrue("screencap did not decode", shot != null)
        // Sample points avoid the launcher UI: side margins and the strip under the status bar.
        val points = arrayOf(
            0.05f to 0.25f, 0.05f to 0.5f, 0.05f to 0.75f,
            0.95f to 0.25f, 0.95f to 0.5f, 0.95f to 0.75f, 0.5f to 0.1f,
        )
        for ((fx, fy) in points) {
            val cx = (fx * shot.width).toInt().coerceIn(0, shot.width - 1)
            val cy = (fy * shot.height).toInt().coerceIn(0, shot.height - 1)
            val rx = (fx * w).toInt().coerceIn(0, w - 1)
            val ry = (fy * h).toInt().coerceIn(0, h - 1)
            val got = shot.getPixel(cx, cy)
            val ro = (ry * w + rx) * 4
            // Tolerance +-2 per channel: the measured arm64/x86 FMA delta (NativeBridgeTest).
            for (c in 0 until 4) {
                val want = reference!![ro + c].toInt() and 0xFF
                val shift = when (c) { 0 -> 16; 1 -> 8; 2 -> 0; else -> 24 }
                val gotC = (got shr shift) and 0xFF
                assertTrue(
                    "at ($fx,$fy) channel $c: capture $gotC vs reference $want (shot ${shot.width}x${shot.height}, buffer ${w}x${h})",
                    Math.abs(gotC - want) <= 2,
                )
            }
        }
    }
}
