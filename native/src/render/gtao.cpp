#include "render/gtao.hpp"
#include <GLES3/gl3.h>
#include <cstdio>
#include <cstring>
#include <string>

namespace aa {
namespace {

/* Fullscreen triangle (gl_VertexID, no attributes). */
const char* kFsTriVS = R"GLSL(
out highp vec2 vUv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  vUv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

/* Half-res horizon-based AO.
   Adapted from the After Ash native kGtaoFS (engine/shaders.h:1166-1234),
   itself a horizon walk in the spirit of Jimenez et al. GTAO / XeGTAO.
   8 taps (4 steps x 2 sides), static per-texel hash angle (no time term ->
   no flicker), normal reconstructed from two depth neighbours, world-space
   probes projected with uViewProj. Highp for depth and world coordinates;
   mediump on Android for scalar accumulators. */
const char* kGtaoFS = R"GLSL(
#ifdef AA_MOBILE
#define AA_AO_MED mediump
#else
#define AA_AO_MED highp
#endif
precision highp float;
precision highp sampler2D;
uniform sampler2D uDepth;
uniform highp mat4 uViewProj;   // world -> clip (radius probe projection)
uniform highp mat4 uInvVP;      // clip -> world
uniform highp vec4 uParams;     // x: strength, y: radius (m), z: falloff, w: unused
uniform highp vec2 uUvScale;    // drawn part of the depth texture (1,1 here)
uniform highp vec2 uSceneSize;  // full scene W,H (for the 2-texel normal step)
uniform highp vec3 uCamRight;   // view-plane basis
uniform highp vec3 uCamUp;
in highp vec2 vUv;
out vec4 oColor;

highp vec3 worldPos(highp vec2 auv) {
  highp vec2 duv = auv * uUvScale;
  highp float d = texture(uDepth, duv).r;
  highp vec4 c = uInvVP * vec4(auv * 2.0 - 1.0, d * 2.0 - 1.0, 1.0);
  return c.xyz / max(c.w, 1e-4);
}
highp vec3 surfNormal(highp vec3 P, highp vec2 auv) {
  // One AO texel = two scene texels; clamp inside the drawn part so edge
  // pixels never sample unpainted padding.
  highp vec2 texel = vec2(2.0) / uSceneSize;
  highp vec2 ax = min(auv + vec2(texel.x, 0.0), vec2(1.0));
  highp vec2 ay = min(auv + vec2(0.0, texel.y), vec2(1.0));
  highp vec3 px = worldPos(ax) - P;
  highp vec3 py = worldPos(ay) - P;
  highp vec3 n = cross(px, py);  // +X screen, +Y screen -> faces the camera
  highp float l = length(n);
  return l > 1e-6 ? n / l : vec3(0.0, 1.0, 0.0);
}
void main() {
  highp vec3 P = worldPos(vUv);
  highp vec3 N = surfNormal(P, vUv);
  AA_AO_MED float strength = uParams.x;
  AA_AO_MED float radius = uParams.y > 0.0 ? uParams.y : 1.2;
  AA_AO_MED float falloff = uParams.z > 0.0 ? uParams.z : 0.6;
  const int steps = 4;
  // Static per-texel hash (AlchemyAO / HPG12): no time term, no flicker.
  AA_AO_MED float h = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
  AA_AO_MED float ang = h * 6.28318;
  AA_AO_MED vec2 dir2 = vec2(cos(ang), sin(ang));
  AA_AO_MED float horizon = 0.0;
  int used = 0;
  for (int side = 0; side < 2; ++side) {
    AA_AO_MED vec2 sdir = side == 0 ? dir2 : -dir2;
    for (int i = 0; i < steps; ++i) {
      AA_AO_MED float t = float(i + 1) / float(steps);
      // Offset P along sdir in the view plane, project, and sample there.
      highp vec3 probe = P + (uCamRight * sdir.x + uCamUp * sdir.y) * radius * t;
      highp vec4 pc = uViewProj * vec4(probe, 1.0);
      highp vec2 puv = pc.xy / max(pc.w, 1e-4) * 0.5 + 0.5;
      if (puv.x <= 0.0 || puv.x >= 1.0 || puv.y <= 0.0 || puv.y >= 1.0) continue;
      highp vec3 S = worldPos(puv);
      highp vec3 v = S - P;
      AA_AO_MED float dist = length(v);
      if (!(dist > 1e-4) || dist > radius * 2.0) continue;
      AA_AO_MED float w = clamp(1.0 - dist / (radius * (1.0 + falloff)), 0.0, 1.0);
      if (w <= 0.0) continue;  // zero-weight taps must not dilute the average
      highp float vn = dot(v, N);
      highp float vh = length(v - N * vn);
      AA_AO_MED float hz = max(atan(vn, max(vh, 1e-4)), 0.0);
      horizon += hz * w;
      ++used;
    }
  }
  AA_AO_MED float ao = used > 0
      ? clamp(1.0 - horizon / float(used) * strength * 1.6, 0.0, 1.0)
      : 1.0;
  oColor = vec4(ao, 0.0, 0.0, 1.0);
}
)GLSL";

/* Helper chunk spliced into a lit fragment shader. Fades AO out by 60 m
   where the 1.2 m probe radius is sub-pixel (After Ash shaders.h:828-840). */
const char* kApplyChunk = R"GLSL(
// Uniform contract:
//   uniform sampler2D uAo;         // GtaoPass::texture()
//   uniform highp vec2 uAoInvSize; // (GtaoPass::aoScaleX(), aoScaleY())
float aaGtaoFactor(highp vec2 fragCoord, highp vec3 cameraPos,
                   highp vec3 worldPos, float strength) {
#ifdef AA_MOBILE
  /* w15-perf: ao=0 skips the AO texture fetch and distance fade entirely. */
  if (strength <= 0.001) return 1.0;
#endif
  vec2 aoUv = fragCoord * uAoInvSize;
  float ao = texture(uAo, aoUv).r;
  /* w16-shading: deepen tight crevice occlusion without darkening open
     surfaces (ao~1 stays ~1); 2 mads, zero extra fetches. */
  float crevice = mix(ao, ao * ao, 0.45);
  float dist = length(worldPos - cameraPos);
  float k = clamp(strength, 0.0, 1.0) * (1.0 - smoothstep(45.0, 60.0, dist));
  return mix(1.0, crevice, k);
}
)GLSL";

