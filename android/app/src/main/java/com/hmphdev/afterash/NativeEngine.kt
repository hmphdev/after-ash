package com.hmphdev.afterash

object NativeEngine {
    init {
        System.loadLibrary("afterash")
    }

    external fun nativeInit(w: Int, h: Int, seed: Int): Boolean
    external fun nativeStep(dtSec: Float, moveX: Float, moveZ: Float, lampOn: Boolean, ridgeMode: Boolean)
    external fun nativeRender()
    external fun nativeResize(w: Int, h: Int, targetHeight: Int): Int
    external fun nativeShutdown()
}
