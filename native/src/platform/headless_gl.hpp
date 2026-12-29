#pragma once
#include "core/image.hpp"

namespace aa {

/* Windowless EGL surfaceless context + offscreen FBO.
   Why: the whole point of the native port is checking frames as PNGs
   without a display server or a browser. Mesa here, Adreno on-device.
   Usage: create(w,h) once, render into FBO, capture() -> Image (already
   flipped so row 0 is top). destroy() frees everything. */
struct HeadlessGL {
  void* display = nullptr;   /* EGLDisplay */
  void* context = nullptr;   /* EGLContext */
  unsigned fbo = 0, colorTex = 0, depthTex = 0;
#ifdef __ANDROID__
  unsigned depthRb = 0; /* renderbuffer depth (AO off: cheaper on tiler) */
#endif
  int width = 0, height = 0;
  bool create(int w, int h);
  void destroy();
  void resize(int w, int h);
#ifdef __ANDROID__
  /* Android: display/context record GLSurfaceView's CURRENT EGL objects (borrowed),
     not owned; bind() only binds the FBO. Desktop: own surfaceless EGL context. */
#endif
  void bind() const;         /* make current + bind FBO */
  Image capture() const;     /* glReadPixels -> top-origin RGBA Image */
  bool ok() const { return context!=nullptr; }
};

} // namespace aa