#ifdef __ANDROID__
const char* kMobileDefine = "#define AA_MOBILE 1\n";
#else
const char* kMobileDefine = "";
#endif

struct GlState {
  GLint fbo = 0, vp[4] = {}, activeTex = 0, prog = 0, vao = 0;
  GLint blend = 0, depth = 0, scissor = 0, cull = 0;
  GLint srcRgb = 0, dstRgb = 0, srcAlpha = 0, dstAlpha = 0;
  GLuint tex2d = 0;

  void save() {
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &activeTex);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao);
    glGetIntegerv(GL_BLEND, &blend);
    glGetIntegerv(GL_DEPTH_TEST, &depth);
    glGetIntegerv(GL_SCISSOR_TEST, &scissor);
    glGetIntegerv(GL_CULL_FACE, &cull);
    glGetIntegerv(GL_BLEND_SRC_RGB, &srcRgb);
    glGetIntegerv(GL_BLEND_DST_RGB, &dstRgb);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &srcAlpha);
    glGetIntegerv(GL_BLEND_DST_ALPHA, &dstAlpha);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, reinterpret_cast<GLint*>(&tex2d));
    glActiveTexture(activeTex);
  }
  void restore() const {
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex2d);
    glActiveTexture(activeTex);
    glUseProgram(GLuint(prog));
    glBindVertexArray(GLuint(vao));
    glBlendFuncSeparate(GLenum(srcRgb), GLenum(dstRgb), GLenum(srcAlpha), GLenum(dstAlpha));
    if (blend) glEnable(GL_BLEND);
    if (depth) glEnable(GL_DEPTH_TEST);
    if (scissor) glEnable(GL_SCISSOR_TEST);
    if (cull) glEnable(GL_CULL_FACE);
  }
};

