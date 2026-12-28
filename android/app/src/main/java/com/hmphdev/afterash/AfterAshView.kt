package com.hmphdev.afterash

import android.content.Context
import android.graphics.Canvas
import android.graphics.Paint
import android.opengl.GLSurfaceView
import android.view.MotionEvent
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
        }

        override fun onSurfaceChanged(gl: GL10?, w: Int, h: Int) {
            if (w > 0 && h > 0) NativeEngine.nativeResize(w, h)
        }

        override fun onDrawFrame(gl: GL10?) {
            val now = System.nanoTime()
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
        }
    }

    init {
        setEGLContextClientVersion(3)
        setEGLConfigChooser(8, 8, 8, 8, 24, 8)
        setRenderer(EngineRenderer())
        renderMode = RENDERMODE_CONTINUOUSLY
        keepScreenOn = true
    }
}
