#include "render/ibl.hpp"
#include <GLES3/gl3.h>
#include <cstring>
#include <string>

namespace aa {
namespace {

#ifdef __ANDROID__
const char* kMobileDefine = "#define AA_MOBILE 1\n";
#else
const char* kMobileDefine = "";
#endif

const char* kFsTriVS = R"GLSL(
out highp vec2 vUv;
void main() {
  vec2 p = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
  vUv = p;
  gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

/* Procedural After Ash night sky (linear HDR, encoded gamma 2.0 on write).
   Deep navy-violet zenith, cool blue moon halo + bright lobe toward uMoonDir,
   dark ground hemisphere, subtle warm fire glow near the horizon. */
const char* kSkyFS = R"GLSL(
precision highp float;
uniform int uFace;
uniform highp vec3 uMoonDir;
uniform highp vec3 uFireDir;
in highp vec2 vUv;
out vec4 oColor;

highp vec3 cubeFaceDir(int face, vec2 uv) {
  highp vec2 n = uv * 2.0 - 1.0;
  if (face == 0) return normalize(vec3( 1.0,   -n.y,   -n.x));
  if (face == 1) return normalize(vec3(-1.0,    n.y,   -n.x));
  if (face == 2) return normalize(vec3( n.x,    1.0,    n.y));
  if (face == 3) return normalize(vec3(-n.x,   -1.0,    n.y));
  if (face == 4) return normalize(vec3( n.x,   -n.y,    1.0));
  return normalize(vec3(-n.x, -n.y, -1.0));
}
void main() {
  highp vec3 d = cubeFaceDir(uFace, vUv);
  highp float up = d.y;
  vec3 zenith  = vec3(0.012, 0.017, 0.040);  // deep navy-violet
  vec3 horizon = vec3(0.042, 0.060, 0.105);  // cool blue-grey horizon
  vec3 ground  = vec3(0.005, 0.007, 0.013);  // dark ground hemisphere
  vec3 sky = mix(horizon, zenith, pow(clamp(up, 0.0, 1.0), 0.55));
  sky = mix(ground, sky, smoothstep(-0.12, 0.05, up));

  // Moon: broad Rayleigh-like blue halo + tighter cool lobe.
  highp float md = max(dot(d, normalize(uMoonDir)), 0.0);
  sky += vec3(0.20, 0.31, 0.54) * pow(md, 20.0);
  sky += vec3(0.52, 0.68, 0.95) * pow(md, 320.0);

  // Subtle warm fire horizon tint (low elevation, toward the fire azimuth).
  highp vec2 horizD = normalize(vec2(d.x, d.z) + vec2(1e-4));
  highp vec2 fireAz = normalize(vec2(uFireDir.x, uFireDir.z) + vec2(1e-4));
  float az = smoothstep(0.0, 0.9, dot(horizD, fireAz));
  float band = exp(-up * up * 28.0) * smoothstep(-0.18, 0.02, up);
  sky += vec3(0.145, 0.058, 0.020) * band * az;

  oColor = vec4(sqrt(clamp(sky, 0.0, 1.0)), 1.0);
}
)GLSL";

/* CubeUV/PMREM prefilter into a 96 x 320 atlas: 6 faces (3x2) x 5 roughness
   levels stacked vertically. Structure ported from glTF-Sample-Renderer
   ibl_filtering.frag (Hammersley, GGX importance sampling, TBN, computeLod)
   and Godot 3.x cubemap_filter.glsl; face indexing matches three.js r180
   cube_uv_reflection_fragment.glsl.js. Level 4 is cosine-weighted diffuse
   irradiance (radiance/PI), levels 0..3 are GGX-prefiltered. */
const char* kPrefilterFS = R"GLSL(
#ifdef AA_MOBILE
#define AA_IBL_SAMPLES 32
#else
#define AA_IBL_SAMPLES 64
#endif
precision highp float;
precision highp sampler2D;
precision highp samplerCube;
uniform samplerCube uCube;
uniform int uLevel;            // 0 = direct write, 1..3 = GGX, 4 = diffuse
uniform float uAlpha;          // GGX alpha = roughness^2
uniform float uCubeSize;
in highp vec2 vUv;
out vec4 oColor;

#define AA_PI 3.14159265358979323846

float radicalInverse_VdC(uint bits) {
  bits = (bits << 16u) | (bits >> 16u);
  bits = ((bits & 0x55555555u) << 1u) | ((bits & 0xAAAAAAAAu) >> 1u);
  bits = ((bits & 0x33333333u) << 2u) | ((bits & 0xCCCCCCCCu) >> 2u);
  bits = ((bits & 0x0F0F0F0Fu) << 4u) | ((bits & 0xF0F0F0F0u) >> 4u);
  bits = ((bits & 0x00FF00FFu) << 8u) | ((bits & 0xFF00FF00u) >> 8u);
  return float(bits) * 2.3283064365386963e-10;
}
vec2 hammersley(int i, int n) {
  return vec2(float(i) / float(n), radicalInverse_VdC(uint(i)));
}
mat3 generateTBN(vec3 n) {
  vec3 up = abs(n.y) < 0.999 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
  vec3 t = normalize(cross(up, n));
  vec3 b = cross(n, t);
  return mat3(t, b, n);
}
float D_GGX(float NoH, float alpha) {
  float a = NoH * alpha;
  float k = alpha / (1.0 - NoH * NoH + a * a);
  return k * k * (1.0 / AA_PI);
}
float computeLod(float pdf) {
  return 0.5 * log2(6.0 * uCubeSize * uCubeSize / (float(AA_IBL_SAMPLES) * max(pdf, 1e-5)));
}
// three.js r180 cube_uv_reflection_fragment.glsl.js face conventions.
vec3 atlasFaceDir(vec2 uv, float face) {
  highp vec2 n = uv * 2.0 - 1.0;
  if (face < 0.5) return normalize(vec3( 1.0,  n.y,   n.x));
  if (face < 1.5) return normalize(vec3(-n.x,  1.0,  -n.y));
  if (face < 2.5) return normalize(vec3(-n.x,  n.y,   1.0));
  if (face < 3.5) return normalize(vec3(-1.0,  n.y,  -n.x));
  if (face < 4.5) return normalize(vec3(-n.x, -1.0,   n.y));
  return normalize(vec3( n.x,  n.y,  -1.0));
}
void main() {
  highp ivec2 p = ivec2(gl_FragCoord.xy);
  const float S = 32.0;
  int level = p.y / int(2.0 * S);
  int row = (p.y % int(2.0 * S)) / int(S);
  int col = p.x / int(S);
  float face = float(row * 3 + col);
  // 1-texel inset per tile: matches three.js bilinearCubeUV (1px border).
  highp vec2 fuv = clamp((vec2(p.x % int(S), p.y % int(S)) - 1.0) / (S - 2.0), 0.0, 1.0);
  highp vec3 N = atlasFaceDir(fuv, face);
  if (uLevel == 0) {
    oColor = vec4(sqrt(clamp(textureLod(uCube, N, 0.0).rgb, 0.0, 1.0)), 1.0);
    return;
  }
  mat3 TBN = generateTBN(N);
  vec3 color = vec3(0.0);
  float weight = 0.0;
  for (int i = 0; i < AA_IBL_SAMPLES; ++i) {
    vec2 xi = hammersley(i, AA_IBL_SAMPLES);
    float phi = 2.0 * AA_PI * xi.x;
    float pdf;
    vec3 H;
    if (uLevel == 4) {
      // Cosine-weighted Lambertian (PBRT 2D sampling).
      float cosTheta = sqrt(1.0 - xi.y);
      float sinTheta = sqrt(xi.y);
      H = TBN * vec3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
      pdf = cosTheta / AA_PI;
      color += textureLod(uCube, H, computeLod(pdf)).rgb;
    } else {
      float cosTheta = sqrt((1.0 - xi.y) / (1.0 + (uAlpha * uAlpha - 1.0) * xi.y));
      float sinTheta = sqrt(max(0.0, 1.0 - cosTheta * cosTheta));
      H = TBN * vec3(sinTheta * cos(phi), sinTheta * sin(phi), cosTheta);
      pdf = D_GGX(cosTheta, uAlpha) / 4.0;
      vec3 L = normalize(reflect(-N, H));
      float NoL = max(dot(N, L), 0.0);
      if (NoL > 0.0) {
        color += textureLod(uCube, L, computeLod(pdf)).rgb * NoL;
        weight += NoL;
      }
    }
  }
  color /= (uLevel == 4 || weight <= 0.0) ? float(AA_IBL_SAMPLES) : weight;
  oColor = vec4(sqrt(clamp(color, 0.0, 1.0)), 1.0);
}
)GLSL";

/* Lit-shader chunk. Two bilinear fetches at fractional roughness, none at
   integer roughness; analytic split-sum DFG (no DFG LUT). */
const char* kIblSampleChunk = R"GLSL(
// Uniform contract (set by aa::IblEnv::bindUniforms):
//   uniform highp sampler2D uIblEnvMap;   // cubeUV atlas, envUnit() (default 0)
//   uniform mediump float uIblIntensity;  // linear intensity multiplier
//   uniform mediump float uIblYaw;        // rotation around world Y (radians)
#define AA_IBL_TEXEL_W (1.0 / 96.0)
#define AA_IBL_TEXEL_H (1.0 / 320.0)
#define AA_IBL_FACE_SIZE 32.0
#define AA_IBL_LEVELS 5.0
#define AA_IBL_PI 3.14159265

float aaIblGetFace(highp vec3 direction) {
  highp vec3 a = abs(direction);
  if (a.x > a.z) {
    if (a.x > a.y) return direction.x > 0.0 ? 0.0 : 3.0;
    return direction.y > 0.0 ? 1.0 : 4.0;
  }
  if (a.z > a.y) return direction.z > 0.0 ? 2.0 : 5.0;
  return direction.y > 0.0 ? 1.0 : 4.0;
}
highp vec2 aaIblGetUV(highp vec3 direction, float face) {
  highp vec2 uv;
  if (face < 0.5)      uv = vec2( direction.z,  direction.y) / abs(direction.x);
  else if (face < 1.5) uv = vec2(-direction.x, -direction.z) / abs(direction.y);
  else if (face < 2.5) uv = vec2(-direction.x,  direction.y) / abs(direction.z);
  else if (face < 3.5) uv = vec2(-direction.z,  direction.y) / abs(direction.x);
  else if (face < 4.5) uv = vec2(-direction.x,  direction.z) / abs(direction.y);
  else                 uv = vec2( direction.x,  direction.y) / abs(direction.z);
  return 0.5 * (uv + 1.0);
}
highp vec3 aaIblRotateY(highp vec3 d) {
  float c = cos(uIblYaw), s = sin(uIblYaw);
  return vec3(c * d.x + s * d.z, d.y, -s * d.x + c * d.z);
}
highp vec3 aaIblBilinearCubeUV(highp vec3 direction, float mipInt) {
  float face = aaIblGetFace(direction);
  highp vec2 uv = aaIblGetUV(direction, face) * (AA_IBL_FACE_SIZE - 2.0) + 1.0;
  if (face > 2.0) { uv.y += AA_IBL_FACE_SIZE; face -= 3.0; }
  uv.x += face * AA_IBL_FACE_SIZE;
  uv.y += mipInt * 2.0 * AA_IBL_FACE_SIZE;
  uv *= vec2(AA_IBL_TEXEL_W, AA_IBL_TEXEL_H);
  highp vec3 c = texture(uIblEnvMap, uv).rgb;
  return c * c;  // decode gamma 2.0 (dark-sky precision in RGBA8)
}
highp vec3 aaIblSampleAtlas(highp vec3 dir, float roughness) {
  float mip = clamp(roughness * (AA_IBL_LEVELS - 1.0), 0.0, AA_IBL_LEVELS - 1.0);
  float m0 = floor(mip);
  float mf = mip - m0;
  highp vec3 c0 = aaIblBilinearCubeUV(dir, m0);
  if (mf < 0.001) return c0;
  return mix(c0, aaIblBilinearCubeUV(dir, min(m0 + 1.0, AA_IBL_LEVELS - 1.0)), mf);
}
vec3 getIBLIrradiance(highp vec3 normal) {
  return AA_IBL_PI * aaIblSampleAtlas(aaIblRotateY(normalize(normal)), 1.0) * uIblIntensity;
}
vec3 getIBLRadiance(highp vec3 viewDir, highp vec3 normal, float roughness) {
  highp vec3 n = normalize(normal);
  highp vec3 v = normalize(viewDir);
  /* w16-shading: 0.78x bend keeps low-roughness stone/ice/metal reflections
     crisper without adding a fetch or changing the uniform contract. */
  highp vec3 r = normalize(mix(reflect(-v, n), n, roughness * roughness * 0.78));
  return aaIblSampleAtlas(aaIblRotateY(r), roughness) * uIblIntensity;
}
// Karis 2013 / Filament analytic split-sum DFG approximation (dfgA, dfgB).
vec2 getIBLDfg(float NoV, float roughness) {
  const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
  const vec4 c1 = vec4( 1.0,  0.0425,  1.040, -0.040);
  vec4 r = roughness * c0 + c1;
  float a004 = min(r.x * r.x, exp2(-9.28 * clamp(NoV, 0.0, 1.0))) * r.x + r.y;
  return vec2(-1.04, 1.04) * a004 + r.zw;
}
vec3 getIBLSpecular(vec3 f0, float NoV, float roughness) {
  vec2 dfg = getIBLDfg(NoV, roughness);
  return f0 * dfg.x + dfg.y;
}
)GLSL";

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
    glDisable(GL_SCISSOR_TEST); glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    glBindFramebuffer(GL_FRAMEBUFFER, GLuint(fbo));
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, tex2d);
    glActiveTexture(activeTex);
    glUseProgram(GLuint(prog)); glBindVertexArray(GLuint(vao));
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
unsigned linkProgram(const char* fsBody, std::string* err, const char* tag) {
  std::string vs = std::string("#version 300 es\n") + kMobileDefine + kFsTriVS;
  std::string fs = std::string("#version 300 es\n") + kMobileDefine + fsBody;
  GLuint v = compileShader(GL_VERTEX_SHADER, vs.c_str(), err, (std::string(tag) + " VS").c_str());
  GLuint f = compileShader(GL_FRAGMENT_SHADER, fs.c_str(), err, (std::string(tag) + " FS").c_str());
  if (!v || !f) { if (v) glDeleteShader(v); if (f) glDeleteShader(f); return 0; }
  GLuint p = glCreateProgram();
  glAttachShader(p, v); glAttachShader(p, f);
  glLinkProgram(p);
  glDeleteShader(v); glDeleteShader(f);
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

} // namespace