unsigned compileShader(GLenum type, const char* src, std::string* err, const char* tag) {
  GLuint s = glCreateShader(type);
  if (!s) { if (err) *err = std::string(tag) + ": glCreateShader failed"; return 0; }
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[1024];
    glGetShaderInfoLog(s, sizeof(log), nullptr, log);
    if (err) *err = std::string(tag) + ": " + log;
    glDeleteShader(s);
    return 0;
  }
  return s;
}

unsigned linkProgram(const char* vsBody, const char* fsBody, std::string* err, const char* tag) {
  std::string vs = std::string("#version 300 es\n") + kMobileDefine + vsBody;
  std::string fs = std::string("#version 300 es\n") + kMobileDefine + fsBody;
  GLuint v = compileShader(GL_VERTEX_SHADER, vs.c_str(), err, (std::string(tag) + " VS").c_str());
  GLuint f = compileShader(GL_FRAGMENT_SHADER, fs.c_str(), err, (std::string(tag) + " FS").c_str());
  if (!v || !f) { if (v) glDeleteShader(v); if (f) glDeleteShader(f); return 0; }
  GLuint p = glCreateProgram();
  glAttachShader(p, v);
  glAttachShader(p, f);
  glLinkProgram(p);
  glDeleteShader(v);
  glDeleteShader(f);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[1024];
    glGetProgramInfoLog(p, sizeof(log), nullptr, log);
    if (err) *err = std::string(tag) + " link: " + log;
    glDeleteProgram(p);
    return 0;
  }
  return p;
}

/* Column-major 4x4 inverse (gl-matrix cofactor method). */
bool invertMat4(const Mat4& m, Mat4& out) {
  const float* a = m.m;
  float o[16];
  const float a00=a[0], a01=a[1], a02=a[2], a03=a[3];
  const float a10=a[4], a11=a[5], a12=a[6], a13=a[7];
  const float a20=a[8], a21=a[9], a22=a[10], a23=a[11];
  const float a30=a[12], a31=a[13], a32=a[14], a33=a[15];
  const float b00=a00*a11-a01*a10, b01=a00*a12-a02*a10, b02=a00*a13-a03*a10;
  const float b03=a01*a12-a02*a11, b04=a01*a13-a03*a11, b05=a02*a13-a03*a12;
  const float b06=a20*a31-a21*a30, b07=a20*a32-a22*a30, b08=a20*a33-a23*a30;
  const float b09=a21*a32-a22*a31, b10=a21*a33-a23*a31, b11=a22*a33-a23*a32;
  float det = b00*b11 - b01*b10 + b02*b09 + b03*b08 - b04*b07 + b05*b06;
  if (!(det > 1e-12f || det < -1e-12f)) return false;
  det = 1.0f / det;
  o[0]=(a11*b11-a12*b10+a13*b09)*det;  o[1]=(a02*b10-a01*b11-a03*b09)*det;
  o[2]=(a31*b05-a32*b04+a33*b03)*det;  o[3]=(a22*b04-a21*b05-a23*b03)*det;
  o[4]=(a12*b08-a10*b11-a13*b07)*det;  o[5]=(a00*b11-a02*b08+a03*b07)*det;
  o[6]=(a32*b02-a30*b05-a33*b01)*det;  o[7]=(a20*b05-a22*b02+a23*b01)*det;
  o[8]=(a10*b10-a11*b08+a13*b06)*det;  o[9]=(a01*b08-a00*b10-a03*b06)*det;
  o[10]=(a30*b04-a31*b02+a33*b00)*det; o[11]=(a21*b02-a20*b04-a23*b00)*det;
  o[12]=(a11*b07-a10*b09-a12*b06)*det; o[13]=(a00*b09-a01*b07+a02*b06)*det;
  o[14]=(a31*b01-a30*b03-a32*b00)*det; o[15]=(a20*b03-a21*b01+a22*b00)*det;
  std::memcpy(out.m, o, sizeof(o));
  return true;
}

} // namespace

