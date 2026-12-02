package dev.lumora.app.engine

import android.content.BroadcastReceiver
import android.content.Context
import android.content.Intent
import android.content.IntentFilter
import android.graphics.Bitmap
import android.graphics.Canvas
import android.graphics.Color
import android.graphics.Paint
import android.graphics.Rect
import android.os.Handler
import android.os.HandlerThread
import android.os.Looper
import android.os.PowerManager
import android.service.wallpaper.WallpaperService
import android.view.Choreographer
import android.util.Log
import android.view.SurfaceHolder
import dev.lumora.app.NativeBridge
import java.nio.ByteBuffer
import java.util.concurrent.atomic.AtomicBoolean
import java.util.concurrent.atomic.AtomicReference

/**
 * M2 first slice. Runs in its own process (see the manifest). Draws a simple animated scene with
 * the software Canvas and an fps overlay, paced by Choreographer with a frame cap, and stops
 * drawing when hidden, when the surface is gone or when the screen is off. The core renderer
 * (RHI window surface) replaces the Canvas drawing in a later M2 step.
 */
class LumoraWallpaperService : WallpaperService() {
    override fun onCreateEngine(): Engine = LumoraEngine()

    inner class LumoraEngine : Engine(), Choreographer.FrameCallback {
        private val breaker = CrashLoopBreaker(PrefsBreakerStore(this@LumoraWallpaperService))
        private var safeMode = false
        private val policy = PausePolicy()
        private val pacer = FramePacer(TARGET_FPS)
        private val choreographer = Choreographer.getInstance()
        private val paint = Paint(Paint.ANTI_ALIAS_FLAG).apply { textSize = 36f }
        private var scheduled = false
        private var renderer = 0L  // native RHI renderer, 0 when the Canvas fallback is used
        private var frameCount = 0L
        // Packaged-scene slice: the bundled sample package is rendered once per trigger by the CPU
        // reference renderer on a worker thread and drawn with the Canvas path. It does not
        // animate: renders happen at surface creation and on a parallax offset change only.
        private val renderThread = HandlerThread("lumora-package-render")
        private lateinit var renderHandler: Handler
        private val mainHandler = Handler(Looper.getMainLooper())
        @Volatile private var packageBitmap: Bitmap? = null
        private var packageBytes: ByteArray? = null
        private val renderInFlight = AtomicBoolean(false)
        private val pendingOffset = AtomicReference<Float?>(null)
        @Volatile private var parallaxOffset = 0.5f
        private var fpsWindowStart = 0L
        private var fpsFrames = 0
        private var fps = 0
        private val screenReceiver = object : BroadcastReceiver() {
            override fun onReceive(context: Context, intent: Intent) {
                policy.onScreenOn(intent.action == Intent.ACTION_SCREEN_ON)
                update()
            }
        }

        override fun onCreate(surfaceHolder: SurfaceHolder) {
            super.onCreate(surfaceHolder)
            safeMode = !breaker.onEngineStart(System.currentTimeMillis())
            val pm = getSystemService(Context.POWER_SERVICE) as PowerManager
            policy.onScreenOn(pm.isInteractive)
            registerReceiver(screenReceiver, IntentFilter().apply {
                addAction(Intent.ACTION_SCREEN_ON)
                addAction(Intent.ACTION_SCREEN_OFF)
            })
            packageBytes = try {
                assets.open(PACKAGE_ASSET).use { it.readBytes() }
            } catch (t: Throwable) {
                Log.w(TAG, "sample package asset missing: $t")
                null
            }
            // The render worker only exists when a package is bundled; the RHI fallback does not use it.
            if (packageBytes != null) {
                renderThread.start()
                renderHandler = Handler(renderThread.looper)
            }
        }

        private fun countFps(frameTimeNanos: Long) {
            fpsFrames++
            if (fpsWindowStart == 0L) fpsWindowStart = frameTimeNanos
            if (frameTimeNanos - fpsWindowStart >= 1_000_000_000L) {
                fps = fpsFrames
                fpsFrames = 0
                fpsWindowStart = frameTimeNanos
                if (renderer != 0L) Log.i(TAG, "fps $fps frame $frameCount")
            }
        }

        override fun onDestroy() {
            unregisterReceiver(screenReceiver)
            stop()
            closeRenderer()
            if (::renderHandler.isInitialized) renderThread.quitSafely()
            breaker.onCleanStop()
            super.onDestroy()
        }

        override fun onSurfaceCreated(holder: SurfaceHolder) {
            policy.onSurfaceCreated()
            openRenderer(holder)
            update()
        }

        override fun onSurfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
            // The EGL window surface has the old size: rebuild it.
            closeRenderer()
            openRenderer(holder)
            // The rendered buffer derives from the surface size: re-render for the new size.
            schedulePackageRender(parallaxOffset)
        }

