#include "render/postfx.hpp"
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

/* ARM Mali SDK Bloom bright-pass (MIN_LUMINANCE 0.9) with a soft-knee gate. */
const char* kBrightFS = R"GLSL(
#ifdef AA_INPUT_DISPLAY
precision mediump float;
#else
precision highp float;
#endif
uniform sampler2D uScene;
uniform float uExposure;
uniform float uThreshold;
in highp vec2 vUv;
out vec4 oColor;
void main() {
  vec3 c = texture(uScene, vUv).rgb;
#ifdef AA_INPUT_DISPLAY
  vec3 s = c;
#else
  vec3 s = c * uExposure;
#endif
  float lum = dot(s, vec3(0.2125, 0.7154, 0.0721));
  float knee = max(lum - uThreshold, 0.0) / max(lum, 1e-4);
  oColor = vec4(s * knee, 1.0);
}
)GLSL";

/* ARM Mali SDK Bloom separable Gaussian (6 taps: +/-1, +/-2, +/-3 texels). */
const char* kBlurFS = R"GLSL(
precision mediump float;
uniform sampler2D uTex;
uniform highp vec2 uStep;
in highp vec2 vUv;
out vec4 oColor;
void main() {
  vec3 c = texture(uTex, vUv + uStep * 1.0).rgb * 0.2270270270;
  c += texture(uTex, vUv - uStep * 1.0).rgb * 0.2270270270;
  c += texture(uTex, vUv + uStep * 2.0).rgb * 0.3162162162;
  c += texture(uTex, vUv - uStep * 2.0).rgb * 0.3162162162;
  c += texture(uTex, vUv + uStep * 3.0).rgb * 0.0702702703;
  c += texture(uTex, vUv - uStep * 3.0).rgb * 0.0702702703;
  oColor = vec4(c, 1.0);
}
)GLSL";

const char* kDownFS = R"GLSL(
precision mediump float;
uniform sampler2D uTex;
uniform highp vec2 uTexel;
in highp vec2 vUv;
out vec4 oColor;
void main() {
  vec3 c = texture(uTex, vUv + vec2(-uTexel.x, -uTexel.y)).rgb;
  c += texture(uTex, vUv + vec2( uTexel.x, -uTexel.y)).rgb;
  c += texture(uTex, vUv + vec2(-uTexel.x,  uTexel.y)).rgb;
  c += texture(uTex, vUv + vec2( uTexel.x,  uTexel.y)).rgb;
  oColor = vec4(c * 0.25, 1.0);
}
)GLSL";

/* Composite: linear HDR + bloom -> ACES fitted + sRGB, or display-space add.
   aaAcesFitted / aaLinearToSrgb / aaScreenDither come from acesChunk(). */
const char* kCompositeFS = R"GLSL(
precision highp float;
uniform sampler2D uScene;
uniform sampler2D uBloom1;
uniform sampler2D uBloom2;
uniform float uBloomStrength;
uniform float uBloom2Weight;
uniform float uExposure;
uniform float uTime;
in highp vec2 vUv;
out vec4 oColor;
)GLSL";

const char* kCompositeBodyLinear = R"GLSL(
void main() {
  vec3 hdr = max(texture(uScene, vUv).rgb, vec3(0.0)) * uExposure;
  vec3 bloom = texture(uBloom1, vUv).rgb + uBloom2Weight * texture(uBloom2, vUv).rgb;
  vec3 c = hdr + bloom * uBloomStrength;
  c = aaAcesFitted(max(c, vec3(0.0)), 1.0);
  c = aaLinearToSrgb(clamp(c, 0.0, 1.0));
  c += aaScreenDither(gl_FragCoord.xy + vec2(uTime * 13.7, uTime * 7.3)) * (1.0 / 255.0);
  oColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)GLSL";

const char* kCompositeBodyDisplay = R"GLSL(
void main() {
  vec3 c = texture(uScene, vUv).rgb;
  vec3 bloom = texture(uBloom1, vUv).rgb + uBloom2Weight * texture(uBloom2, vUv).rgb;
  c += bloom * uBloomStrength;
  oColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)GLSL";

