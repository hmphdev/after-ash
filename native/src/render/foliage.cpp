/* GPU-instanced alpha-cutout foliage for After Ash (GLES 3.00).
 * Instancing + instance_custom_data pattern from godotengine/godot 3.x
 * drivers/gles3/shaders/scene.glsl (USE_INSTANCING, divisor-1 attributes),
 * crossed-quad cards from dgreenheck/ez-tree #meshLeaf (4 tris/card) +
 * markaren/threepp LeafStyle::CrossQuad/Frond, fwidth-widened alpha cutoff
 * with 0.25 floor from three.js alphatest_fragment / ashfall-native shaders.h,
 * and the phone-proven world-space wind field from ashfall-native shaders.h.
 */

#include "render/foliage.hpp"
#include "scene/fractal_tree.hpp"
#include <GLES3/gl3.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace aa {
namespace {

const char* kFoliageVSBody = R"GLSL(
precision highp float;
invariant gl_Position;
layout(location=0) in vec2 aPos;        /* x -0.5..0.5, y 0 root .. 1 tip */
layout(location=1) in vec2 aUv;         /* 0..1 within atlas cell */
layout(location=2) in vec4 iPosScale;   /* xyz world base, w height */
layout(location=3) in vec4 iTintPhase;  /* width, yaw, tint, phase */
layout(location=4) in float aQuad;      /* 0 or 1: crossed quad pair */

uniform highp mat4 uViewProj;
uniform highp float uWindTime;
uniform mediump float uGust;
uniform mediump float uWindScale;

out highp vec3 vWorldPos;
out mediump vec2 vUv;
out mediump vec3 vNrm;
out mediump vec4 vTint; /* x tint, y height fraction, z phase, w variant */

void main(){
  highp vec3 base = iPosScale.xyz;
  float h = iPosScale.w, w = iTintPhase.x, yaw = iTintPhase.y;
  float t = aPos.y;
  highp vec3 local;
#if FOLIAGE_KIND == 2
  /* Conifer bough card: horizontal axis + shallow folded roof (threepp Frond). */
  highp vec3 axis = vec3(cos(yaw), -0.20, sin(yaw));
  highp vec3 side = vec3(-sin(yaw), 0.0, cos(yaw));
  highp vec3 across = side + vec3(0.0, aQuad > 0.5 ? -0.34 : 0.34, 0.0);
  local = across * (aPos.x * w) + axis * (t * h);
  local.y -= 0.18 * h * t * t;
#else
  /* Dry grass / weed: crossed upright quads, 4 tris per tuft (ez-tree). */
  float a = yaw + (aQuad > 0.5 ? 1.5707963 : 0.0);
  highp vec3 right = vec3(cos(a), 0.0, sin(a));
  local = right * (aPos.x * w) + vec3(0.0, t * h, 0.0);
#endif
  highp vec3 wp = base + local;

  /* Phone-proven travelling gust + 2 cross waves, t^2 bend (ashfall-native). */
  highp vec2 p = base.xz;
  highp float gustField = 0.55 + 0.45 * sin(dot(p, vec2(0.031, 0.012)) - uWindTime * 0.33);
  highp float wave = sin(dot(p, vec2(0.16, 0.05)) - uWindTime * 1.1)
                   + 0.55 * sin(dot(p, vec2(0.07, -0.11)) - uWindTime * 0.7 + 1.7);
  highp float bh = fract(sin(dot(p, vec2(12.9898, 78.233)) + iTintPhase.w * 6.2832) * 43758.5453);
  highp float bend = (wave * 0.7 + 0.3 * sin(uWindTime * 2.1 + bh * 6.2832))
                   * (0.55 + 0.45 * uGust) * gustField;
  float t2 = t * t;
  wp.xz += vec2(0.85, 0.53) * (bend * uWindScale * 0.14 * t2);
  wp.y -= abs(bend) * uWindScale * 0.025 * t2;

  /* Deterministic 2x2 atlas cell selection from instance phase (no extra attr). */
  float pick = fract(iTintPhase.w * 5.31 + iTintPhase.z * 2.17);
#if FOLIAGE_KIND == 0
  int cell = int(floor(pick * 2.0));
#elif FOLIAGE_KIND == 1
  int cell = 2 + int(floor(pick * 2.0));
#else
  int cell = int(floor(pick * 4.0));
#endif
  float cu = float(cell & 1), cv = float(cell >> 1);
  vUv = (vec2(cu, cv) + aUv * 0.96 + 0.02) * 0.5;

#if FOLIAGE_KIND == 2
  vNrm = normalize(vec3(0.0, 0.92, 0.0) + vec3(cos(yaw) * 0.28, 0.0, sin(yaw) * 0.28));
#else
  float na = yaw + (aQuad > 0.5 ? 1.5707963 : 0.0);
  vNrm = normalize(vec3(cos(na) * 0.35, 0.88, sin(na) * 0.35));
#endif
  vTint = vec4(iTintPhase.z, t, iTintPhase.w, float(cell));
  vWorldPos = wp;
  gl_Position = uViewProj * vec4(wp, 1.0);
}
)GLSL";

