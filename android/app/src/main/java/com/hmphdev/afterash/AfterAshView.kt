package com.hmphdev.afterash

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.opengl.GLSurfaceView
import android.os.Build
import android.os.Handler
import android.os.HandlerThread
import android.os.PerformanceHintManager
import android.os.Process
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.View
import javax.microedition.khronos.egl.EGL10
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.egl.EGLDisplay
import javax.microedition.khronos.opengles.GL10
import kotlin.math.hypot
import kotlin.math.min

/** Shared touch/button state polled by the GL render thread. */
class InputState {
    @Volatile var moveX = 0f     // +right (camera-relative strafe)
    @Volatile var moveZ = 0f     // +away from camera
    @Volatile var lampOn = true
    @Volatile var ridgeMode = false
}

/** Dynamic joystick in the left half of the screen; draws its own base and knob. */
class JoystickOverlay(
    context: Context,
    private val input: InputState
) : View(context) {

    private val radius = 96f * resources.displayMetrics.density
    private val basePaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0x66FFFFFF
        style = Paint.Style.STROKE
        strokeWidth = 3f * resources.displayMetrics.density
    }
    private val knobPaint = Paint(Paint.ANTI_ALIAS_FLAG).apply {
        color = 0xAAFFFFFF.toInt()
        style = Paint.Style.FILL
    }

    private var activePointer = -1
    private var baseX = 0f
    private var baseY = 0f
    private var knobX = 0f
    private var knobY = 0f

    init {
        setWillNotDraw(false)
    }

    override fun onTouchEvent(e: MotionEvent): Boolean {
        when (e.actionMasked) {
            MotionEvent.ACTION_DOWN -> {
                if (activePointer != -1 || e.x > width * 0.55f) return false
                activePointer = e.getPointerId(e.actionIndex)
                baseX = e.x
                baseY = e.y
                updateKnob(e.x, e.y)
                return true
            }
            MotionEvent.ACTION_POINTER_DOWN -> {
                if (activePointer != -1 || e.x > width * 0.55f) return false
                activePointer = e.getPointerId(e.actionIndex)
                baseX = e.x
                baseY = e.y
                updateKnob(e.x, e.y)
                return true
            }
            MotionEvent.ACTION_MOVE -> {
                if (activePointer == -1) return false
                for (i in 0 until e.pointerCount) {
                    if (e.getPointerId(i) == activePointer) {
                        updateKnob(e.getX(i), e.getY(i))
                        break
                    }
                }
                return true
            }
            MotionEvent.ACTION_UP, MotionEvent.ACTION_CANCEL -> {
                if (e.getPointerId(e.actionIndex) != activePointer) return false
                activePointer = -1
                input.moveX = 0f
                input.moveZ = 0f
                invalidate()
                return true
            }
        }
        return false
    }

    private fun updateKnob(x: Float, y: Float) {
        val dx = x - baseX
        val dy = y - baseY
        val d = hypot(dx, dy)
        val s = if (d > radius) radius / d else 1f
        knobX = baseX + dx * s
        knobY = baseY + dy * s
        input.moveX = (knobX - baseX) / radius
        input.moveZ = -(knobY - baseY) / radius // drag up = walk forward
        invalidate()
    }

    override fun onDraw(c: Canvas) {
        if (activePointer == -1) return
        c.drawCircle(baseX, baseY, radius, basePaint)
        c.drawCircle(knobX, knobY, radius * 0.34f, knobPaint)
    }
}

