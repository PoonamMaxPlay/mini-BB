package com.cleancam.test.cleancam_test

import android.content.Context
import android.view.Surface
import android.view.SurfaceHolder
import android.view.SurfaceView
import android.view.View
import io.flutter.plugin.platform.PlatformView

class CleanCamView(context: Context) : PlatformView, SurfaceHolder.Callback {
    private val surfaceView: SurfaceView = SurfaceView(context)

    init {
        android.util.Log.d("CleanCamView", "init")
        surfaceView.holder.addCallback(this)
    }

    override fun getView(): View = surfaceView

    override fun dispose() {
        android.util.Log.d("CleanCamView", "dispose")
        stopNativeCamera()
    }

    private var isCameraStarted = false

    override fun surfaceCreated(holder: SurfaceHolder) {
        val rect = holder.surfaceFrame
        android.util.Log.d("CleanCamView", "surfaceCreated: ${rect.width()}x${rect.height()}")
    }

    override fun surfaceChanged(holder: SurfaceHolder, format: Int, width: Int, height: Int) {
        android.util.Log.d("CleanCamView", "surfaceChanged: ${width}x${height}")
        if (!isCameraStarted) {
            startNativeCamera(holder.surface)
            isCameraStarted = true
        }
    }
    
    override fun surfaceDestroyed(holder: SurfaceHolder) {
        stopNativeCamera()
        isCameraStarted = false
    }

    // Native bridge methods
    private external fun startNativeCamera(surface: Surface)
    private external fun stopNativeCamera()

    companion object {
        init {
            try {
                android.util.Log.d("CleanCamView", "Loading libcleancam.so...")
                System.loadLibrary("cleancam")
                android.util.Log.d("CleanCamView", "libcleancam.so loaded successfully")
            } catch (e: Exception) {
                android.util.Log.e("CleanCamView", "Failed to load libcleancam.so: ${e.message}")
            }
        }
    }
}
