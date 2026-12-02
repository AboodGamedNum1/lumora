package dev.lumora.app.engine

import android.graphics.PixelFormat
import android.media.Image
import android.media.ImageReader
import androidx.test.ext.junit.runners.AndroidJUnit4
import dev.lumora.app.NativeBridge
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNotEquals
import org.junit.Assert.assertTrue
import org.junit.Test
import org.junit.runner.RunWith
import kotlin.math.abs

/**
 * Device-level proof that the graphics layer draws, checked on the pixels rather than on a log line.
 *
 * The renderer under test is the GLES backend drawing into an offscreen surface: a triangle covering
 * the middle of the frame in white, over a clear colour the caller chooses. Two frames are drawn with
 * different clear colours, so the test proves the frame loop iterates rather than reading one frame
 * twice, and the corner pixel of the second frame differs from the first.
 *
 * Not covered here, stated so nobody reads this as more than it is: the wallpaper surface path, which
 * is now the fallback for a missing or failed package and has no device proof, and Vulkan on a device,
 * which stays untested because the device path is GLES.
 *
 * Software graphics: the emulator renders through SwiftShader, so this is device-driver evidence for
 * the GLES path and not hardware evidence for a phone GPU.
 */
@RunWith(AndroidJUnit4::class)
class RhiSurfaceTest {
    private val size = 64

    private fun pixelAt(image: Image, x: Int, y: Int): IntArray {
        val plane = image.planes[0]
        val buffer = plane.buffer
        val offset = y * plane.rowStride + x * plane.pixelStride
        val r = buffer.get(offset).toInt() and 0xFF
        val g = buffer.get(offset + 1).toInt() and 0xFF
        val b = buffer.get(offset + 2).toInt() and 0xFF
        return intArrayOf(r, g, b)
    }

    private fun near(what: String, got: IntArray, want: IntArray, tolerance: Int = 4) {
        for (i in 0 until 3) {
            assertTrue("$what got ${got.toList()} want ${want.toList()}", abs(got[i] - want[i]) <= tolerance)
        }
    }

    @Test
    fun offscreenRendererDrawsExpectedPixelsAndIteratesFrames() {
        val reader = ImageReader.newInstance(size, size, PixelFormat.RGBA_8888, 4)
        try {
            val handle = NativeBridge.engineCreate(reader.surface)
            assertTrue("engineCreate returned 0", handle != 0L)

            // First frame: blue clear, white triangle in the middle.
            assertTrue("frame 1 rejected", NativeBridge.engineFrame(handle, 0.0f, 0.0f, 1.0f))
            val first = reader.acquireLatestImage()
            assertTrue("no image after frame 1", first != null)
            var firstCorner = intArrayOf(0, 0, 0)
            first!!.use {
                near("frame 1 centre", pixelAt(it, size / 2, size / 2), intArrayOf(255, 255, 255))
                firstCorner = pixelAt(it, 2, 2)
                near("frame 1 corner", firstCorner, intArrayOf(0, 0, 255))
            }

            // Second frame: green clear. A stale frame would still show blue.
            assertTrue("frame 2 rejected", NativeBridge.engineFrame(handle, 0.0f, 1.0f, 0.0f))
            val second = reader.acquireLatestImage()
            assertTrue("no image after frame 2", second != null)
            var secondCorner = intArrayOf(0, 0, 0)
            second!!.use {
                near("frame 2 centre", pixelAt(it, size / 2, size / 2), intArrayOf(255, 255, 255))
                secondCorner = pixelAt(it, 2, 2)
                near("frame 2 corner", secondCorner, intArrayOf(0, 255, 0))
            }
            assertNotEquals(
                "the two frames have the same corner pixel, so the loop is not iterating",
                firstCorner.toList(), secondCorner.toList(),
            )

            NativeBridge.engineDestroy(handle)

            // A renderer can be created again after the first one is destroyed.
            val again = NativeBridge.engineCreate(reader.surface)
            assertTrue("engineCreate returned 0 after destroy", again != 0L)
            assertTrue("frame after recreate rejected", NativeBridge.engineFrame(again, 1.0f, 0.0f, 0.0f))
            NativeBridge.engineDestroy(again)
        } finally {
            reader.close()
        }
    }
}