/* FXAA 3.11 console (G3D patches), ES3-hardened from Filament fxaa.fs.
   FXAA_GREEN_AS_LUMA=1: input ldr_ is non-linear sRGB RGBA8. */
const char* kFxaaFS = R"GLSL(
#ifdef AA_MOBILE
precision mediump float;
#else
precision highp float;
#endif
#define FxaaFloat float
#define FxaaFloat2 vec2
#define FxaaFloat4 vec4
#define FxaaBool bool
#define FxaaTex sampler2D
#define FxaaSat(x) clamp(x, 0.0, 1.0)
#define G3D_FXAA_PATCHES 1
#define FXAA_GREEN_AS_LUMA 1
#define MEDIUMP_FLT_MIN 0.00006103515625
// Workaround for Adreno/Pixel3 driver bug (Filament #732).
vec4 lerp(const vec4 x, const vec4 y, float a) { return x * (1.0 - a) + y * a; }
#define FxaaLuma(rgba) (rgba).y

uniform sampler2D uFxAATex;
uniform highp vec2 uRcpFrame;
uniform float uFxaaStrength;
in highp vec2 vUv;
out vec4 oColor;
#define FxaaTexTop(t, p) textureLod(t, (p) * uRcpFrame, 0.0)

FxaaFloat4 fxaa(
    highp FxaaFloat2 pos,
    highp FxaaFloat4 fxaaConsolePosPos,
    FxaaTex tex,
    highp FxaaFloat2 fxaaConsoleRcpFrameOpt,
    highp FxaaFloat2 fxaaConsoleRcpFrameOpt2,
    FxaaFloat fxaaConsoleEdgeSharpness,
    FxaaFloat fxaaConsoleEdgeThreshold,
    FxaaFloat fxaaConsoleEdgeThresholdMin
) {
    FxaaFloat lumaNw = FxaaLuma(FxaaTexTop(tex, fxaaConsolePosPos.xy));
    FxaaFloat lumaSw = FxaaLuma(FxaaTexTop(tex, fxaaConsolePosPos.xw));
    FxaaFloat lumaNe = FxaaLuma(FxaaTexTop(tex, fxaaConsolePosPos.zy));
    FxaaFloat lumaSe = FxaaLuma(FxaaTexTop(tex, fxaaConsolePosPos.zw));
    FxaaFloat4 rgbyM = FxaaTexTop(tex, pos.xy);
    FxaaFloat lumaM = FxaaLuma(rgbyM);
    FxaaFloat lumaMaxNwSw = max(lumaNw, lumaSw);
    FxaaFloat lumaMinNwSw = min(lumaNw, lumaSw);
    FxaaFloat lumaMaxNeSe = max(lumaNe, lumaSe);
    FxaaFloat lumaMinNeSe = min(lumaNe, lumaSe);
    FxaaFloat lumaMax = max(lumaMaxNeSe, lumaMaxNwSw);
    FxaaFloat lumaMin = min(lumaMinNeSe, lumaMinNwSw);
    FxaaFloat lumaMaxScaled = lumaMax * fxaaConsoleEdgeThreshold;
    FxaaFloat lumaMinM = min(lumaMin, lumaM);
    FxaaFloat lumaMaxScaledClamped = max(fxaaConsoleEdgeThresholdMin, lumaMaxScaled);
    FxaaFloat lumaMaxM = max(lumaMax, lumaM);
    FxaaFloat lumaMaxSubMinM = lumaMaxM - lumaMinM;
    if (lumaMaxSubMinM < lumaMaxScaledClamped) { return rgbyM; }
    FxaaFloat dirSwMinusNe = lumaSw - lumaNe;
    FxaaFloat dirSeMinusNw = lumaSe - lumaNw;
    FxaaFloat2 dir = FxaaFloat2(
        dirSwMinusNe + dirSeMinusNw,
        dirSwMinusNe - dirSeMinusNw
    );
    FxaaFloat dirLength = length(dir.xy);
    if (dirLength < MEDIUMP_FLT_MIN) { return rgbyM; }
    FxaaFloat2 dir1 = dir.xy / dirLength;
    FxaaFloat4 rgbyN1 = FxaaTexTop(tex, pos.xy - dir1 * fxaaConsoleRcpFrameOpt.xy);
    FxaaFloat4 rgbyP1 = FxaaTexTop(tex, pos.xy + dir1 * fxaaConsoleRcpFrameOpt.xy);
    FxaaFloat dirAbsMinTimesC = max(abs(dir1.x), abs(dir1.y)) * fxaaConsoleEdgeSharpness * 0.015;
    FxaaFloat2 dir2 = dir1.xy * min(lumaMaxSubMinM / dirAbsMinTimesC, 3.0);
    FxaaFloat4 rgbyN2 = FxaaTexTop(tex, pos.xy - dir2 * fxaaConsoleRcpFrameOpt2.xy);
    FxaaFloat4 rgbyP2 = FxaaTexTop(tex, pos.xy + dir2 * fxaaConsoleRcpFrameOpt2.xy);
    FxaaFloat4 rgbyA = rgbyN1 + rgbyP1;
    FxaaFloat4 rgbyB = ((rgbyN2 + rgbyP2) * 0.25) + (rgbyA * 0.25);
    FxaaBool twoTap = (FxaaLuma(rgbyB) < lumaMin) || (FxaaLuma(rgbyB) > lumaMax);
    if (twoTap) { rgbyB.xyz = rgbyA.xyz * 0.5; }
    rgbyB = lerp(rgbyB, rgbyM, 0.25);
    return rgbyB;
}
void main() {
  if (uFxaaStrength <= 0.0) {
    oColor = vec4(texture(uFxAATex, vUv).rgb, 1.0);
    return;
  }
  highp vec2 pos = gl_FragCoord.xy;
  vec4 aa = fxaa(pos, vec4(pos - vec2(0.5), pos + vec2(0.5)), uFxAATex,
                 uRcpFrame, 2.0 * uRcpFrame, 8.0, 0.08, 0.04);
  vec3 orig = texture(uFxAATex, vUv).rgb;
  oColor = vec4(mix(orig, clamp(aa.rgb, 0.0, 1.0), clamp(uFxaaStrength, 0.0, 1.0)), 1.0);
}
)GLSL";