/** GLES3 surface running the headless lookdev World on its render thread. */
class AfterAshView(
    context: Context,
    private val input: InputState,
    private val onStatus: (String) -> Unit
) : GLSurfaceView(context) {

    /* 60 Hz frame pacing: request exactly one render per ~16.6 ms vsync
       interval instead of letting RENDERMODE_CONTINUOUSLY spin redundant
       frames within a single refresh. No artificial FPS cap below 60 —
       when a frame is slower than 16.6 ms the next one is requested at once. */
    companion object {
        private const val FRAME_INTERVAL_NANOS = 16_600_000L
        private const val HINT_TARGET_NANOS = 16_666_667L
        /* Must match AA_FBO_W / AA_FBO_H in android_entry.cpp: courtyard is
           fixed to 400x225 (16:9), ridge to 400x500 (4:5 portrait, Instagram
           look), so SurfaceFlinger upscales in hardware instead of the GPU
           blit writing millions of pixels. */
        private const val DEFAULT_FBO_W = 400
        private const val MIN_FBO_W = 320
        private const val MAX_FBO_W = 1024
    }

    /* Loosely typed for minSdk 26; PerformanceHintManager.Session requires API 31. */
    private var hint: Any? = null

    @Volatile private var pumpRunning = false
    @Volatile private var pumpHandler: Handler? = null
    private var pumpThread: HandlerThread? = null
    private val pump = Runnable {
        if (pumpRunning) requestRender()
    }

    private fun startPump() {
        if (pumpRunning && pumpHandler != null) return
        stopPump()
        pumpRunning = true
        val thread = HandlerThread("AfterAshFramePump").apply { start() }
        pumpThread = thread
        pumpHandler = Handler(thread.looper)
        pumpHandler?.post(pump)
    }

    private fun stopPump() {
        pumpRunning = false
        pumpHandler?.removeCallbacksAndMessages(null)
        pumpHandler = null
        pumpThread?.quitSafely()
        pumpThread = null
    }

    /** Best-effort mirror of `getprop debug.afterash.fbo_w`; falls back to
        DEFAULT_FBO_W if hidden-API reflection is restricted. */
    private fun fboWidthFromProp(): Int {
        val value = runCatching {
            val cls = Class.forName("android.os.SystemProperties")
            val get = cls.getMethod("get", String::class.java, String::class.java)
            get.invoke(null, "debug.afterash.fbo_w", "") as? String
        }.getOrNull()
        return value?.toIntOrNull()?.coerceIn(MIN_FBO_W, MAX_FBO_W) ?: DEFAULT_FBO_W
    }

    /** UI thread only: resize the GLES surface to the exact FBO grid
        (16:9 courtyard, 4:5 portrait ridge). */
    fun applyFixedSize() {
        val w = fboWidthFromProp()
        val h = if (input.ridgeMode) w * 5 / 4 else w * 9 / 16
        val frame = holder.surfaceFrame
        if (frame.width() != w || frame.height() != h) {
            holder.setFixedSize(w, h)
        }
    }

    private fun closeHintSession() {
        if (Build.VERSION.SDK_INT >= 31) {
            (hint as? PerformanceHintManager.Session)?.let { runCatching { it.close() } }
            hint = null
        }
    }

    private inner class EngineRenderer : GLSurfaceView.Renderer {
        private var ready = false
        private var lastNanos = System.nanoTime()
        private var frames = 0
        private var accNanos = 0L
        private var propTick = 0
        private var lastPropW = DEFAULT_FBO_W
        private var lastRidge = false

        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            /* The render thread is the frame: display priority keeps it on a
               fast core (SD665 has only two fast cores). */
            runCatching { Process.setThreadPriority(Process.THREAD_PRIORITY_DISPLAY) }
            closeHintSession()
            if (Build.VERSION.SDK_INT >= 31) {
                hint = runCatching {
                    context.getSystemService(PerformanceHintManager::class.java)
                        ?.createHintSession(intArrayOf(Process.myTid()), HINT_TARGET_NANOS)
                }.getOrNull()
            }
            /* Use the actual (fixed-size) surface, not the full-screen View
               bounds; onSurfaceChanged immediately follows with the same size. */
            val frame = holder.surfaceFrame
            val w = frame.width().coerceAtLeast(1)
            val h = frame.height().coerceAtLeast(1)
            ready = NativeEngine.nativeInit(w, h, 12345)
            lastNanos = System.nanoTime()
            frames = 0
            accNanos = 0L
            lastPropW = fboWidthFromProp()
            lastRidge = input.ridgeMode
            startPump()
        }

        override fun onSurfaceChanged(gl: GL10?, w: Int, h: Int) {
            if (w > 0 && h > 0) NativeEngine.nativeResize(w, h)
        }

        override fun onDrawFrame(gl: GL10?) {
            val frameStart = System.nanoTime()
            val now = frameStart
            val elapsed = now - lastNanos
            lastNanos = now
            /* Pass true frame interval up to 0.25 s; time scaling lives in
               nativeStep so simulation speed never depends on frame rate. */
            val dt = min(elapsed / 1_000_000_000f, 0.25f)
            if (!ready) return

            NativeEngine.nativeStep(dt, input.moveX, input.moveZ, input.lampOn, input.ridgeMode)
            NativeEngine.nativeRender()

            frames++
            accNanos += elapsed
            if (accNanos >= 800_000_000L) {
                val fps = frames * 1_000_000_000f / accNanos.coerceAtLeast(1L)
                val scene = if (input.ridgeMode) "RIDGE" else "COURTYARD"
                val lamp = if (input.ridgeMode) " LAMP:${if (input.lampOn) "ON" else "OFF"}" else ""
                onStatus("%s%s  %.0f fps".format(scene, lamp, fps))
                frames = 0
                accNanos = 0L
            }
            /* Live `setprop debug.afterash.fbo_w` (checked ~2 Hz): nativeStep
               already resized the FBO; mirror it to the surface on UI thread. */
            if (++propTick >= 30) {
                propTick = 0
                val propW = fboWidthFromProp()
                if (propW != lastPropW || input.ridgeMode != lastRidge) {
                    lastPropW = propW
                    lastRidge = input.ridgeMode
                    post { applyFixedSize() }
                }
            }
            /* Schedule the next vsync: subtract this frame's work so pacing
               stays at 60 Hz without queuing duplicate renders. */
            val frameNanos = System.nanoTime() - frameStart
            val waitMs = ((FRAME_INTERVAL_NANOS - frameNanos) / 1_000_000L).coerceAtLeast(0L)
            pumpHandler?.postDelayed(pump, waitMs)
            if (Build.VERSION.SDK_INT >= 31) {
                (hint as? PerformanceHintManager.Session)?.let { s ->
                    runCatching { s.reportActualWorkDuration(frameNanos.coerceAtLeast(1L)) }
                }
            }
        }
    }

    /** Explicit 0x MSAA RGBA8888 + 16-bit depth, 0 stencil; 5/6/5 fallback.
        Scene depth/stencil lives in the World FBO, so the default EGL surface
        needs neither stencil nor 24-bit depth. */
    private class SurfaceConfigChooser : GLSurfaceView.EGLConfigChooser {
        override fun chooseConfig(egl: EGL10, display: EGLDisplay): EGLConfig {
            val es3 = 0x40 // EGL_OPENGL_ES3_BIT_KHR
            val attempts = listOf(
                intArrayOf(
                    EGL10.EGL_RED_SIZE, 8, EGL10.EGL_GREEN_SIZE, 8, EGL10.EGL_BLUE_SIZE, 8,
                    EGL10.EGL_ALPHA_SIZE, 8, EGL10.EGL_DEPTH_SIZE, 16, EGL10.EGL_STENCIL_SIZE, 0,
                    EGL10.EGL_SAMPLE_BUFFERS, 0, EGL10.EGL_SAMPLES, 0,
                    EGL10.EGL_RENDERABLE_TYPE, es3, EGL10.EGL_NONE
                ),
                intArrayOf(
                    EGL10.EGL_RED_SIZE, 5, EGL10.EGL_GREEN_SIZE, 6, EGL10.EGL_BLUE_SIZE, 5,
                    EGL10.EGL_DEPTH_SIZE, 16, EGL10.EGL_STENCIL_SIZE, 0,
                    EGL10.EGL_SAMPLE_BUFFERS, 0, EGL10.EGL_SAMPLES, 0,
                    EGL10.EGL_RENDERABLE_TYPE, es3, EGL10.EGL_NONE
                )
            )
            for (attr in attempts) {
                val configs = arrayOfNulls<EGLConfig>(1)
                val count = IntArray(1)
                if (egl.eglChooseConfig(display, attr, configs, configs.size, count) && count[0] > 0) {
                    return configs[0]!!
                }
            }
            throw IllegalStateException("No OpenGL ES 3 config available")
        }
    }

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(SurfaceConfigChooser())
        setRenderer(EngineRenderer())
        renderMode = RENDERMODE_WHEN_DIRTY
        keepScreenOn = true
        /* Lock the GLES buffer to the FBO grid before the first surface is
           created, so it is never allocated at full 2340x1080. */
        applyFixedSize()
        /* GLSurfaceView.surfaceDestroyed is final, so hook surface teardown
           via a second SurfaceHolder callback (runs after GLSurfaceView's own).
           nativeShutdown must execute on the GL thread while its EGL context
           is still current, hence queueEvent. */
        holder.addCallback(object : SurfaceHolder.Callback2 {
            override fun surfaceCreated(holder: SurfaceHolder) {
                /* Re-check after surface recreation (e.g. fixed-size prop change). */
                post { applyFixedSize() }
            }
            override fun surfaceChanged(holder: SurfaceHolder, format: Int, w: Int, h: Int) = Unit
            override fun surfaceRedrawNeeded(holder: SurfaceHolder) = Unit
            override fun surfaceRedrawNeededAsync(holder: SurfaceHolder, finishDrawing: Runnable) {
                finishDrawing.run()
            }
            override fun surfaceDestroyed(holder: SurfaceHolder) {
                stopPump()
                closeHintSession()
                queueEvent { NativeEngine.nativeShutdown() }
            }
        })
    }

    override fun onSizeChanged(w: Int, h: Int, oldw: Int, oldh: Int) {
        super.onSizeChanged(w, h, oldw, oldh)
        applyFixedSize()
    }

    override fun onPause() {
        stopPump()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        applyFixedSize()
        startPump()
    }

    override fun onDetachedFromWindow() {
        stopPump()
        closeHintSession()
        super.onDetachedFromWindow()
    }
}