/* w15-perf mobile chunk: one texture fetch at irradiance mip 4, no yaw trig,
   no roughness/DFG math, no getIBLRadiance/getIBLSpecular. */
const char* kIblSampleChunkMobile = R"GLSL(
#define AA_IBL_TEXEL_W (1.0 / 96.0)
#define AA_IBL_TEXEL_H (1.0 / 320.0)
#define AA_IBL_FACE_SIZE 32.0
#define AA_IBL_LEVELS 5.0

float aaIblGetFace(highp vec3 direction) {
  highp vec3 a = abs(direction);
  if (a.x > a.z) {
    if (a.x > a.y) return direction.x > 0.0 ? 0.0 : 3.0;
    return direction.y > 0.0 ? 1.0 : 4.0;
  }
  if (a.z > a.y) return direction.z > 0.0 ? 2.0 : 5.0;
  return direction.y > 0.0 ? 1.0 : 4.0;
}
highp vec2 aaIblGetUV(highp vec3 direction, float face) {
  highp vec2 uv;
  if (face < 0.5)      uv = vec2( direction.z,  direction.y) / abs(direction.x);
  else if (face < 1.5) uv = vec2(-direction.x, -direction.z) / abs(direction.y);
  else if (face < 2.5) uv = vec2(-direction.x,  direction.y) / abs(direction.z);
  else if (face < 3.5) uv = vec2(-direction.z,  direction.y) / abs(direction.x);
  else if (face < 4.5) uv = vec2(-direction.x,  direction.z) / abs(direction.y);
  else                 uv = vec2( direction.x,  direction.y) / abs(direction.z);
  return 0.5 * (uv + 1.0);
}
highp vec3 aaIblSampleAtlas(highp vec3 dir, float roughness) {
  float face = aaIblGetFace(dir);
  highp vec2 uv = aaIblGetUV(dir, face) * (AA_IBL_FACE_SIZE - 2.0) + 1.0;
  if (face > 2.0) { uv.y += AA_IBL_FACE_SIZE; face -= 3.0; }
  uv.x += face * AA_IBL_FACE_SIZE;
  uv.y += (AA_IBL_LEVELS - 1.0) * 2.0 * AA_IBL_FACE_SIZE; /* mip 4 irradiance */
  uv *= vec2(AA_IBL_TEXEL_W, AA_IBL_TEXEL_H);
  highp vec3 c = texture(uIblEnvMap, uv).rgb;
  return c * c;
}
)GLSL";