/* Spliceable ACES chunk. tonemap_aces_fitted from Godot 3.x tonemap.glsl
   (MIT; adapted from BakingLab ACES.hlsl), plus compact Narkowicz ACES and
   Alex Vlachos / Godot screen-space dither. */
const char* kAcesChunk = R"GLSL(
#define AA_ACES_PI 3.14159265
vec3 aaAcesFitted(vec3 color, float white) {
  const float exposure_bias = 1.8;
  const float A = 0.0245786;
  const float B = 0.000090537;
  const float C = 0.983729;
  const float D = 0.432951;
  const float E = 0.238081;
  const mat3 rgb_to_rrt = mat3(
      vec3(0.59719 * exposure_bias, 0.35458 * exposure_bias, 0.04823 * exposure_bias),
      vec3(0.07600 * exposure_bias, 0.90834 * exposure_bias, 0.01566 * exposure_bias),
      vec3(0.02840 * exposure_bias, 0.13383 * exposure_bias, 0.83777 * exposure_bias));
  const mat3 odt_to_rgb = mat3(
      vec3( 1.60475, -0.53108, -0.07367),
      vec3(-0.10208,  1.10813, -0.00605),
      vec3(-0.00327, -0.07276,  1.07602));
  color = max(color, vec3(0.0)) * rgb_to_rrt;
  vec3 t = (color * (color + A) - B) / (color * (C * color + D) + E);
  t *= odt_to_rgb;
  white *= exposure_bias;
  float wt = (white * (white + A) - B) / (white * (C * white + D) + E);
  return clamp(t / max(wt, 1e-5), 0.0, 1.0);
}
// Cheaper local alternative (Stephen Hill / Krzysztof Narkowicz fit).
vec3 aaAcesFast(vec3 x) {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
vec3 aaLinearToSrgb(vec3 c) {
  c = max(c, vec3(0.0));
  return mix(1.055 * pow(c, vec3(0.41666667)) - 0.055,
             12.92 * c, lessThanEqual(c, vec3(0.0031308)));
}
vec3 aaScreenDither(highp vec2 fragCoord) {
  vec3 d = vec3(dot(vec2(171.0, 231.0), fragCoord));
  return fract(d / vec3(103.0, 71.0, 97.0)) - 0.5;
}
)GLSL";