const char* kFoliageFS = R"GLSL(#version 300 es
#ifdef __ANDROID__
precision mediump float;
#define HP highp
#else
precision highp float;
#define HP
#endif
uniform sampler2D uAtlas;
uniform HP vec3 uCamPos;
uniform HP vec3 uMoonDir;
uniform mediump vec3 uMoonColor;
uniform mediump float uMoonIntensity;
uniform mediump vec3 uSkyAmbient;
uniform mediump vec3 uGroundAmbient;
uniform mediump float uAmbientIntensity;
uniform mediump vec3 uFogColor;
uniform mediump float uFogDensity;
uniform mediump float uExposure;
uniform HP vec3 uFirePos;
uniform mediump vec3 uFireColor;
uniform mediump float uFireIntensity;
uniform mediump float uFireRange;
uniform mediump float uMaxDist;

in highp vec3 vWorldPos;
in mediump vec2 vUv;
in mediump vec3 vNrm;
in mediump vec4 vTint;
out mediump vec4 fragColor;

void main(){
  HP vec3 dv = uCamPos - vWorldPos;
  HP float vDist = sqrt(dot(dv, dv));
  /* Distance fade without blending: raise the alpha cutoff as cards recede. */
  float fade = 1.0 - smoothstep(uMaxDist * 0.68, uMaxDist, vDist);
  if (fade <= 0.0) discard;

  vec4 tex = texture(uAtlas, vUv);
  float alpha = tex.a;
  /* fwidth-widened alpha mask with a 0.25 floor (three.js / ashfall-native):
     antialiases the cutout edge without disabling depth writes. */
  float cutoff = max(0.5 - 0.5 * fwidth(alpha), 0.25) + (1.0 - fade) * 0.28;
  if (alpha < cutoff) discard;

  vec3 N = normalize(vNrm);
  vec3 albedo = tex.rgb * mix(vec3(0.78, 0.86, 1.05),
                              vec3(1.14, 1.02, 0.86), vTint.x);
  vec3 hemi = mix(uGroundAmbient, uSkyAmbient, N.y * 0.5 + 0.5) * uAmbientIntensity;
  vec3 col = albedo * (hemi * 3.1 + vec3(0.012, 0.016, 0.024));
  float ndl = max(dot(N, uMoonDir), 0.0);
  col += albedo * uMoonColor * uMoonIntensity * (0.28 + 0.72 * ndl) * 0.55;

  if (uFireIntensity > 0.0) {
    HP vec3 Lp = uFirePos - vWorldPos;
    HP float d2 = dot(Lp, Lp);
    float rng = max(uFireRange, 0.001);
    if (d2 < rng * rng && d2 > 1e-6) {
      HP float d = sqrt(d2);
      float w = 1.0 - d / rng; w *= w;
      float att = uFireIntensity * w / (1.0 + d2 * (3.0 / (rng * rng)));
      float fnl = max(dot(N, Lp / d), 0.0);
      col += albedo * uFireColor * att * (0.22 + 0.78 * fnl);
    }
  }

#ifdef __ANDROID__
  /* w15-perf: rational fade instead of exp() on Adreno. */
  float fd = uFogDensity * vDist;
  float ff = clamp(fd * fd / (1.0 + fd * fd), 0.0, 1.0);
#else
  float fd = uFogDensity * vDist;
  float ff = clamp(1.0 - exp(-fd * fd), 0.0, 1.0);
#endif
  vec3 x = mix(col, uFogColor, ff) * uExposure;
  /* Narkowicz ACES + sRGB encode; sqrt() on Android (renderer.cpp mobile). */
  vec3 tm = clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
#ifdef __ANDROID__
  fragColor = vec4(sqrt(tm), 1.0);
#else
  vec3 hi = 1.055 * pow(tm, vec3(0.41666666)) - 0.055;
  vec3 lo = tm * 12.92;
  fragColor = vec4(mix(hi, lo, step(tm, vec3(0.0031308))), 1.0);
#endif
}
)GLSL";

