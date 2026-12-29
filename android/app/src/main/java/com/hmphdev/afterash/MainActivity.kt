package com.hmphdev.afterash

import android.app.Activity
import android.content.pm.ActivityInfo
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.view.WindowManager
import android.widget.Button
import android.widget.FrameLayout
import android.widget.LinearLayout
import android.widget.TextView

class MainActivity : Activity() {

    private lateinit var glView: AfterAshView
    private val input = InputState().apply { lampOn = true }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        requestedOrientation = ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
        window.setFlags(
            WindowManager.LayoutParams.FLAG_FULLSCREEN,
            WindowManager.LayoutParams.FLAG_FULLSCREEN
        )

        val root = FrameLayout(this)
        val status = TextView(this).apply {
            text = "AFTER ASH"
            textSize = 14f
            setTextColor(0xE6FFFFFF.toInt())
            setBackgroundColor(0x66000000)
            setPadding(18, 10, 18, 10)
        }

        glView = AfterAshView(this, input) { text ->
            runOnUiThread { status.text = text }
        }
        root.addView(glView, FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.MATCH_PARENT
        ))

        val joystick = JoystickOverlay(this, input)
        root.addView(joystick, FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.MATCH_PARENT,
            FrameLayout.LayoutParams.MATCH_PARENT
        ))

        root.addView(status, FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP or Gravity.START
        ).apply {
            topMargin = 24
            leftMargin = 24
        })

        val lampButton = makeButton("LAMP: ON")
        val sceneButton = makeButton("SCENE: COURTYARD")
        lampButton.setOnClickListener {
            input.lampOn = !input.lampOn
            lampButton.text = if (input.lampOn) "LAMP: ON" else "LAMP: OFF"
        }
        sceneButton.setOnClickListener {
            input.ridgeMode = !input.ridgeMode
            /* 4:5 portrait ridge matches the Instagram game look; courtyard
               stays 16:9 landscape. Resize the fixed-size GLES surface so the
               FBO and display aspect stay 1:1. */
            requestedOrientation = if (input.ridgeMode)
                ActivityInfo.SCREEN_ORIENTATION_PORTRAIT
            else ActivityInfo.SCREEN_ORIENTATION_LANDSCAPE
            if (input.ridgeMode) input.lampOn = true
            glView.applyFixedSize()
            sceneButton.text = if (input.ridgeMode) "SCENE: RIDGE" else "SCENE: COURTYARD"
            lampButton.text = if (input.lampOn) "LAMP: ON" else "LAMP: OFF"
            status.text = if (input.ridgeMode) "RIDGE" else "COURTYARD"
        }

        val buttons = LinearLayout(this).apply {
            orientation = LinearLayout.VERTICAL
            gravity = Gravity.END
            addView(sceneButton)
            addView(lampButton, LinearLayout.LayoutParams(
                LinearLayout.LayoutParams.WRAP_CONTENT,
                LinearLayout.LayoutParams.WRAP_CONTENT
            ).apply { topMargin = 14 })
        }
        root.addView(buttons, FrameLayout.LayoutParams(
            FrameLayout.LayoutParams.WRAP_CONTENT,
            FrameLayout.LayoutParams.WRAP_CONTENT,
            Gravity.TOP or Gravity.END
        ).apply {
            topMargin = 24
            rightMargin = 24
        })

        setContentView(root)
    }

    private fun makeButton(label: String): Button = Button(this).apply {
        text = label
        textSize = 14f
        isAllCaps = false
        setTextColor(0xFFFFFFFF.toInt())
        setBackgroundColor(0xB8333333.toInt())
        setPadding(24, 16, 24, 16)
    }

    override fun onWindowFocusChanged(hasFocus: Boolean) {
        super.onWindowFocusChanged(hasFocus)
        if (hasFocus) {
            @Suppress("DEPRECATION")
            window.decorView.systemUiVisibility = (
                View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                    or View.SYSTEM_UI_FLAG_FULLSCREEN
                    or View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                    or View.SYSTEM_UI_FLAG_LAYOUT_STABLE
                    or View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                    or View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                )
        }
    }

    override fun onPause() {
        super.onPause()
        glView.onPause()
    }

    override fun onResume() {
        super.onResume()
        glView.onResume()
    }

    override fun onDestroy() {
        glView.queueEvent { NativeEngine.nativeShutdown() }
        super.onDestroy()
    }
}