/* Spliceable atmospheric scattering / height fog chunk.
   Beer-Lambert height fog integral from Filament surface_fog.fs (Apache-2.0),
   ground-hugging height term from Godot 3.x scene.glsl (MIT), analytic
   Rayleigh/Mie-inspired night horizon glow (no loops, no texture fetches,
   Preetham-style coefficients from three.js r180 Sky.js, MIT).
   Returns premultiplied linear fog radiance in .rgb and opacity in .a;
   apply as: color.rgb = color.rgb * (1.0 - fog.a) + fog.rgb.
   Uniform contract (all highp, caller uploads once per frame):
     uFogColor, uFogCamPos, uFogMoonDir (unit, toward moon),
     uFogMoonColor (cool blue inscatter), uFogFirePos, uFogFireColor (warm),
     uFogDensity (1/m at uFogHeight), uFogHeightFalloff (1/m),
     uFogHeight (world Y), uFogStart (m), uFogMaxOpacity, uFogStrength. */
const char* kFogChunk = R"GLSL(
vec3 aaNightSkyGlow(highp vec3 dir, highp vec3 moonDir, vec3 moonColor) {
  highp float cosT = clamp(dot(dir, normalize(moonDir)), 0.0, 1.0);
  // Rayleigh-like (1 + cos^2) fill + tight mie forward lobe; no LUT or loop.
  float rayleigh = 0.75 * (1.0 + cosT * cosT);
  float mie = pow(cosT, 8.0) * 0.35 + pow(cosT, 64.0) * 0.65;
  float horizon = exp(-abs(dir.y) * 3.2) * (1.0 - 0.55 * clamp(dir.y, 0.0, 1.0));
  return moonColor * (rayleigh * 0.10 + mie * 0.55) * horizon;
}
vec4 aaComputeFog(highp vec3 worldPos) {
  highp vec3 view = worldPos - uFogCamPos;
  highp float d = length(view);
  if (uFogStrength <= 0.0 || d < uFogStart) return vec4(0.0);
  highp vec3 dir = view / max(d, 1e-4);

  // Closed-form integral of exp(-falloff * (y - fogHeight)) along the ray
  // (Filament surface_fog.fs: fogOpticalPathAtOneMeter).
  highp float falloff = uFogHeightFalloff;
  highp float densityAtCam = uFogDensity * exp(-falloff * (uFogCamPos.y - uFogHeight));
  highp float fh = falloff * view.y;
  highp float opticalAtOneMeter = abs(fh) > 0.00125
      ? densityAtCam * (exp(fh) - 1.0) / fh
      : densityAtCam;
  highp float opticalPath = opticalAtOneMeter * max(d - uFogStart, 0.0);
  float transmittance = exp(-opticalPath);

  // Godot scene.glsl ground-hugging height fog blended with Beer-Lambert.
  float groundLayer = 1.0 - smoothstep(uFogHeight - 2.0, uFogHeight + 6.0, worldPos.y);
  float opacity = min(uFogMaxOpacity,
      max(1.0 - transmittance, (1.0 - transmittance) * (0.55 + 0.45 * groundLayer)));

  // Cool blue moon/sky haze + analytic night horizon scatter.
  float horizonW = 0.65 + 0.35 * exp(-abs(view.y) * 0.06);
  vec3 fogRgb = uFogColor * horizonW;
  fogRgb += aaNightSkyGlow(dir, uFogMoonDir, uFogMoonColor) * (1.0 - transmittance);
  fogRgb += uFogMoonColor * pow(max(dot(dir, normalize(uFogMoonDir)), 0.0), 8.0)
                         * (1.0 - transmittance) * 0.28;
  /* w16-shading: layered blue-grey distance haze. A ground-hugging stratum
     plus a broad mid-air veil keeps arches, far ridges and the abyss receding
     into luminous cold air instead of flattening to black; gated by the same
     (1 - transmittance) and uFogStrength so all fog knobs stay authoritative. */
  float stratum = exp(-abs(view.y) * 0.16) * (0.72 + 0.28 * cos(view.y * 0.42));
  float veil = 0.35 + 0.65 * stratum;
  fogRgb += (uFogMoonColor * 0.16 + uFogColor * 0.28) * veil
                         * (1.0 - transmittance);

  // Warm fire in-scatter, localized around the fire position along the view ray.
  highp vec3 toFire = uFogFirePos - uFogCamPos;
  highp float along = clamp(dot(toFire, view) / max(dot(view, view), 1e-4), 0.0, 1.0);
  highp vec3 closest = uFogCamPos + view * along;
  float fireD2 = dot(closest - uFogFirePos, closest - uFogFirePos);
  float fireGlow = exp(-fireD2 * 0.018) * (1.0 - exp(-d * 0.06));
  fogRgb += uFogFireColor * fireGlow * 0.42;

  fogRgb *= uFogStrength;
  return vec4(fogRgb * opacity, opacity * uFogStrength);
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

void bindTex(unsigned prog, const char* name, unsigned tex, int unit) {
  glActiveTexture(GL_TEXTURE0 + unit);
  glBindTexture(GL_TEXTURE_2D, tex);
  GLint loc = glGetUniformLocation(prog, name);
  if (loc >= 0) glUniform1i(loc, unit);
}

} // namespace

