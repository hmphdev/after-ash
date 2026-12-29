#include "platform/headless_gl.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>

#include <cstring>
#include <vector>
#ifdef __ANDROID__
#include <cstdlib>
extern "C" int __system_property_get(const char*, char*);
#endif

#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif

namespace aa {
namespace {

#ifndef __ANDROID__
EGLDisplay acquireDisplay() {
  EGLDisplay dpy = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,
                                         EGL_DEFAULT_DISPLAY, nullptr);
  if (dpy == EGL_NO_DISPLAY)
    dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  return dpy;
}

bool makeCurrentSurfaceless(EGLDisplay dpy, EGLContext ctx) {
  if (dpy == EGL_NO_DISPLAY || ctx == EGL_NO_CONTEXT) return false;
  return eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx) == EGL_TRUE;
}
#else
/* On Android GLSurfaceView already owns the EGL context and makes it current
   on its render thread. Never call eglMakeCurrent with EGL_NO_SURFACE. */
bool makeCurrentSurfaceless(EGLDisplay, EGLContext ctx) {
  return ctx != EGL_NO_CONTEXT && eglGetCurrentContext() == ctx;
}
#endif

#ifdef __ANDROID__
bool aoEnabledProp() {
  char buf[32] = {};
  if (__system_property_get("debug.afterash.ao", buf) > 0) {
    char* end = nullptr;
    float v = std::strtof(buf, &end);
    if (end && end != buf && *end == '\0' && v > 0.f) return true;
  }
  return false;
}
#endif

/* Caller must have a context current. Zeroes the fields it deletes. */
void deleteAttachments(unsigned& fbo, unsigned& color, unsigned& depth
#ifdef __ANDROID__
                       , unsigned& depthRb
#endif
                      ) {
  if (fbo)   { glDeleteFramebuffers(1, &fbo);   fbo = 0; }
  if (color) { glDeleteTextures(1, &color);     color = 0; }
  if (depth) { glDeleteTextures(1, &depth);     depth = 0; }
#ifdef __ANDROID__
  if (depthRb) { glDeleteRenderbuffers(1, &depthRb); depthRb = 0; }
#endif
}

/* Caller must have a context current. Binds the new FBO on success;
   on failure everything created here is freed and fields stay 0. */
bool buildAttachments(unsigned& fbo, unsigned& color, unsigned& depth,
                      int w, int h
#ifdef __ANDROID__
                      , unsigned& depthRb, bool useRenderbuffer
#endif
                      ) {
  fbo = color = depth = 0;
  glGenFramebuffers(1, &fbo);
  if (!fbo) return false;
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);

  glGenTextures(1, &color);
  if (!color) {
#ifdef __ANDROID__
    deleteAttachments(fbo, color, depth, depthRb);
#else
    deleteAttachments(fbo, color, depth);
#endif
    return false;
  }
  glBindTexture(GL_TEXTURE_2D, color);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                         GL_TEXTURE_2D, color, 0);

#ifdef __ANDROID__
  if (useRenderbuffer) {
    /* w15-perf: packed depth/stencil renderbuffer is the fastest attachment
       on Adreno's tiler when GTAO is off (no depth texture resolve). */
    glGenRenderbuffers(1, &depthRb);
    if (!depthRb) { deleteAttachments(fbo, color, depth, depthRb); return false; }
    glBindRenderbuffer(GL_RENDERBUFFER, depthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER, depthRb);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
  } else
#endif
  {
    glGenTextures(1, &depth);
    if (!depth) {
#ifdef __ANDROID__
      deleteAttachments(fbo, color, depth, depthRb);
#else
      deleteAttachments(fbo, color, depth);
#endif
      return false;
    }
    glBindTexture(GL_TEXTURE_2D, depth);
    /* w14-wire: plain DEPTH_COMPONENT24 texture (instead of packed
       DEPTH24_STENCIL8) so the half-res GTAO pass can sample depth as .r
       without any stencil component or format conversion. */
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, w, h, 0,
                 GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                           GL_TEXTURE_2D, depth, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
  }

  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
#ifdef __ANDROID__
    deleteAttachments(fbo, color, depth, depthRb);
#else
    deleteAttachments(fbo, color, depth);
#endif
    return false;
  }
  return true;
}

} // namespace

