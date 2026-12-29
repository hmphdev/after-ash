/* JNI bridge for com.hmphdev.afterash.NativeEngine.
   All calls happen on GLSurfaceView's render thread, where an EGL GLES3 context
   is already current. World renders into HeadlessGL's offscreen FBO at the same
   grid size as the fixed-size EGL surface; nativeRender blits that texture to
   the default framebuffer and SurfaceFlinger scales it to the display. */
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <jni.h>
#if __has_include(<android/asset_manager_jni.h>)
#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#define AA_HAS_ASSET_MANAGER 1
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <string>
#if __has_include(<sys/system_properties.h>)
#include <sys/system_properties.h>
#else
/* Host-side syntax-check stubs may omit the NDK property header. */
extern "C" int __system_property_get(const char*, char*);
#endif

#include "game/world.hpp"

#define AA_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "AfterAsh", __VA_ARGS__)
#define AA_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "AfterAsh", __VA_ARGS__)

/* Mobile quality tier: render an offscreen grid that matches the EGL surface
   size (AfterAshView.kt calls SurfaceHolder.setFixedSize with the same
   dimensions), so SurfaceFlinger upscales to the display in hardware for free.
   Default 400x225 courtyard (w15-perf: ~60 fps @Adreno 610 with fog+IBL+GTAO);
   the Instagram-look ridge uses 4:5 portrait 400x500 (height = w*5/4).
   Override width at runtime via `adb shell setprop debug.afterash.fbo_w 576`
   (clamp 320..1024). AfterAshView polls the same prop + ridgeMode and
   re-fixed-sizes the surface on the UI thread, so live changes stay 1:1
   with the FBO. */
constexpr int AA_FBO_W = 400;
constexpr int AA_FBO_H = 225;

namespace {

aa::World* g_world = nullptr;
uint64_t g_seed = 12345;
int g_viewW = AA_FBO_W, g_viewH = AA_FBO_H; /* actual EGL surface / blit viewport */
int g_fboW = AA_FBO_W, g_fboH = AA_FBO_H;   /* offscreen World FBO */

int fboWidthFromProp() {
  char buf[128] = {0};
  if (__system_property_get("debug.afterash.fbo_w", buf) > 0) {
    char* end = nullptr;
    long w = std::strtol(buf, &end, 10);
    if (end && end != buf && *end == '\0' && w >= 320 && w <= 1024)
      return (int)w;
  }
  return AA_FBO_W;
}

/* Optional global simulation-speed knob: `setprop debug.afterash.time_scale`
   (default 1.0 = real-time). World speed is frame-rate-independent via the
   wall-clock dt clamp; fire and particle FX rates are tuned separately in
   world.cpp (debug.afterash.fx_rate), never by slowing locomotion/camera. */
float timeScaleFromProp() {
  char buf[128] = {0};
  if (__system_property_get("debug.afterash.time_scale", buf) > 0) {
    char* end = nullptr;
    float s = std::strtof(buf, &end);
    if (end && end != buf && *end == '\0' && s >= 0.1f && s <= 2.0f)
      return s;
  }
  return 1.0f;
}

/* GPU-synchronising glFinish() is diagnostic only; gate it behind
   `adb shell setprop debug.afterash.profile 1` so production frames let the
   CPU and GPU overlap. */
bool profilingEnabled() {
  char buf[16] = {0};
  return __system_property_get("debug.afterash.profile", buf) > 0 &&
         buf[0] == '1' && buf[1] == '\0';
}

/* Ridge aspect (4:5 portrait) vs courtyard (16:9 landscape). */
int fboHeightFor(int w, bool ridge) {
  return ridge ? w * 5 / 4 : w * 9 / 16;
}

/* Re-read the property and apply a live FBO resize when it or ridge mode changed. */
bool refreshFboSize(bool ridge) {
  int w = fboWidthFromProp();
  int h = fboHeightFor(w, ridge);
  if (w == g_fboW && h == g_fboH) return false;
  g_fboW = w;
  g_fboH = h;
  if (g_world) {
    g_world->W = w;
    g_world->H = h;
    g_world->gl.resize(w, h);
  }
  AA_LOGI("FBO -> %dx%d ridge=%d", g_fboW, g_fboH, ridge ? 1 : 0);
  return true;
}

/* Fullscreen blit (engine FBO colorTex -> GLSurfaceView default framebuffer). */
EGLContext g_blitContext = EGL_NO_CONTEXT;
EGLContext g_worldContext = EGL_NO_CONTEXT;
GLuint g_blitProg = 0, g_blitVao = 0, g_blitVbo = 0, g_blitTexLoc = -1;

GLuint compileShader(GLenum type, const char* src) {
  GLuint sh = glCreateShader(type);
  glShaderSource(sh, 1, &src, nullptr);
  glCompileShader(sh);
  GLint ok = 0;
  glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[512];
    glGetShaderInfoLog(sh, sizeof(log), nullptr, log);
    AA_LOGE("blit shader compile failed: %s", log);
    glDeleteShader(sh);
    return 0;
  }
  return sh;
}