const char* GtaoPass::glslChunk() { return kApplyChunk; }

bool GtaoPass::init(std::string* err) {
  shutdown();
  prog_ = linkProgram(kFsTriVS, kGtaoFS, err, "GtaoPass");
  if (!prog_) return false;
  locDepth_ = glGetUniformLocation(prog_, "uDepth");
  locVP_ = glGetUniformLocation(prog_, "uViewProj");
  locInvVP_ = glGetUniformLocation(prog_, "uInvVP");
  locParams_ = glGetUniformLocation(prog_, "uParams");
  locUvScale_ = glGetUniformLocation(prog_, "uUvScale");
  locSceneSize_ = glGetUniformLocation(prog_, "uSceneSize");
  locRight_ = glGetUniformLocation(prog_, "uCamRight");
  locUp_ = glGetUniformLocation(prog_, "uCamUp");
  glGenVertexArrays(1, &vao_);
  if (!vao_) { if (err) *err = "GtaoPass: glGenVertexArrays failed"; shutdown(); return false; }
  if (err) err->clear();
  return true;
}

bool GtaoPass::resize(int w, int h, std::string* err) {
  if (w <= 0 || h <= 0) return false;
  if (aoTex_ && aoW_ == w && aoH_ == h) return true;
  if (aoTex_) glDeleteTextures(1, &aoTex_);
  if (aoFbo_) glDeleteFramebuffers(1, &aoFbo_);
  aoTex_ = aoFbo_ = 0;
  aoW_ = w; aoH_ = h;
  glGenTextures(1, &aoTex_);
  glBindTexture(GL_TEXTURE_2D, aoTex_);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, w, h, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &aoFbo_);
  glBindFramebuffer(GL_FRAMEBUFFER, aoFbo_);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, aoTex_, 0);
  GLint status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    if (err) *err = "GtaoPass: AO FBO incomplete";
    glDeleteTextures(1, &aoTex_); glDeleteFramebuffers(1, &aoFbo_);
    aoTex_ = aoFbo_ = 0; aoW_ = aoH_ = 0;
    return false;
  }
  return true;
}

unsigned GtaoPass::render(unsigned depthTex, const Mat4& invVP, const Vec3& camRight,
                          const Vec3& camUp, int sceneW, int sceneH) {
  if (!prog_ || !depthTex || sceneW <= 0 || sceneH <= 0) return 0;
  Mat4 vp;
  if (!invertMat4(invVP, vp)) return 0;
  const int aoW = (sceneW + 1) / 2, aoH = (sceneH + 1) / 2;
  if (!resize(aoW, aoH, nullptr)) return 0;

  GlState st; st.save();
  glBindFramebuffer(GL_FRAMEBUFFER, aoFbo_);
  glViewport(0, 0, aoW, aoH);
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND);
  glDisable(GL_SCISSOR_TEST);
  glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  glUseProgram(prog_);
  glBindVertexArray(vao_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, depthTex);
  glUniform1i(locDepth_, 0);
  glUniformMatrix4fv(locVP_, 1, GL_FALSE, vp.m);
  glUniformMatrix4fv(locInvVP_, 1, GL_FALSE, invVP.m);
  glUniform4f(locParams_, strength_, radius_, falloff_, 0.0f);
  glUniform2f(locUvScale_, 1.0f, 1.0f);
  glUniform2f(locSceneSize_, float(sceneW), float(sceneH));
  glUniform3f(locRight_, camRight.x, camRight.y, camRight.z);
  glUniform3f(locUp_, camUp.x, camUp.y, camUp.z);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  st.restore();
  return aoTex_;
}

void GtaoPass::shutdown() {
  if (prog_) glDeleteProgram(prog_);
  if (vao_) glDeleteVertexArrays(1, &vao_);
  if (aoTex_) glDeleteTextures(1, &aoTex_);
  if (aoFbo_) glDeleteFramebuffers(1, &aoFbo_);
  prog_ = vao_ = aoTex_ = aoFbo_ = 0;
  aoW_ = aoH_ = 0;
}

} // namespace aa