unsigned compileShader(unsigned type, const char* src, std::string* err) {
  unsigned s = glCreateShader(type);
  glShaderSource(s, 1, &src, nullptr);
  glCompileShader(s);
  GLint ok = 0;
  glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) {
    char log[1024] = {};
    glGetShaderInfoLog(s, sizeof(log) - 1, nullptr, log);
    if (err) *err = std::string("Foliage shader: ") + log;
    glDeleteShader(s);
    return 0;
  }
  return s;
}

} // namespace

void FoliageSystem::buildCardGeometry() {
  /* Two crossed unit cards sharing the quad VBO (8 verts / 12 indices).
     aPos.x -0.5..0.5, aPos.y 0..1, aUv 0..1, aQuad 0/1. */
  const float v[8][5] = {
      {-0.5f, 0.f, 0.f, 0.f, 0.f}, {0.5f, 0.f, 1.f, 0.f, 0.f},
      {0.5f, 1.f, 1.f, 1.f, 0.f},  {-0.5f, 1.f, 0.f, 1.f, 0.f},
      {-0.5f, 0.f, 0.f, 0.f, 1.f}, {0.5f, 0.f, 1.f, 0.f, 1.f},
      {0.5f, 1.f, 1.f, 1.f, 1.f},  {-0.5f, 1.f, 0.f, 1.f, 1.f},
  };
  const uint16_t idx[12] = {
      0, 1, 2, 0, 2, 3,
      4, 5, 6, 4, 6, 7,
  };
  glGenBuffers(1, &cardVbo_);
  glBindBuffer(GL_ARRAY_BUFFER, cardVbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STATIC_DRAW);
  glGenBuffers(1, &cardIbo_);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cardIbo_);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(idx), idx, GL_STATIC_DRAW);
}

unsigned FoliageSystem::uploadCutout(const Image& img) const {
  if (img.empty()) return 0;
  unsigned tex = 0;
  glGenTextures(1, &tex);
  glBindTexture(GL_TEXTURE_2D, tex);
  /* Atlas colours are authored as sRGB; GL_SRGB8_ALPHA8 decodes RGB while
     keeping the alpha coverage linear. */
  glTexImage2D(GL_TEXTURE_2D, 0, GL_SRGB8_ALPHA8, img.w, img.h, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());

  /* Coverage-preserving mip chain: box-filter RGBA, then rescale alpha by the
     ratio of the level-0 top-decile alpha to this level's top decile, so the
     opaque needle/blade cores stay above the 0.25 fwidth cutoff instead of
     averaging away to empty cards in the distance. */
  auto topAlpha = [](const uint8_t* p, int w, int h) {
    std::vector<uint8_t> a;
    a.reserve((size_t)w * h);
    for (size_t i = 0; i < (size_t)w * h; ++i) a.push_back(p[i * 4 + 3]);
    std::sort(a.begin(), a.end());
    const int k = std::max(1, (int)a.size() / 20);
    float s = 0.f;
    for (int i = (int)a.size() - k; i < (int)a.size(); ++i) s += a[i];
    return s / (float)k;
  };
  const uint8_t* prev = img.rgba.data();
  int pw = img.w, ph = img.h;
  const float baseTop = topAlpha(prev, pw, ph);
  int level = 1;
  while (pw > 1 || ph > 1) {
    const int nw = std::max(1, pw / 2), nh = std::max(1, ph / 2);
    std::vector<uint8_t> dst((size_t)nw * nh * 4, 0);
    for (int y = 0; y < nh; ++y)
      for (int x = 0; x < nw; ++x) {
        float sum[4] = {0, 0, 0, 0};
        int n = 0;
        for (int dy = 0; dy < 2; ++dy)
          for (int dx = 0; dx < 2; ++dx) {
            const int sx = std::min(pw - 1, x * 2 + dx);
            const int sy = std::min(ph - 1, y * 2 + dy);
            const uint8_t* p = &prev[((size_t)sy * pw + sx) * 4];
            for (int k = 0; k < 4; ++k) sum[k] += p[k];
            ++n;
          }
        uint8_t* q = &dst[((size_t)y * nw + x) * 4];
        for (int k = 0; k < 3; ++k) q[k] = (uint8_t)(sum[k] / n);
        q[3] = (uint8_t)clampf(sum[3] / n, 0.f, 255.f);
      }
    const float gain = clampf(baseTop / std::max(topAlpha(dst.data(), nw, nh), 1.f), 1.f, 8.f);
    if (gain > 1.01f)
      for (size_t i = 0; i < dst.size() / 4; ++i)
        dst[i * 4 + 3] = (uint8_t)clampf(dst[i * 4 + 3] * gain, 0.f, 255.f);
    glTexImage2D(GL_TEXTURE_2D, level, GL_SRGB8_ALPHA8, nw, nh, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, dst.data());
    prev = dst.data();
    pw = nw; ph = nh; ++level;
  }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return tex;
}