void resetBlit() {
  g_blitVbo = g_blitVao = g_blitProg = 0;
  g_blitTexLoc = -1;
  g_blitContext = EGL_NO_CONTEXT;
}

void destroyBlit() {
  if (eglGetCurrentContext() == g_blitContext) {
    if (g_blitVbo) glDeleteBuffers(1, &g_blitVbo);
    if (g_blitVao) glDeleteVertexArrays(1, &g_blitVao);
    if (g_blitProg) glDeleteProgram(g_blitProg);
  }
  resetBlit();
}

bool ensureBlit() {
  EGLContext cur = eglGetCurrentContext();
  if (g_blitProg && cur == g_blitContext) return true;
  /* A new GL context invalidates old object names: discard handles, do not
     call glDelete* on them in the wrong context. */
  if (g_blitProg) resetBlit();

  static const char* kVert =
      "#version 300 es\n"
      "in vec2 aPos;\n"
      "out vec2 vUv;\n"
      "void main(){ vUv = aPos * 0.5 + 0.5; gl_Position = vec4(aPos, 0.0, 1.0); }\n";
  static const char* kFrag =
      "#version 300 es\n"
      "precision highp float;\n"
      "in vec2 vUv;\n"
      "uniform sampler2D uTex;\n"
      "out vec4 fragColor;\n"
      "void main(){ fragColor = texture(uTex, vUv); }\n";

  GLuint vs = compileShader(GL_VERTEX_SHADER, kVert);
  GLuint fs = compileShader(GL_FRAGMENT_SHADER, kFrag);
  if (!vs || !fs) {
    if (vs) glDeleteShader(vs);
    if (fs) glDeleteShader(fs);
    return false;
  }
  g_blitProg = glCreateProgram();
  glAttachShader(g_blitProg, vs);
  glAttachShader(g_blitProg, fs);
  glLinkProgram(g_blitProg);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint ok = 0;
  glGetProgramiv(g_blitProg, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[512];
    glGetProgramInfoLog(g_blitProg, sizeof(log), nullptr, log);
    AA_LOGE("blit program link failed: %s", log);
    destroyBlit();
    return false;
  }
  g_blitTexLoc = glGetUniformLocation(g_blitProg, "uTex");

  glGenVertexArrays(1, &g_blitVao);
  glBindVertexArray(g_blitVao);
  glGenBuffers(1, &g_blitVbo);
  glBindBuffer(GL_ARRAY_BUFFER, g_blitVbo);
  static const float kTri[6] = {-1.f, -1.f, 3.f, -1.f, -1.f, 3.f};
  glBufferData(GL_ARRAY_BUFFER, sizeof(kTri), kTri, GL_STATIC_DRAW);
  GLint loc = glGetAttribLocation(g_blitProg, "aPos");
  glEnableVertexAttribArray(loc);
  glVertexAttribPointer(loc, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
  glBindVertexArray(0);
  g_blitContext = cur;
  return true;
}

bool initWorld(int w, int h, bool ridge) {
  g_viewW = std::max(1, w);
  g_viewH = std::max(1, h);
  refreshFboSize(ridge);
  EGLContext cur = eglGetCurrentContext();
  if (g_world) {
    /* Only delete GL objects if the owning context is still current. */
    if (g_worldContext == cur) g_world->shutdown();
    delete g_world;
    g_world = nullptr;
  }
  g_world = new aa::World();
  std::string err;
  if (!g_world->init(g_fboW, g_fboH, g_seed, &err, ridge)) {
    AA_LOGE("World::init failed: %s", err.c_str());
    delete g_world;
    g_world = nullptr;
    g_worldContext = EGL_NO_CONTEXT;
    return false;
  }
  g_worldContext = cur;
  AA_LOGI("World ready FBO %dx%d surface %dx%d seed=%llu ridge=%d timeScale=%.2f",
          g_fboW, g_fboH, g_viewW, g_viewH,
          (unsigned long long)g_seed, ridge ? 1 : 0, timeScaleFromProp());
  return true;
}

/* Resolve the APK's AssetManager via the current Application context so
   aa::generateProceduralTextures can read assets/textures/** from the APK
   without changing NativeEngine.kt's JNI signature. The global ref lives
   for the process lifetime. */
void attachBakedAssets(JNIEnv* env) {
#ifdef AA_HAS_ASSET_MANAGER
  static jobject gAssetObj = nullptr;
  if (gAssetObj) return;
  jclass at = env->FindClass("android/app/ActivityThread");
  if (!at) return;
  jmethodID cur = env->GetStaticMethodID(at, "currentApplication", "()Landroid/app/Application;");
  if (!cur) { env->DeleteLocalRef(at); return; }
  jobject app = env->CallStaticObjectMethod(at, cur);
  env->DeleteLocalRef(at);
  if (!app) return;
  jclass ctx = env->GetObjectClass(app);
  jmethodID getAssets = env->GetMethodID(ctx, "getAssets", "()Landroid/content/res/AssetManager;");
  jobject assets = getAssets ? env->CallObjectMethod(app, getAssets) : nullptr;
  env->DeleteLocalRef(ctx);
  env->DeleteLocalRef(app);
  if (!assets) return;
  gAssetObj = env->NewGlobalRef(assets);
  env->DeleteLocalRef(assets);
  aa::setTextureAssetManager((void*)AAssetManager_fromJava(env, (jobject)gAssetObj));
#else
  (void)env;
#endif
}

}  // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeInit(JNIEnv* env, jclass,
                                                  jint w, jint h, jint seed) {
  attachBakedAssets(env);
  g_seed = (uint64_t)(uint32_t)seed;
  bool ridge = g_world ? g_world->ridgeMode : false;
  return initWorld(w, h, ridge) ? JNI_TRUE : JNI_FALSE;
}