        override fun onOffsetsChanged(xOffset: Float, yOffset: Float, xOffsetStep: Float,
                                      yOffsetStep: Float, xPixelOffset: Int, yPixelOffset: Int) {
            super.onOffsetsChanged(xOffset, yOffset, xOffsetStep, yOffsetStep, xPixelOffset, yPixelOffset)
            parallaxOffset = xOffset
            schedulePackageRender(xOffset)
        }

        // Renders the packaged scene off the UI thread. Only the latest offset matters: a render
        // in flight finishes, then one more runs for the newest offset if one arrived.
        private fun schedulePackageRender(offset: Float) {
            if (safeMode) return
            val bytes = packageBytes ?: return
            pendingOffset.set(offset)
            if (!renderInFlight.compareAndSet(false, true)) return
            val frame = surfaceHolder.surfaceFrame
            val sw = frame.width().coerceAtLeast(1)
            val sh = frame.height().coerceAtLeast(1)
            renderHandler.post {
                // Fit inside the resolution cap, preserving the surface aspect.
                val scale = minOf(PACKAGE_RENDER_MAX_W.toFloat() / sw, PACKAGE_RENDER_MAX_H.toFloat() / sh, 1f)
                val w = (sw * scale).toInt().coerceAtLeast(1)
                val h = (sh * scale).toInt().coerceAtLeast(1)
                val rgba = try {
                    NativeBridge.renderPackagePixels(bytes, w, h)
                } catch (t: Throwable) {
                    Log.w(TAG, "package render threw: $t")
                    null
                }
                if (rgba != null && rgba.size == w * h * 4) {
                    val bmp = Bitmap.createBitmap(w, h, Bitmap.Config.ARGB_8888)
                    bmp.copyPixelsFromBuffer(ByteBuffer.wrap(rgba))
                    packageBitmap = bmp
                    Log.i(TAG, "package frame rendered ${w}x${h}")
                    mainHandler.post { drawPackageFrame() }
                } else {
                    Log.w(TAG, "package render failed for ${w}x${h}")
                }
                renderInFlight.set(false)
                val pending = pendingOffset.getAndSet(null)
                if (pending != null) schedulePackageRender(pending)
            }
        }

        // Draws the rendered package frame once, full surface, shifted by the parallax offset.
        private fun drawPackageFrame() {
            if (safeMode) return
            val bmp = packageBitmap ?: return
            val holder = surfaceHolder
            val canvas: Canvas = try { holder.lockCanvas() } catch (e: Exception) { null } ?: return
            try {
                val dx = ((parallaxOffset - 0.5f) * PARALLAX_SHIFT_PX).toInt()
                canvas.drawColor(Color.BLACK)
                canvas.drawBitmap(bmp, null, Rect(dx, 0, canvas.width + dx, canvas.height), null)
                frameCount++
                // Both sizes: the capture test maps screen points into the buffer through the
                // centred visible rectangle they imply (the surface is wider than the display).
                Log.i(TAG, "package frame drawn surface ${canvas.width}x${canvas.height} buffer ${bmp.width}x${bmp.height}")
            } finally {
                holder.unlockCanvasAndPost(canvas)
            }
        }

        override fun onSurfaceDestroyed(holder: SurfaceHolder) {
            policy.onSurfaceDestroyed()
            stop()
            closeRenderer()
            update()
        }