bool FoliageSystem::buildProgram(Kind kind, std::string* err) {
  const std::string vsSrc = std::string("#version 300 es\n#define FOLIAGE_KIND ") +
                            std::to_string((int)kind) + "\n" + kFoliageVSBody;
  const char* vsPtr = vsSrc.c_str();
  unsigned vs = compileShader(GL_VERTEX_SHADER, vsPtr, err);
  if (!vs) return false;
  unsigned fs = compileShader(GL_FRAGMENT_SHADER, kFoliageFS, err);
  if (!fs) { glDeleteShader(vs); return false; }
  unsigned p = glCreateProgram();
  glAttachShader(p, vs); glAttachShader(p, fs);
  glLinkProgram(p);
  glDeleteShader(vs); glDeleteShader(fs);
  GLint ok = 0;
  glGetProgramiv(p, GL_LINK_STATUS, &ok);
  if (!ok) {
    char log[1024] = {};
    glGetProgramInfoLog(p, sizeof(log) - 1, nullptr, log);
    if (err) *err = std::string("Foliage link: ") + log;
    glDeleteProgram(p);
    return false;
  }
  prog_[kind] = p;
#ifdef __ANDROID__
  Locs& L = locs_[kind];
  L.atlas = glGetUniformLocation(p, "uAtlas");
  L.viewProj = glGetUniformLocation(p, "uViewProj");
  L.windTime = glGetUniformLocation(p, "uWindTime");
  L.gust = glGetUniformLocation(p, "uGust");
  L.windScale = glGetUniformLocation(p, "uWindScale");
  L.camPos = glGetUniformLocation(p, "uCamPos");
  L.moonDir = glGetUniformLocation(p, "uMoonDir");
  L.moonColor = glGetUniformLocation(p, "uMoonColor");
  L.moonIntensity = glGetUniformLocation(p, "uMoonIntensity");
  L.skyAmbient = glGetUniformLocation(p, "uSkyAmbient");
  L.groundAmbient = glGetUniformLocation(p, "uGroundAmbient");
  L.ambientIntensity = glGetUniformLocation(p, "uAmbientIntensity");
  L.fogColor = glGetUniformLocation(p, "uFogColor");
  L.fogDensity = glGetUniformLocation(p, "uFogDensity");
  L.exposure = glGetUniformLocation(p, "uExposure");
  L.firePos = glGetUniformLocation(p, "uFirePos");
  L.fireColor = glGetUniformLocation(p, "uFireColor");
  L.fireIntensity = glGetUniformLocation(p, "uFireIntensity");
  L.fireRange = glGetUniformLocation(p, "uFireRange");
  L.maxDist = glGetUniformLocation(p, "uMaxDist");
#endif
  return true;
}