JNIEXPORT void JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeStep(JNIEnv*, jclass,
                                                  jfloat dtSec, jfloat moveX,
                                                  jfloat moveZ, jboolean lampOn,
                                                  jboolean ridgeMode) {
  if (!g_world) return;
  bool ridge = ridgeMode == JNI_TRUE;
  refreshFboSize(ridge);
  /* Frame-rate-independent wall-clock dt (no 0.05 s clamp that made low fps
     run in slow motion); real-time by default, optional debug.afterash.time_scale
     override. Fire/particle FX have their own rate in world.cpp. */
  float dt = std::clamp(dtSec, 0.0001f, 0.25f) * timeScaleFromProp();
  if (ridge != g_world->ridgeMode) {
    if (!initWorld(g_viewW, g_viewH, ridge)) return;
  }

  /* Wall-clock frame pacing: measured between nativeStep calls, so it
     includes nativeRender and any vsync/UI wait. Ignore long pauses
     (backgrounding / scene switch) so the rolling average reflects real
     rendering speed. */
  using Clock = std::chrono::steady_clock;
  static Clock::time_point lastFrame = Clock::now();
  static int frameCount = 0;
  static double accMs = 0.0;
  Clock::time_point now = Clock::now();
  double dtMs = std::chrono::duration<double, std::milli>(now - lastFrame).count();
  lastFrame = now;
  if (dtMs > 0.0 && dtMs < 1000.0) {
    accMs += dtMs;
    ++frameCount;
    if (frameCount >= 60) {
      double avgMs = accMs / frameCount;
      AA_LOGI("avg frame %.1f ms (%.1f fps)", avgMs, 1000.0 / avgMs);
      frameCount = 0;
      accMs = 0.0;
    }
  }

  /* Camera-relative wish vector: moveZ > 0 walks away from the camera,
     moveX > 0 strafes right. CameraRig::place puts eye at
     target + (sin(az)*cos(el)*dist, ..., cos(az)*cos(el)*dist). */
  float az = g_world->cam.az;
  aa::Vec3 right{std::cos(az), 0.f, -std::sin(az)};
  aa::Vec3 fwd{-std::sin(az), 0.f, -std::cos(az)};
  aa::Vec3 wish = right * moveX + fwd * moveZ;
  float mag = std::min(1.f, std::sqrt(moveX * moveX + moveZ * moveZ));

  aa::ScriptState s;
  s.moveDir = mag > 1e-4f ? wish.normalized() : aa::Vec3{0.f, 0.f, 0.f};
  s.moveMag = mag;
  s.lampOn = lampOn == JNI_TRUE;
  s.warm = 0.f;
#ifdef __ANDROID__
  /* Optional profiling: glFinish() gives honest GPU completion time but
     serialises CPU and GPU, so aggregate ~30 frames only when requested. */
  const bool profile = profilingEnabled();
  Clock::time_point stepStart;
  if (profile) stepStart = Clock::now();
  static double stepSumMs = 0.0;
  static int stepCount = 0;
#endif
  /* applyScript sets pose/movement/lamp; stepAndDraw substeps advance()
     internally, so do not call advance() separately. */
  g_world->applyScript(s, dt);
  g_world->stepAndDraw(dt);
#ifdef __ANDROID__
  if (profile) {
    glFinish();
    stepSumMs += std::chrono::duration<double, std::milli>(Clock::now() - stepStart).count();
    if (++stepCount >= 30) {
      AA_LOGI("step total %.1f ms", stepSumMs / stepCount);
      stepCount = 0;
      stepSumMs = 0.0;
    }
  }
#endif
}

