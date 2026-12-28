/* JNI bridge for com.hmphdev.afterash.NativeEngine.
   All calls happen on GLSurfaceView's render thread, where an EGL GLES3 context
   is already current. World renders into HeadlessGL's offscreen FBO; nativeRender
   blits that exact texture to the default framebuffer. */
#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <jni.h>

#include <algorithm>
#include <cmath>
#include <string>

#include "game/world.hpp"

#define AA_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "AfterAsh", __VA_ARGS__)
#define AA_LOGE(...) __android_log_print(ANDROID_LOG_ERROR, "AfterAsh", __VA_ARGS__)

namespace {

aa::World* g_world = nullptr;
uint64_t g_seed = 12345;
int g_viewW = 768, g_viewH = 432;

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
  EGLContext cur = eglGetCurrentContext();
  if (g_world) {
    /* Only delete GL objects if the owning context is still current. */
    if (g_worldContext == cur) g_world->shutdown();
    delete g_world;
    g_world = nullptr;
  }
  g_world = new aa::World();
  std::string err;
  if (!g_world->init(g_viewW, g_viewH, g_seed, &err, ridge)) {
    AA_LOGE("World::init failed: %s", err.c_str());
    delete g_world;
    g_world = nullptr;
    g_worldContext = EGL_NO_CONTEXT;
    return false;
  }
  g_worldContext = cur;
  AA_LOGI("World ready %dx%d seed=%llu ridge=%d", g_viewW, g_viewH,
          (unsigned long long)g_seed, ridge ? 1 : 0);
  return true;
}

}  // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeInit(JNIEnv*, jclass,
                                                  jint w, jint h, jint seed) {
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
  float dt = std::clamp(dtSec, 0.0001f, 0.05f);
  bool ridge = ridgeMode == JNI_TRUE;
  if (ridge != g_world->ridgeMode) {
    if (!initWorld(g_viewW, g_viewH, ridge)) return;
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
  /* applyScript sets pose/movement/lamp; stepAndDraw substeps advance()
     internally, so do not call advance() separately. */
  g_world->applyScript(s, dt);
  g_world->stepAndDraw(dt);
}

JNIEXPORT void JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeRender(JNIEnv*, jclass) {
  if (!g_world || !g_world->gl.fbo || !ensureBlit()) return;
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
}

JNIEXPORT void JNICALL
Java_com_hmphdev_afterash_NativeEngine_nativeResize(JNIEnv*, jclass,
                                                    jint w, jint h) {
  g_viewW = std::max(1, w);
  g_viewH = std::max(1, h);
  if (g_world) g_world->gl.resize(g_viewW, g_viewH);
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