bool FoliageSystem::init(std::string* err) {
  if (init_) return true;
  buildCardGeometry();
  for (int k = 0; k < KindCount; ++k) {
    if (!buildProgram((Kind)k, err)) { shutdown(); return false; }
    glGenVertexArrays(1, &vao_[k]);
    glBindVertexArray(vao_[k]);
    glBindBuffer(GL_ARRAY_BUFFER, cardVbo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, cardIbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)8);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)16);
    glGenBuffers(1, &instVbo_[k]);
    glBindBuffer(GL_ARRAY_BUFFER, instVbo_[k]);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glVertexAttribDivisor(2, 1);
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)16);
    glVertexAttribDivisor(3, 1);
    glBindVertexArray(0);
    counts_[k] = 0;
  }
  Image grass = makeGrassCutoutAtlas(7331);
  atlas_[Grass] = uploadCutout(grass);
  atlas_[Weed] = atlas_[Grass]; /* shared atlas, distinct cells + wind + tint */
  Image needles = makeNeedleCutoutAtlas(1337);
  atlas_[Needles] = uploadCutout(needles);
  init_ = true;
  return true;
}

void FoliageSystem::shutdown() {
  for (int k = 0; k < KindCount; ++k) {
    if (vao_[k]) glDeleteVertexArrays(1, &vao_[k]);
    if (instVbo_[k]) glDeleteBuffers(1, &instVbo_[k]);
    if (prog_[k]) glDeleteProgram(prog_[k]);
  }
  if (atlas_[Grass]) glDeleteTextures(1, &atlas_[Grass]);
  if (atlas_[Needles]) glDeleteTextures(1, &atlas_[Needles]);
  if (cardVbo_) glDeleteBuffers(1, &cardVbo_);
  if (cardIbo_) glDeleteBuffers(1, &cardIbo_);
  for (int k = 0; k < KindCount; ++k) {
    vao_[k] = instVbo_[k] = prog_[k] = atlas_[k] = 0;
    counts_[k] = 0;
  }
  cardVbo_ = cardIbo_ = 0;
  init_ = false;
}