JNIEXPORT void JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeRender(JNIEnv*, jclass) {
  if (!g_world || !g_world->gl.fbo || !ensureBlit()) return;
#ifdef __ANDROID__
  using Clock = std::chrono::steady_clock;
  const bool profile = profilingEnabled();
  Clock::time_point blitStart;
  if (profile) blitStart = Clock::now();
  static double blitSumMs = 0.0;
  static int blitCount = 0;
#endif
  /* Always blit into the actual default framebuffer: with
     SurfaceHolder.setFixedSize it is the ~576x324 EGL surface, not the
     2340x1080 display, so SurfaceFlinger does the upscale for free. */
  EGLDisplay dpy = eglGetCurrentDisplay();
  EGLSurface surf = eglGetCurrentSurface(EGL_DRAW);
  EGLint sw = 0, sh = 0;
  if (dpy != EGL_NO_DISPLAY && surf != EGL_NO_SURFACE &&
      eglQuerySurface(dpy, surf, EGL_WIDTH, &sw) &&
      eglQuerySurface(dpy, surf, EGL_HEIGHT, &sh) && sw > 0 && sh > 0) {
    g_viewW = sw;
    g_viewH = sh;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, g_viewW, g_viewH);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glUseProgram(g_blitProg);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, g_world->gl.colorTex);
  glUniform1i(g_blitTexLoc, 0);
  glBindVertexArray(g_blitVao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindVertexArray(0);
#ifdef __ANDROID__
  if (profile) {
    glFinish();
    blitSumMs += std::chrono::duration<double, std::milli>(Clock::now() - blitStart).count();
    if (++blitCount >= 30) {
      AA_LOGI("blit %.1f ms", blitSumMs / blitCount);
      blitCount = 0;
      blitSumMs = 0.0;
    }
  }
#endif
}

JNIEXPORT void JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeResize(JNIEnv*, jclass,
                                                    jint w, jint h) {
  g_viewW = std::max(1, w);
  g_viewH = std::max(1, h);
  refreshFboSize(g_world ? g_world->ridgeMode : false);
  /* Never resize the World FBO to display size; keep the lookdev grid that
     matches the fixed-size EGL surface (HeadlessGL::resize is a no-op when
     dimensions are unchanged). */
  if (g_world) g_world->gl.resize(g_fboW, g_fboH);
}

JNIEXPORT void JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeShutdown(JNIEnv*, jclass) {
  destroyBlit();
  if (g_world) {
    if (g_worldContext == eglGetCurrentContext()) g_world->shutdown();
    delete g_world;
    g_world = nullptr;
    g_worldContext = EGL_NO_CONTEXT;
  }
}

}  // extern "C"