        private fun openRenderer(holder: SurfaceHolder) {
            if (safeMode || renderer != 0L) return
            if (packageBytes != null) {
                // The packaged scene is the primary content and draws with lockCanvas; the RHI
                // renderer would own the same surface's native window, so it is not created. The
                // RHI demo is the fallback, used when no package is bundled or fails to load.
                Log.i(TAG, "packaged scene bundled, Canvas path; RHI renderer not created")
                return
            }
            renderer = try { NativeBridge.engineCreate(holder.surface) } catch (e: Throwable) { 0L }
            Log.i(TAG, if (renderer != 0L) "RHI GLES renderer on the wallpaper surface" else "RHI renderer unavailable, Canvas fallback")
        }

        private fun closeRenderer() {
            if (renderer != 0L) NativeBridge.engineDestroy(renderer)
            renderer = 0L
        }

        override fun onVisibilityChanged(visible: Boolean) {
            policy.onVisibilityChanged(visible)
            update()
        }

        private fun update() {
            if (policy.shouldRender) start() else stop()
        }

        private fun start() {
            if (scheduled) return
            pacer.reset()
            scheduled = true
            choreographer.postFrameCallback(this)
        }

        private fun stop() {
            if (!scheduled) return
            scheduled = false
            choreographer.removeFrameCallback(this)
        }

        override fun doFrame(frameTimeNanos: Long) {
            if (!scheduled) return
            choreographer.postFrameCallback(this)
            if (!pacer.shouldRender(frameTimeNanos, DISPLAY_FRAME_NANOS)) return
            draw(frameTimeNanos)
        }

        private fun draw(frameTimeNanos: Long) {
            if (renderer != 0L && !safeMode) {
                val t = (frameTimeNanos / 1_000_000L) % 6000 / 6000f
                val rgb = Color.HSVToColor(floatArrayOf(t * 360f, 0.5f, 0.35f))
                frameCount++
                if (!NativeBridge.engineFrame(renderer, Color.red(rgb) / 255f, Color.green(rgb) / 255f, Color.blue(rgb) / 255f)) {
                    Log.w(TAG, "RHI frame failed, closing the renderer")
                    closeRenderer()
                }
                countFps(frameTimeNanos)
                return
            }
            if (!safeMode && packageBitmap != null) {
                // The packaged scene owns the Canvas path: draw it once and stop the frame loop.
                drawPackageFrame()
                stop()
                return
            }
            val holder = surfaceHolder
            val canvas: Canvas = try { holder.lockCanvas() } catch (e: Exception) { null } ?: return
            try {
                if (safeMode) { // breaker tripped: static safe background, no animation
                    canvas.drawColor(Color.DKGRAY)
                    canvas.drawText("Lumora safe mode", 24f, 64f, paint)
                    return
                }
                if (packageBytes != null) {
                    // A package is bundled but has no good frame: its first render is in flight or
                    // a render failed (the failure is logged on the worker). Show the static safe
                    // screen, never the animated demo; a failed re-render with a last good frame
                    // takes the package branch above and keeps that frame instead.
                    canvas.drawColor(Color.DKGRAY)
                    canvas.drawText("Lumora safe mode", 24f, 64f, paint)
                    stop()
                    return
                }
                // No package bundled: the animated demo is the fallback content.
                val t = (frameTimeNanos / 1_000_000L) % 6000 / 6000f
                canvas.drawColor(Color.HSVToColor(floatArrayOf(t * 360f, 0.5f, 0.35f)))
                val w = canvas.width.toFloat()
                val h = canvas.height.toFloat()
                paint.color = Color.WHITE
                canvas.drawCircle(w * t, h / 2f, h * 0.06f, paint)
                frameCount++
                countFps(frameTimeNanos)
                canvas.drawText("Lumora fps $fps frame $frameCount", 24f, 64f, paint)
            } finally {
                holder.unlockCanvasAndPost(canvas)
            }
        }
    }

    companion object {
        private const val TAG = "LumoraEngine"
        const val TARGET_FPS = 30
        private const val DISPLAY_FRAME_NANOS = 16_666_667L
        // Bundled sample package (byte copy of samples/aurora.lumora, checked by a host test).
        private const val PACKAGE_ASSET = "aurora.lumora"
        // Rendered buffer cap: 12.5 ms on a measured Linux host; phone times are estimates.
        private const val PACKAGE_RENDER_MAX_W = 256
        private const val PACKAGE_RENDER_MAX_H = 568
        private const val PARALLAX_SHIFT_PX = 16f
    }
}