bool HeadlessGL::create(int w, int h) {
#ifdef __ANDROID__
  if (w <= 0 || h <= 0) return false;
  if (fbo || colorTex || depthTex || depthRb) destroy();
  /* Reuse the current GLSurfaceView context/display; create no EGL objects. */
  EGLContext ctx = eglGetCurrentContext();
  EGLDisplay dpy = eglGetCurrentDisplay();
  if (ctx == EGL_NO_CONTEXT || dpy == EGL_NO_DISPLAY) return false;
  display = dpy;
  context = ctx;
  width = w;
  height = h;
  if (!buildAttachments(fbo, colorTex, depthTex, w, h, depthRb, !aoEnabledProp())) {
    destroy();
    return false;
  }
  return true;
#else
  if (w <= 0 || h <= 0) return false;
  if (context || display) destroy();

  EGLDisplay dpy = acquireDisplay();
  if (dpy == EGL_NO_DISPLAY) return false;
  display = dpy;

  EGLint major = 0, minor = 0;
  if (eglInitialize(dpy, &major, &minor) != EGL_TRUE) {
    eglTerminate(dpy);
    display = nullptr;
    return false;
  }
  if (eglBindAPI(EGL_OPENGL_ES_API) != EGL_TRUE) { destroy(); return false; }

  static const EGLint cfgAttribs[] = {
    EGL_SURFACE_TYPE,       EGL_PBUFFER_BIT,
    EGL_RENDERABLE_TYPE,    EGL_OPENGL_ES2_BIT | EGL_OPENGL_ES3_BIT,
    EGL_RED_SIZE,           8,
    EGL_GREEN_SIZE,         8,
    EGL_BLUE_SIZE,          8,
    EGL_ALPHA_SIZE,         8,
    EGL_DEPTH_SIZE,         24,
    EGL_STENCIL_SIZE,       8,
    EGL_NONE
  };
  EGLConfig config = nullptr;
  EGLint numConfigs = 0;
  if (eglChooseConfig(dpy, cfgAttribs, &config, 1, &numConfigs) != EGL_TRUE ||
      numConfigs <= 0) {
    destroy();
    return false;
  }

  static const EGLint ctxAttribs3[] = { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_NONE };
  static const EGLint ctxAttribs2[] = { EGL_CONTEXT_MAJOR_VERSION, 2, EGL_NONE };
  EGLContext ctx = eglCreateContext(dpy, config, EGL_NO_CONTEXT, ctxAttribs3);
  if (ctx == EGL_NO_CONTEXT)
    ctx = eglCreateContext(dpy, config, EGL_NO_CONTEXT, ctxAttribs2);
  if (ctx == EGL_NO_CONTEXT) { destroy(); return false; }
  context = ctx;

  if (!makeCurrentSurfaceless(dpy, ctx)) { destroy(); return false; }

  width = w;
  height = h;
  if (!buildAttachments(fbo, colorTex, depthTex, w, h)) {
    destroy();
    return false;
  }
  return true;
#endif
}

void HeadlessGL::destroy() {
#ifdef __ANDROID__
  /* Delete FBO attachments only; GLSurfaceView owns the EGL context. */
  deleteAttachments(fbo, colorTex, depthTex, depthRb);
  display = nullptr;
  context = nullptr;
  width = height = 0;
#else
  EGLDisplay dpy = (EGLDisplay)display;
  EGLContext ctx = (EGLContext)context;
  if (dpy != EGL_NO_DISPLAY && ctx != EGL_NO_CONTEXT) {
    if (eglGetCurrentContext() != ctx)
      makeCurrentSurfaceless(dpy, ctx); /* best effort, re-checked below */
    if (eglGetCurrentContext() == ctx)
      deleteAttachments(fbo, colorTex, depthTex);
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(dpy, ctx);
  }
  if (dpy != EGL_NO_DISPLAY)
    eglTerminate(dpy);
  display = nullptr;
  context = nullptr;
  fbo = colorTex = depthTex = 0;
  width = height = 0;
#endif
}

void HeadlessGL::resize(int w, int h) {
#ifdef __ANDROID__
  if (context == EGL_NO_CONTEXT || w <= 0 || h <= 0) return;
  if (w == width && h == height && fbo) return;
  deleteAttachments(fbo, colorTex, depthTex, depthRb);
  width = w;
  height = h;
  buildAttachments(fbo, colorTex, depthTex, w, h, depthRb, !aoEnabledProp());
#else
  if (!context || w <= 0 || h <= 0) return;
  if (w == width && h == height) return;
  if (!makeCurrentSurfaceless((EGLDisplay)display, (EGLContext)context))
    return;
  deleteAttachments(fbo, colorTex, depthTex);
  width = w;
  height = h;
  /* On failure fbo stays 0 and bind()/capture() become safe no-ops. */
  buildAttachments(fbo, colorTex, depthTex, w, h);
#endif
}

void HeadlessGL::bind() const {
#ifdef __ANDROID__
  /* Context is already current on GLSurfaceView's render thread. */
  if (fbo) glBindFramebuffer(GL_FRAMEBUFFER, fbo);
#else
  EGLContext ctx = (EGLContext)context;
  if (ctx == EGL_NO_CONTEXT) return;
  if (eglMakeCurrent((EGLDisplay)display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                     ctx) == EGL_TRUE)
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
#endif
}

Image HeadlessGL::capture() const {
  Image img;
  EGLContext ctx = (EGLContext)context;
  if (ctx == EGL_NO_CONTEXT || width <= 0 || height <= 0 || !fbo)
    return img;

  if (eglGetCurrentContext() != ctx &&
      !makeCurrentSurfaceless((EGLDisplay)display, ctx))
    return img;

  glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
  while (glGetError() != GL_NO_ERROR) { /* drain stale errors */ }

  img.resize(width, height);
  glPixelStorei(GL_PACK_ALIGNMENT, 4);
  glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE,
               img.rgba.data());
  if (glGetError() != GL_NO_ERROR) return Image{};

  /* GL row 0 is the bottom; Image row 0 is the top. Flip in place. */
  const size_t rowBytes = (size_t)width * 4;
  std::vector<uint8_t> tmp(rowBytes);
  for (int y = 0; y < height / 2; y++) {
    uint8_t* a = &img.rgba[(size_t)y * rowBytes];
    uint8_t* b = &img.rgba[(size_t)(height - 1 - y) * rowBytes];
    std::memcpy(tmp.data(), a, rowBytes);
    std::memcpy(a, b, rowBytes);
    std::memcpy(b, tmp.data(), rowBytes);
  }
  return img;
}

} // namespace aa