const char* PostFx::acesChunk() { return kAcesChunk; }
const char* PostFx::fogChunk() { return kFogChunk; }

bool PostFx::init(std::string* err) {
  shutdown();
  const char* exts = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
  hdr_ = wantHdr_ && exts && std::strstr(exts, "GL_EXT_color_buffer_float") != nullptr;

  // Two bright-pass variants: linear-HDR and display-encoded input.
  progBright_ = linkProgram(kBrightFS, err, "PostFx brightLinear");
  std::string brightDef = "#define AA_INPUT_DISPLAY 1\n";
  progBrightDisplay_ = linkProgram((brightDef + kBrightFS).c_str(), err, "PostFx brightDisplay");

  progBlur_ = linkProgram(kBlurFS, err, "PostFx blur");
  progDown_ = linkProgram(kDownFS, err, "PostFx downsample");
  std::string compA = std::string(kCompositeFS) + kAcesChunk + kCompositeBodyLinear;
  std::string compB = std::string(kCompositeFS) + kAcesChunk + kCompositeBodyDisplay;
  progComposite_ = linkProgram(compA.c_str(), err, "PostFx compositeLinear");
  progCompositeDisplay_ = linkProgram(compB.c_str(), err, "PostFx compositeDisplay");
  progFxaa_ = linkProgram(kFxaaFS, err, "PostFx fxaa");
  if (!progBright_ || !progBrightDisplay_ || !progBlur_ || !progDown_ ||
      !progComposite_ || !progCompositeDisplay_ || !progFxaa_) {
    shutdown();
    return false;
  }
  glGenVertexArrays(1, &vao_);
  if (!vao_) { if (err) *err = "PostFx: glGenVertexArrays failed"; shutdown(); return false; }
  if (err) err->clear();
  return true;
}

bool PostFx::makeTarget(Target& t, int w, int h, bool hdr, std::string* err) {
  t.tex = t.fbo = 0; t.w = w; t.h = h;
  glGenTextures(1, &t.tex);
  glBindTexture(GL_TEXTURE_2D, t.tex);
  if (hdr) {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
  } else {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &t.fbo);
  glBindFramebuffer(GL_FRAMEBUFFER, t.fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, t.tex, 0);
  GLint status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  if (status != GL_FRAMEBUFFER_COMPLETE) {
    freeTarget(t);
    if (err) *err = "PostFx: FBO incomplete";
    return false;
  }
  return true;
}

