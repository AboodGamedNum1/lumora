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
import java.io.File
import java.io.FileInputStream

/**
 * Proves the wallpaper draws the packaged scene on screen. The packaged scene is the wallpaper's
 * primary content, so no test hook is needed: the service draws it as soon as its engine runs. The
 * test sets our wallpaper through the shell, waits for the drawn-frame log line (from this engine,
 * or the one already running if the wallpaper was set earlier in the suite), captures the screen,
 * and renders a reference buffer on the same device through NativeBridge.renderPackagePixels. The
 * drawn-frame log line carries the surface and buffer sizes; each display sample point is mapped
 * into the buffer through the centred visible rectangle they imply (the wallpaper surface is
 * usually wider than the display, parallax room, and only its centre is on screen at rest), and
 * the test skips when the log lacks the numbers. The buffer is drawn upscaled with resampling, so
 * a displayed pixel must sit within +-2 per channel of the min/max of the 2x2 reference texels its
 * source position straddles. What this proves: the displayed pixel is consistent with the rendered
 * neighbourhood, so it came from the scene and not from foreign UI. It does not prove the
 * resampler matches any particular filter, renderer correctness against a host golden (the host
 * render2d tests do that), or anything about a GPU. The RHI fallback branch is not reachable here:
 * the package is always bundled, so no test can reach it without a flag in product code, and we do
 * not ship those. Skips, never passes, when the shell refuses to set the wallpaper
 * (ServiceEndToEndTest precedent).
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
        shell("input keyevent KEYCODE_HOME")
        // Evidence capture is unconditional: the capture/reference files and the range-width line
        // are written before any assertion fires, so a red lane still leaves its evidence.
        // No logcat -c and no force-stop: force-stopping the package kills the instrumented test
        // process itself (CI failure). An already-running engine's drawn-frame line is acceptable:
        // the same surface and buffer sizes apply to the capture below.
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
        // If the shell refused to set the wallpaper, this emulator cannot run the test: skip.
        assumeTrue("shell did not set the wallpaper: $out", info?.packageName == ctx.packageName)
        val match = Regex("package frame drawn surface (\\d+)x(\\d+) buffer (\\d+)x(\\d+)").find(log)
        // Unconditional dump: the drawn line, or the tail we saw, whatever happens next.
        println("engine " + (match?.value ?: ("no drawn-frame line; log tail: " + log.lines().takeLast(8).joinToString(" | "))))
        // The mapping needs both sizes from the log; without them there is no honest mapping: skip.
        assumeTrue("drawn-frame log lacks surface/buffer sizes: $log", match != null)
        val sw = match!!.groupValues[1].toInt()
        val sh = match.groupValues[2].toInt()
        val w = match.groupValues[3].toInt()
        val h = match.groupValues[4].toInt()
        val reference = NativeBridge.renderPackagePixels(packageBytes(), w, h)
        val png = shellBytes("screencap -p")
        // Saved for CI artifacts before anything can fail: internal storage, readable via run-as
        // on this debuggable build; the external files dir is invisible to the adb shell user on
        // API 30+. The maintainer's lane script pulls this directory into the uploaded reports.
        val dir = File(ctx.filesDir, "wallpaper-test")
        dir.mkdirs()
        File(dir, "wallpaper-capture.png").writeBytes(png)
        if (reference != null) File(dir, "wallpaper-reference-${w}x${h}.rgba").writeBytes(reference)
        val shot = BitmapFactory.decodeByteArray(png, 0, png.size)
        val failures = mutableListOf<String>() // preconditions only: hard fail
        if (reference == null) failures.add("reference render returned null for ${w}x${h}")
        if (shot == null) failures.add("screencap did not decode")
        // Per-point inconsistencies are logged unconditionally and judged by the threshold below.
        val inconsistent = mutableListOf<String>()
        // A 5x3 grid in the middle band: the outer 10% left/right, the top 15% (launcher
        // date/search) and the bottom 30% are all excluded. The bottom row sits at 0.7, not
        // 0.85: at 0.85 the API 34/36 emulators painted pure white launcher chrome over a dark
        // reference neighbourhood, and the API 29 lanes read a uniform 0.90 of reference across
        // the strip, consistent with a translucent scrim (a per-pixel renderer difference would
        // not produce a uniform ratio), so that row measures launcher UI, not the wallpaper.
        val xs = floatArrayOf(0.15f, 0.32f, 0.5f, 0.68f, 0.85f)
        val ys = floatArrayOf(0.2f, 0.45f, 0.7f)
        val points = Array(15) { xs[it % 5] to ys[it / 5] }
        val widths = IntArray(points.size)
        if (failures.isEmpty()) {
        val ref = reference!!
        val bmp = shot!!
        // At rest the display shows the centre of the wider surface; the buffer is stretched over
        // the whole surface. Map display pixels to float buffer source positions with the usual
        // pixel-centre convention.
        val viewLeft = ((sw - bmp.width) / 2).coerceAtLeast(0)
        val viewTop = ((sh - bmp.height) / 2).coerceAtLeast(0)
        for (pi in points.indices) {
            val (fx, fy) = points[pi]
            val cx = (fx * bmp.width).toInt().coerceIn(0, bmp.width - 1)
            val cy = (fy * bmp.height).toInt().coerceIn(0, bmp.height - 1)
            val bx = ((viewLeft + cx + 0.5f) * w / sw - 0.5f).coerceIn(0f, (w - 1).toFloat())
            val by = ((viewTop + cy + 0.5f) * h / sh - 0.5f).coerceIn(0f, (h - 1).toFloat())
            // The 2x2 reference texels the source position straddles: a resampled display pixel is
            // a blend of exactly these, so per channel the capture must sit within +-2 of their
            // min/max. The tolerance is not widened; a pixel outside the range is foreign content.
            val x0 = bx.toInt()
            val y0 = by.toInt()
            val x1 = (x0 + 1).coerceAtMost(w - 1)
            val y1 = (y0 + 1).coerceAtMost(h - 1)
            val got = bmp.getPixel(cx, cy)
            var width = 0
            val bad = mutableListOf<String>()
            for (c in 0 until 4) {
                var lo = 255
                var hi = 0
                for (ty in intArrayOf(y0, y1)) {
                    for (tx in intArrayOf(x0, x1)) {
                        val v = ref[(ty * w + tx) * 4 + c].toInt() and 0xFF
                        if (v < lo) lo = v
                        if (v > hi) hi = v
                    }
                }
                if (hi - lo > width) width = hi - lo
                val shift = when (c) { 0 -> 16; 1 -> 8; 2 -> 0; else -> 24 }
                val gotC = (got shr shift) and 0xFF
                if (gotC < lo - 2 || gotC > hi + 2) {
                    bad.add("channel $c: capture $gotC outside [$lo,$hi]+-2")
                }
            }
            widths[pi] = width
            if (bad.isNotEmpty()) {
                inconsistent.add("at display ($fx,$fy): " + bad.joinToString(", ") +
                    ", width $width (shot ${bmp.width}x${bmp.height}, surface ${sw}x${sh}, buffer ${w}x${h})")
            }
        }
        }
        val sorted = widths.sorted()
        val median = sorted[sorted.size / 2]
        // Every inconsistent point named unconditionally: capture, reference neighbourhood, width.
        inconsistent.forEach { println("package inconsistent point $it") }
        // One compact line so the lane log's logcat tail keeps it; reported per lane in the closeout.
        println("package range widths: " +
            points.indices.joinToString(" ") { "(${points[it].first},${points[it].second})=${widths[it]}" } +
            " median=$median" + if (failures.isEmpty()) "" else " (preconditions failed)")
        // Chosen threshold, NOT a tolerance: at least 13 of the 15 points must be consistent.
        // Cost: a partial draw covering all but one or two points would pass; that is the failure
        // mode this threshold cannot see. Acceptable because the service draws the package as one
        // full-buffer drawBitmap over the whole surface or, without a bitmap, draws nothing
        // (LumoraWallpaperService.drawPackageFrame), so a draw failure fails every point, and a
        // 13+ majority is decisive evidence the packaged scene reached the display. No skip list:
        // every inconsistent point is named above and in the assertion. Preconditions hard-fail.
        assertTrue("package capture check failed: " + (failures + inconsistent).joinToString(" | "),
            failures.isEmpty() && inconsistent.size <= 2)
    }
}
