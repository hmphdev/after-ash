package com.hmphdev.afterash

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.opengl.GLSurfaceView
import android.os.Handler
import android.os.HandlerThread
import android.view.MotionEvent
import android.view.SurfaceHolder
import android.view.View
import javax.microedition.khronos.egl.EGLConfig
import javax.microedition.khronos.opengles.GL10
import kotlin.math.hypot
import kotlin.math.min

/** Shared touch/button state polled by the GL render thread. */
class InputState {
    @Volatile var moveX = 0f     // +right (camera-relative strafe)
    @Volatile var moveZ = 0f     // +away from camera
    @Volatile var lampOn = false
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
    }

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

    private inner class EngineRenderer : GLSurfaceView.Renderer {
        private var ready = false
        private var lastNanos = System.nanoTime()
        private var frames = 0
        private var accNanos = 0L

        override fun onSurfaceCreated(gl: GL10?, config: EGLConfig?) {
            val w = width.coerceAtLeast(1)
            val h = height.coerceAtLeast(1)
            ready = NativeEngine.nativeInit(w, h, 12345)
            lastNanos = System.nanoTime()
            frames = 0
            accNanos = 0L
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
            val dt = min(elapsed / 1_000_000_000f, 0.05f)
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
            /* Schedule the next vsync: subtract this frame's work so pacing
               stays at 60 Hz without queuing duplicate renders. */
            val frameNanos = System.nanoTime() - frameStart
            val waitMs = ((FRAME_INTERVAL_NANOS - frameNanos) / 1_000_000L).coerceAtLeast(0L)
            pumpHandler?.postDelayed(pump, waitMs)
        }
    }

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 24, 8)
        setRenderer(EngineRenderer())
        renderMode = RENDERMODE_WHEN_DIRTY
        keepScreenOn = true
        /* GLSurfaceView.surfaceDestroyed is final, so hook surface teardown
           via a second SurfaceHolder callback (runs after GLSurfaceView's own).
           nativeShutdown must execute on the GL thread while its EGL context
           is still current, hence queueEvent. */
        holder.addCallback(object : SurfaceHolder.Callback2 {
            override fun surfaceCreated(holder: SurfaceHolder) = Unit
            override fun surfaceChanged(holder: SurfaceHolder, format: Int, w: Int, h: Int) = Unit
            override fun surfaceRedrawNeeded(holder: SurfaceHolder) = Unit
            override fun surfaceRedrawNeededAsync(holder: SurfaceHolder, finishDrawing: Runnable) {
                finishDrawing.run()
            }
            override fun surfaceDestroyed(holder: SurfaceHolder) {
                stopPump()
                queueEvent { NativeEngine.nativeShutdown() }
            }
        })
    }

    override fun onPause() {
        stopPump()
        super.onPause()
    }

    override fun onResume() {
        super.onResume()
        startPump()
    }

    override fun onDetachedFromWindow() {
        stopPump()
        super.onDetachedFromWindow()
    }
}