void PostFx::freeTarget(Target& t) {
  if (t.tex) glDeleteTextures(1, &t.tex);
  if (t.fbo) glDeleteFramebuffers(1, &t.fbo);
  t.tex = t.fbo = 0; t.w = t.h = 0;
}

bool PostFx::resize(int w, int h, std::string* err) {
  if (w <= 0 || h <= 0) return false;
  if (ldr_.tex && ldr_.w == w && ldr_.h == h) return true;
  freeTarget(bloomA_); freeTarget(bloomB_);
  freeTarget(bloomQ_); freeTarget(bloomQ2_);
  freeTarget(ldr_);    freeTarget(final_);
#ifdef __ANDROID__
  const int div = 4;   // quarter-res bloom chain on Android (<=3 passes)
#else
  const int div = 2;   // half + quarter-res bloom chain on desktop
#endif
  const int bw = std::max(1, (w + div - 1) / div);
  const int bh = std::max(1, (h + div - 1) / div);
  // RGBA16F fallback to RGBA8 if EXT_color_buffer_float is absent or incomplete.
  if (!makeTarget(bloomA_, bw, bh, hdr_, err)) {
    if (hdr_) { hdr_ = false; if (err) err->clear(); }
    if (!makeTarget(bloomA_, bw, bh, false, err)) return false;
  }
  if (!makeTarget(bloomB_, bw, bh, hdr_, err)) return false;
#ifndef __ANDROID__
  const int qw = std::max(1, (bw + 1) / 2), qh = std::max(1, (bh + 1) / 2);
  if (!makeTarget(bloomQ_, qw, qh, hdr_, err)) return false;
  if (!makeTarget(bloomQ2_, qw, qh, hdr_, err)) return false;
#endif
  if (!makeTarget(ldr_, w, h, false, err)) return false;
  if (!makeTarget(final_, w, h, false, err)) return false;
  return true;
}