void FoliageSystem::upload(Kind kind, const std::vector<float>& instances) {
  if (!init_ || kind < 0 || kind >= KindCount) return;
  counts_[kind] = instances.size() / 8;
  glBindBuffer(GL_ARRAY_BUFFER, instVbo_[kind]);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(instances.size() * sizeof(float)),
               instances.empty() ? nullptr : instances.data(), GL_STATIC_DRAW);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void FoliageSystem::draw(const Mat4& viewProj, const Vec3& camPos,
                         float windTime, float gust) {
  if (!init_) return;
  GLint prevProg = 0, prevVao = 0, prevCull = 0, prevBlend = 0;
  GLint prevDepth = 0, prevActiveTex = 0, prevTex = 0;
  GLboolean prevDepthMask = GL_TRUE;
  glGetIntegerv(GL_CURRENT_PROGRAM, &prevProg);
  glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prevVao);
  glGetIntegerv(GL_CULL_FACE, &prevCull);
  glGetIntegerv(GL_BLEND, &prevBlend);
  glGetIntegerv(GL_DEPTH_TEST, &prevDepth);
  glGetBooleanv(GL_DEPTH_WRITEMASK, &prevDepthMask);
  glGetIntegerv(GL_ACTIVE_TEXTURE, &prevActiveTex);
  glActiveTexture(GL_TEXTURE0);
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTex);

  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);   /* opaque cutout: early-Z stays enabled */
  glDisable(GL_CULL_FACE);
  glActiveTexture(GL_TEXTURE0);

  const float windScale[KindCount] = {1.f, 1.15f, .32f};
  for (int k = 0; k < KindCount; ++k) {
    if (counts_[k] == 0 || !prog_[k] || !atlas_[k]) continue;
    unsigned p = prog_[k];
    glUseProgram(p);
    glBindTexture(GL_TEXTURE_2D, atlas_[k]);
#ifdef __ANDROID__
    const Locs& L = locs_[k];
    if (L.atlas >= 0) glUniform1i(L.atlas, 0);
    if (L.viewProj >= 0) glUniformMatrix4fv(L.viewProj, 1, GL_FALSE, viewProj.m);
    if (L.windTime >= 0) glUniform1f(L.windTime, windTime);
    if (L.gust >= 0) glUniform1f(L.gust, gust);
    if (L.windScale >= 0) glUniform1f(L.windScale, windScale[k]);
    if (L.camPos >= 0) glUniform3fv(L.camPos, 1, &camPos.x);
    if (L.moonDir >= 0) glUniform3fv(L.moonDir, 1, &lighting_.moonDir.x);
    if (L.moonColor >= 0) glUniform3fv(L.moonColor, 1, &lighting_.moonColor.x);
    if (L.moonIntensity >= 0) glUniform1f(L.moonIntensity, lighting_.moonIntensity);
    if (L.skyAmbient >= 0) glUniform3fv(L.skyAmbient, 1, &lighting_.skyAmbient.x);
    if (L.groundAmbient >= 0) glUniform3fv(L.groundAmbient, 1, &lighting_.groundAmbient.x);
    if (L.ambientIntensity >= 0) glUniform1f(L.ambientIntensity, lighting_.ambientIntensity);
    if (L.fogColor >= 0) glUniform3fv(L.fogColor, 1, &lighting_.fogColor.x);
    if (L.fogDensity >= 0) glUniform1f(L.fogDensity, lighting_.fogDensity);
    if (L.exposure >= 0) glUniform1f(L.exposure, lighting_.exposure);
    if (L.firePos >= 0) glUniform3fv(L.firePos, 1, &lighting_.firePos.x);
    if (L.fireColor >= 0) glUniform3fv(L.fireColor, 1, &lighting_.fireColor.x);
    if (L.fireIntensity >= 0) glUniform1f(L.fireIntensity, lighting_.fireIntensity);
    if (L.fireRange >= 0) glUniform1f(L.fireRange, lighting_.fireRange);
    if (L.maxDist >= 0) glUniform1f(L.maxDist, lighting_.maxDistance);
#else
    glUniform1i(glGetUniformLocation(p, "uAtlas"), 0);
    glUniformMatrix4fv(glGetUniformLocation(p, "uViewProj"), 1, GL_FALSE, viewProj.m);
    glUniform1f(glGetUniformLocation(p, "uWindTime"), windTime);
    glUniform1f(glGetUniformLocation(p, "uGust"), gust);
    glUniform1f(glGetUniformLocation(p, "uWindScale"), windScale[k]);
    glUniform3fv(glGetUniformLocation(p, "uCamPos"), 1, &camPos.x);
    glUniform3fv(glGetUniformLocation(p, "uMoonDir"), 1, &lighting_.moonDir.x);
    glUniform3fv(glGetUniformLocation(p, "uMoonColor"), 1, &lighting_.moonColor.x);
    glUniform1f(glGetUniformLocation(p, "uMoonIntensity"), lighting_.moonIntensity);
    glUniform3fv(glGetUniformLocation(p, "uSkyAmbient"), 1, &lighting_.skyAmbient.x);
    glUniform3fv(glGetUniformLocation(p, "uGroundAmbient"), 1, &lighting_.groundAmbient.x);
    glUniform1f(glGetUniformLocation(p, "uAmbientIntensity"), lighting_.ambientIntensity);
    glUniform3fv(glGetUniformLocation(p, "uFogColor"), 1, &lighting_.fogColor.x);
    glUniform1f(glGetUniformLocation(p, "uFogDensity"), lighting_.fogDensity);
    glUniform1f(glGetUniformLocation(p, "uExposure"), lighting_.exposure);
    glUniform3fv(glGetUniformLocation(p, "uFirePos"), 1, &lighting_.firePos.x);
    glUniform3fv(glGetUniformLocation(p, "uFireColor"), 1, &lighting_.fireColor.x);
    glUniform1f(glGetUniformLocation(p, "uFireIntensity"), lighting_.fireIntensity);
    glUniform1f(glGetUniformLocation(p, "uFireRange"), lighting_.fireRange);
    glUniform1f(glGetUniformLocation(p, "uMaxDist"), lighting_.maxDistance);
#endif

    glBindVertexArray(vao_[k]);
    glDrawElementsInstanced(GL_TRIANGLES, 12, GL_UNSIGNED_SHORT, nullptr,
                            (GLsizei)counts_[k]);
  }

  glBindVertexArray(prevVao);
  glBindTexture(GL_TEXTURE_2D, prevTex);
  glActiveTexture(prevActiveTex);
  glUseProgram((unsigned)prevProg);
  if (prevCull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
  if (prevBlend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
  if (prevDepth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
  glDepthMask(prevDepthMask);
}

} // namespace aa