const char* IblEnv::glslChunk() {
#ifdef __ANDROID__
  return kIblSampleChunkMobile;
#else
  return kIblSampleChunk;
#endif
}

bool IblEnv::init(std::string* err) {
  shutdown();
  GlState st; st.save();
  const int cubeSize = 64;
  GLuint skyCube = 0, skyFbo = 0, atlasFbo = 0;
  GLuint progSky = linkProgram(kSkyFS, err, "IblEnv sky");
  GLuint progFilter = progSky ? linkProgram(kPrefilterFS, err, "IblEnv prefilter") : 0;
  GLuint vao = 0;
  if (progSky && progFilter) {
    glGenVertexArrays(1, &vao);
    glGenTextures(1, &skyCube);
    glBindTexture(GL_TEXTURE_CUBE_MAP, skyCube);
    for (int f = 0; f < 6; ++f) {
      glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + GLuint(f), 0, GL_RGBA8,
                   cubeSize, cubeSize, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    }
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
    glGenFramebuffers(1, &skyFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, skyFbo);
    glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glViewport(0, 0, cubeSize, cubeSize);
    glUseProgram(progSky);
    glBindVertexArray(vao);
    glUniform3f(glGetUniformLocation(progSky, "uMoonDir"),
                moonDir_.x, moonDir_.y, moonDir_.z);
    glUniform3f(glGetUniformLocation(progSky, "uFireDir"),
                fireDir_.x, fireDir_.y, fireDir_.z);
    for (int f = 0; f < 6; ++f) {
      glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                             GL_TEXTURE_CUBE_MAP_POSITIVE_X + GLuint(f), skyCube, 0);
      glUniform1i(glGetUniformLocation(progSky, "uFace"), f);
      glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    GLint cs = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (cs != GL_FRAMEBUFFER_COMPLETE) {
      if (err) *err = "IblEnv: sky cubemap FBO incomplete";
    } else {
      glBindTexture(GL_TEXTURE_CUBE_MAP, skyCube);
      glGenerateMipmap(GL_TEXTURE_CUBE_MAP);
      glGenTextures(1, &envTex_);
      glBindTexture(GL_TEXTURE_2D, envTex_);
      glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kAtlasW, kAtlasH, 0,
                   GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glGenFramebuffers(1, &atlasFbo);
      glBindFramebuffer(GL_FRAMEBUFFER, atlasFbo);
      glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, envTex_, 0);
      GLint as = glCheckFramebufferStatus(GL_FRAMEBUFFER);
      if (as != GL_FRAMEBUFFER_COMPLETE) {
        if (err) *err = "IblEnv: atlas FBO incomplete";
        glDeleteTextures(1, &envTex_); envTex_ = 0;
      } else {
        glUseProgram(progFilter);
        glBindVertexArray(vao);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_CUBE_MAP, skyCube);
        glUniform1i(glGetUniformLocation(progFilter, "uCube"), 0);
        glUniform1f(glGetUniformLocation(progFilter, "uCubeSize"), float(cubeSize));
        GLint locLevel = glGetUniformLocation(progFilter, "uLevel");
        GLint locAlpha = glGetUniformLocation(progFilter, "uAlpha");
        for (int l = 0; l < kLevels; ++l) {
          glViewport(0, l * 2 * kFaceSize, kAtlasW, 2 * kFaceSize);
          glUniform1i(locLevel, l);
          float rough = 0.25f * float(l);
          glUniform1f(locAlpha, rough * rough);
          glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        if (err) err->clear();
      }
    }
  }
  if (atlasFbo) glDeleteFramebuffers(1, &atlasFbo);
  if (skyFbo) glDeleteFramebuffers(1, &skyFbo);
  if (skyCube) glDeleteTextures(1, &skyCube);
  if (vao) glDeleteVertexArrays(1, &vao);
  if (progSky) glDeleteProgram(progSky);
  if (progFilter) glDeleteProgram(progFilter);
  st.restore();
  return envTex_ != 0;
}

void IblEnv::bindUniforms(unsigned prog) {
  if (!prog || !envTex_) return;
  glActiveTexture(GL_TEXTURE0 + envUnit_);
  glBindTexture(GL_TEXTURE_2D, envTex_);
  GLint loc = glGetUniformLocation(prog, "uIblEnvMap");
  if (loc >= 0) glUniform1i(loc, envUnit_);
  loc = glGetUniformLocation(prog, "uIblIntensity");
  if (loc >= 0) glUniform1f(loc, intensity_);
  loc = glGetUniformLocation(prog, "uIblYaw");
  if (loc >= 0) glUniform1f(loc, yaw_);
}

void IblEnv::shutdown() {
  if (envTex_) glDeleteTextures(1, &envTex_);
  envTex_ = 0;
}

} // namespace aa