unsigned PostFx::render(unsigned sceneTex, int w, int h, float exposure,
                        float bloomStrength, float fxaaStrength, float time) {
  if (!progFxaa_ || !sceneTex || !resize(w, h, nullptr)) return 0;
  GlState st; st.save();
  glBindVertexArray(vao_);
  glDisable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
  glDisable(GL_BLEND); glDisable(GL_SCISSOR_TEST);

  float bloom2Weight = 0.0f;
  if (bloomStrength <= 0.0f) {
    // Skip the entire bloom chain when disabled; composite samples a black texture.
    glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
    glViewport(0, 0, bloomA_.w, bloomA_.h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
  } else {
    // Pass 1: bright-pass -> bloomA_ (quarter-res Android, half-res desktop).
    glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
    glViewport(0, 0, bloomA_.w, bloomA_.h);
    unsigned bp = inputIsDisplay_ ? progBrightDisplay_ : progBright_;
    glUseProgram(bp);
    bindTex(bp, "uScene", sceneTex, 0);
    GLint loc = glGetUniformLocation(bp, "uExposure");
    if (loc >= 0) glUniform1f(loc, exposure);
    loc = glGetUniformLocation(bp, "uThreshold");
    if (loc >= 0) glUniform1f(loc, brightThreshold_);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Pass 2/3: separable Gaussian H (bloomA -> bloomB), V (bloomB -> bloomA).
    glUseProgram(progBlur_);
    loc = glGetUniformLocation(progBlur_, "uStep");
    glBindFramebuffer(GL_FRAMEBUFFER, bloomB_.fbo);
    glViewport(0, 0, bloomB_.w, bloomB_.h);
    bindTex(progBlur_, "uTex", bloomA_.tex, 0);
    glUniform2f(loc, 1.0f / float(bloomA_.w), 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, bloomA_.fbo);
    glViewport(0, 0, bloomA_.w, bloomA_.h);
    bindTex(progBlur_, "uTex", bloomB_.tex, 0);
    glUniform2f(loc, 0.0f, 1.0f / float(bloomB_.h));
    glDrawArrays(GL_TRIANGLES, 0, 3);

#ifndef __ANDROID__
    // Desktop second octave: downsample + separable blur (2 extra passes).
    glUseProgram(progDown_);
    glBindFramebuffer(GL_FRAMEBUFFER, bloomQ_.fbo);
    glViewport(0, 0, bloomQ_.w, bloomQ_.h);
    bindTex(progDown_, "uTex", bloomA_.tex, 0);
    glUniform2f(glGetUniformLocation(progDown_, "uTexel"),
                0.5f / float(bloomA_.w), 0.5f / float(bloomA_.h));
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glUseProgram(progBlur_);
    loc = glGetUniformLocation(progBlur_, "uStep");
    glBindFramebuffer(GL_FRAMEBUFFER, bloomQ2_.fbo);
    glViewport(0, 0, bloomQ2_.w, bloomQ2_.h);
    bindTex(progBlur_, "uTex", bloomQ_.tex, 0);
    glUniform2f(loc, 1.0f / float(bloomQ_.w), 0.0f);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindFramebuffer(GL_FRAMEBUFFER, bloomQ_.fbo);
    glViewport(0, 0, bloomQ_.w, bloomQ_.h);
    bindTex(progBlur_, "uTex", bloomQ2_.tex, 0);
    glUniform2f(loc, 0.0f, 1.0f / float(bloomQ2_.h));
    glDrawArrays(GL_TRIANGLES, 0, 3);
    bloom2Weight = 0.6f;
#endif
  }
  GLint loc = 0;

  // Composite -> ldr_ (RGBA8 display-space).
  unsigned comp = inputIsDisplay_ ? progCompositeDisplay_ : progComposite_;
  glBindFramebuffer(GL_FRAMEBUFFER, ldr_.fbo);
  glViewport(0, 0, w, h);
  glUseProgram(comp);
  bindTex(comp, "uScene", sceneTex, 0);
  bindTex(comp, "uBloom1", bloomA_.tex, 1);
  bindTex(comp, "uBloom2", bloomQ_.tex ? bloomQ_.tex : bloomA_.tex, 2);
  loc = glGetUniformLocation(comp, "uBloomStrength");
  if (loc >= 0) glUniform1f(loc, bloomStrength);
  loc = glGetUniformLocation(comp, "uBloom2Weight");
  if (loc >= 0) glUniform1f(loc, bloom2Weight);
  loc = glGetUniformLocation(comp, "uExposure");
  if (loc >= 0) glUniform1f(loc, exposure);
  loc = glGetUniformLocation(comp, "uTime");
  if (loc >= 0) glUniform1f(loc, time);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  // FXAA -> final_ (RGBA8 display-space, ready for blit).
  glBindFramebuffer(GL_FRAMEBUFFER, final_.fbo);
  glViewport(0, 0, w, h);
  glUseProgram(progFxaa_);
  bindTex(progFxaa_, "uFxAATex", ldr_.tex, 0);
  glUniform2f(glGetUniformLocation(progFxaa_, "uRcpFrame"),
              1.0f / float(w), 1.0f / float(h));
  loc = glGetUniformLocation(progFxaa_, "uFxaaStrength");
  if (loc >= 0) glUniform1f(loc, fxaaStrength);
  glDrawArrays(GL_TRIANGLES, 0, 3);

  st.restore();
  return final_.tex;
}

void PostFx::shutdown() {
  freeTarget(bloomA_); freeTarget(bloomB_);
  freeTarget(bloomQ_); freeTarget(bloomQ2_);
  freeTarget(ldr_);    freeTarget(final_);
  if (progBright_) glDeleteProgram(progBright_);
  if (progBrightDisplay_) glDeleteProgram(progBrightDisplay_);
  if (progBlur_) glDeleteProgram(progBlur_);
  if (progDown_) glDeleteProgram(progDown_);
  if (progComposite_) glDeleteProgram(progComposite_);
  if (progCompositeDisplay_) glDeleteProgram(progCompositeDisplay_);
  if (progFxaa_) glDeleteProgram(progFxaa_);
  if (vao_) glDeleteVertexArrays(1, &vao_);
  progBright_ = progBrightDisplay_ = progBlur_ = progDown_ = 0;
  progComposite_ = progCompositeDisplay_ = progFxaa_ = vao_ = 0;
}

} // namespace aa
