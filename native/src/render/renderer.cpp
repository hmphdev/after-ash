#include "render/renderer.hpp"
#include <GLES3/gl3.h>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#ifdef __ANDROID__
#include <android/log.h>
#include <chrono>
#define AA_LOGI(...) __android_log_print(ANDROID_LOG_INFO, "AfterAsh", __VA_ARGS__)
#endif

namespace aa {
namespace {

/* ----------------------------- GLSL sources ----------------------------- */

const char* kTonemapChunk = R"GLSL(
const float PI = 3.14159265;
vec3 acesTonemap(vec3 x){
  return clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14), 0.0, 1.0);
}
vec3 linearToSrgb(vec3 c){
  c = max(c, vec3(0.0));
  vec3 hi = 1.055*pow(c, vec3(0.41666666)) - 0.055;
  vec3 lo = c*12.92;
  return mix(hi, lo, step(c, vec3(0.0031308)));
}
vec3 tonemapOutput(vec3 linearHDR, float exposure){
  return linearToSrgb(acesTonemap(linearHDR*exposure));
}
/* Fog is mixed in linear HDR space, then tonemapped with the surface;
   Renderer::clear() applies the same ACES+exposure+sRGB to fogColor on
   CPU, so empty sky == fully-fogged geometry pixel-for-pixel. */
float fogFactorExp2(float density, float dist){
  float d2 = density*density*dist*dist;
  return clamp(1.0 - exp(-d2), 0.0, 1.0);
}
)GLSL";

const char* kSolidVS = R"GLSL(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;
layout(location=2) in vec2 aUv;
uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mat3 uNormalMat;
out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUv;
out vec3 vLocalPos;
void main(){
  vec4 wp = uModel * vec4(aPos, 1.0);
  vWorldPos = wp.xyz;
  vNormal = normalize(uNormalMat * aNrm);
  vUv = aUv;
  vLocalPos = aPos;
  gl_Position = uViewProj * wp;
}
)GLSL";

const std::string kSolidFS = std::string(R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uMap;
uniform sampler2D uNormalMap;
uniform sampler2D uRoughMap;
uniform vec3 uTint;
uniform float uRoughness;
uniform float uMetallic;
uniform float uNormalScale;
uniform float uHasNormal;
uniform float uHasRough;
uniform float uOpacity;
uniform float uSnowSparkle;
uniform sampler2D uSnowMask;
uniform vec2 uMaskOrigin;
uniform float uMaskCoverage;
uniform float uMaskOn;
uniform float uUseSnowMask;
uniform float uIceSheen;
uniform vec3 uCamPos;
uniform vec3 uMoonDir;
uniform vec3 uMoonColor;
uniform float uMoonIntensity;
uniform vec3 uSkyAmbient;
uniform vec3 uGroundAmbient;
uniform float uAmbientIntensity;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uExposure;
uniform int uPointCount;
uniform sampler2D uShadowMap;
uniform mat4 uShadowVP;
uniform float uShadowEnabled;
uniform float uShadowTexel;
/* v15 fire point-shadow (point slot 0, single wide-angle 2D perspective map). */
uniform sampler2D uFireShadowMap;
uniform mat4 uFireShadowVP;
uniform float uFireShadowEnabled;
uniform float uFireShadowTexel;
/* v15 cheap height-derived depth (stone/ground; uParallaxScale=0 -> unused). */
uniform sampler2D uHeightMap;
uniform float uParallaxScale;
/* v16 opt-in soft ground snow-patch path (uSoftEdge>0.5 only, per draw). */
uniform float uSoftEdge;
uniform float uColdMix;
uniform float uSoftFeather;
uniform float uSoftPlanar;
uniform float uTime;
/* v23 per-draw gates: untextured smooth dielectric skin (mat12) and dark
   cool-tinted untextured cloth (figure charcoal coat / dark trim). Both are
   derived from material properties, not hard-coded material indices, so
   textured ground/stone/banners and ridge ice stay byte-identical. */
uniform float uSkinShade;
uniform float uCoatDark;
uniform vec3 uPointPos[4];
uniform vec3 uPointColor[4];
uniform float uPointIntensity[4];
uniform float uPointRange[4];
uniform int uSpotCount;
uniform vec3 uSpotPos[2];
uniform vec3 uSpotDir[2];
uniform vec3 uSpotColor[2];
uniform vec4 uSpotParam[2]; /* (intensity, range, cosInner, cosOuter) */
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUv;
in vec3 vLocalPos;
out vec4 fragColor;
/* w14-wire: atmospheric fog, procedural IBL, half-res GTAO. */
uniform highp vec3 uFogCamPos;
uniform highp float uFogHeightFalloff;
uniform highp float uFogHeight;
uniform float uFogStart;
uniform float uFogMaxOpacity;
uniform float uFogStrength;
uniform highp vec3 uFogMoonDir;
uniform vec3 uFogMoonColor;
uniform highp vec3 uFogFirePos;
uniform vec3 uFogFireColor;
uniform highp sampler2D uIblEnvMap;
uniform mediump float uIblIntensity;
uniform mediump float uIblYaw;
uniform mediump sampler2D uAo;
uniform highp vec2 uAoInvSize;
uniform float uAoStrength;
uniform vec4 uBannerUv; /* x=enable, y=U tiles, z=V tiles */
)GLSL") + kTonemapChunk + aa::PostFx::fogChunk()
 + aa::IblEnv::glslChunk() + aa::GtaoPass::glslChunk() + R"GLSL(
float ggxD(float ndh, float roughness){
  float alpha = roughness*roughness;
  float alpha2 = alpha*alpha;
  float denom = ndh*ndh*(alpha2-1.0)+1.0;
  return alpha2/(PI*denom*denom);
}
float ggxG1(float ndv, float roughness){
  float r = roughness+1.0;
  float k = (r*r)*0.125;
  return ndv/(ndv*(1.0-k)+k);
}
/* Snow shading (snow materials only, gated on uSnowSparkle>0.001): real
   snow scatters blue skylight into shadowed troughs. Display sRGB targets
   converted to linear via pow(c,2.2): shadow (0.16,0.24,0.38) ->
   SNOW_SHADOW_LIN, warm-lit peak (0.76,0.80,0.84) -> SNOW_PEAK_LIN (all
   linear <0.85, nothing clips flat). Normalizer is the peak's Rec709 luma
   (~0.603, cf. spec's 0.61) so peak luminance matches the unmodulated
   albedo, while per-channel the shadow target crushes red hardest
   (shadow/peak lin ratios ~0.03/0.07/0.17) -> blue shadows, warm peaks. */
const vec3 SNOW_SHADOW_LIN = vec3(0.01774451, 0.04329769, 0.11899368);
const vec3 SNOW_PEAK_LIN   = vec3(0.54675140, 0.61206560, 0.68141930);
const float SNOW_PEAK_LUM  = dot(SNOW_PEAK_LIN, vec3(0.2126, 0.7152, 0.0722));
bool isSnowMaterial(){ return uSnowSparkle > 0.001; }
/* v16 cold ambient grounding tint: derived from the active sky+ground
   hemisphere with a small midnight floor so it stays stable across modes,
   normalized so the blue channel caps at 0.86. At the lookdev ambients
   (0.050,0.075,0.115)+(0.010,0.012,0.018) this lands ~(0.36,0.55,0.86);
   mixed at coldMix=0.75 -> ~(0.52,0.66,0.90), darkening and blue-shifting
   bright snow albedo into moonlit blue-grey without a hardcoded constant. */
vec3 coldAmbientTint(){
  vec3 amb = uSkyAmbient + uGroundAmbient + vec3(0.008, 0.012, 0.022);
  return amb * (0.86 / max(amb.b, 1e-4));
}
/* Sin-free 3D hash (Dave Hoskins style) for screen-space ordered dither:
   stable across GPUs, avoids sin() precision drift on large gl_FragCoord. */
float hash12(vec3 p3){
  p3 = fract(p3 * 0.1031);
  p3 += dot(p3, p3.zyx + 31.32);
  return fract((p3.x + p3.y) * p3.z);
}
/* v16 soft patch coverage in 0..1 (0 at perimeter, 1 at dusted core).
   Scale-invariant geometric proxies, no per-patch radius uniform needed:
   - makeRock UVs encode latitude as v = (0.5 + asin(dir.y)/PI)*2, so v=1 is
     the equator/perimeter and v=2 the pole. Inverting that gives horizontal
     radius = cos((v-1)*PI/2); 1 - radius is distance inward in radius units.
   - planar 0..1 UVs (uSoftPlanar>0.5) use 1 - 2*length(uv-0.5).
   - local height fades the low skirt before the crest.
   A feather of 0.30 keeps the outer ~30% of the patch stippled and leaves
   a small opaque dusted core. */
float softPatchAlpha(){
  float feather = clamp(uSoftFeather, 0.10, 0.60);
  float core;
  if(uSoftPlanar > 0.5){
    core = 1.0 - clamp(length((vUv - vec2(0.5)) * 2.0), 0.0, 1.0);
  }else{
    float lat = clamp(vUv.y - 1.0, 0.0, 1.0) * 1.5707963;
    core = 1.0 - cos(lat);
  }
  float hCore = smoothstep(-0.015, 0.085, vLocalPos.y);
  core *= mix(0.70, 1.0, hCore);
  return smoothstep(0.0, feather, core);
}
/* specMul is 1.0 for moon/spot/non-fire lights; v20 fire specular on dark
   upright cloth is damped below so charcoal stays matte. */
vec3 directLight(vec3 L, vec3 radiance, vec3 N, vec3 V,
                 vec3 albedo, float roughness, float metallic, vec3 F0,
                 float specMul){
)GLSL"
#ifdef __ANDROID__
  + R"GLSL(
  /* Android fast path: Lambert + capped Blinn-Phong (pow 16) instead of
     GGX D/G/F and snow half-Lambert/subsurface/rim. */
  float ndl = max(dot(N, L), 0.0);
  if(ndl <= 0.0) return vec3(0.0);
  vec3 kd = (vec3(1.0) - F0) * (1.0 - metallic);
  vec3 col = (kd * albedo / PI) * radiance * ndl;
  if(roughness < 0.95){
    vec3 H = normalize(L + V);
    vec3 Fspec = mix(vec3(0.04), albedo, metallic);
    float spec = min(pow(max(dot(N, H), 0.0), 16.0)
                     * (1.0 - roughness) * 2.0, 0.5);
    col += Fspec * spec * specMul * radiance * ndl;
  }
  return col;
)GLSL"
#else
  + R"GLSL(  float ndl = dot(N, L);
  bool snow = isSnowMaterial();
  /* Half-Lambert wrap (snow only): light bleeds past the terminator so
     curved drifts roll smoothly. Non-snow keeps the raw ndl<=0 cutoff. */
  float wrapNdl = snow ? clamp((ndl + 0.35) / 1.35, 0.0, 1.0) : 0.0;
  if(snow ? (wrapNdl <= 0.0) : (ndl <= 0.0)) return vec3(0.0);
  /* Specular keeps the raw (clamped) terminator so GGX never wraps. */
  float ndlSpec = max(ndl, 0.0);
  float ndv = max(dot(N, V), 0.0);
  vec3 F = F0; /* snow terminator (ndlSpec==0): kd uses F0 approx, spec=0 */
  vec3 spec = vec3(0.0);
  if(ndlSpec > 0.0){
    vec3 H = normalize(L+V);
    float ndh = max(dot(N,H), 0.0);
    float vdh = max(dot(V,H), 0.0);
    float D = ggxD(ndh, roughness);
    float G = ggxG1(ndv, roughness)*ggxG1(ndlSpec, roughness);
    F = F0 + (vec3(1.0)-F0)*pow(1.0-vdh, 5.0);
    spec = (D*G)*F / max(4.0*ndv*ndlSpec, 1e-4);
    spec = min(spec, vec3(1.20)) * specMul; /* w16-shading: restrained GGX peak (no blown highlights on ice/metal) */
  }
  vec3 kd = (vec3(1.0)-F)*(1.0-metallic);
  if(snow){
    vec3 snowMod = mix(SNOW_SHADOW_LIN, SNOW_PEAK_LIN, wrapNdl) / SNOW_PEAK_LUM;
    vec3 diffuse = kd*albedo*snowMod/PI * radiance * wrapNdl;
    /* Soft rim backscatter at silhouettes. Call sites PI-scale radiance
       (diffuse cancels via /PI), so divide by PI here: 0.18 is relative
       to the unscaled light color, keeping the rim subtle. */
    vec3 rim = pow(clamp(1.0-ndv, 0.0, 1.0), 3.0) * wrapNdl * 0.18 * (radiance/PI);
    /* v16: albedo-independent rim also gets the cold night tint on soft patches. */
    if(uSoftEdge > 0.5)
      rim *= mix(vec3(1.0), coldAmbientTint(), clamp(uColdMix, 0.0, 1.0));
    return diffuse + spec*radiance*ndlSpec + rim;
  }
  return (kd*albedo/PI + spec) * radiance * ndl;
)GLSL"
#endif
  + R"GLSL(}
/* Deterministic per-cell hash (no texture): fract(sin(dot(...))*big).
   Offsets decorrelate the channels. Cell coords stay moderate near the
   origin; distant cells rely on fract() only — precision is acceptable
   because the values only gate/tilt sparse glints, not base shading. */
float sparkHash(vec3 p){
  return fract(sin(dot(p, vec3(127.1, 311.7, 74.7)))*43758.5453123);
}
/* Deterministic value-noise FBM for snow/ground detail (3 octaves,
   lacunarity 2.03, gain 0.5, normalized by the 0.875 weight sum). Sin-hash
   like sparkHash: cell coords are vWorldPos.xz*3.1 (tens of metres), so
   fract() precision is acceptable for detail shading only. World-space
   anchored, hence static under camera motion (no swimming). */
float snowHash(vec2 p){
  return fract(sin(dot(p, vec2(127.1, 311.7)))*43758.5453123);
}
float snowValueNoise(vec2 p){
  vec2 ip = floor(p);
  vec2 fp = fract(p);
  vec2 u = fp*fp*(3.0-2.0*fp);
  float a = snowHash(ip);
  float b = snowHash(ip + vec2(1.0, 0.0));
  float c = snowHash(ip + vec2(0.0, 1.0));
  float d = snowHash(ip + vec2(1.0, 1.0));
  return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
float snowFBM(vec2 p){
  float v = 0.0;
  float amp = 0.5;
  v += amp * snowValueNoise(p); p = p*2.03 + vec2(17.3, 9.1); amp *= 0.5;
  v += amp * snowValueNoise(p); p = p*2.03 + vec2(17.3, 9.1); amp *= 0.5;
)GLSL"
#ifdef __ANDROID__
  /* Mobile tier: 2 FBM octaves instead of 3 (12 vs 18 sin-hashes per call,
     evaluated 3x per snow/ground fragment); renormalise by 0.75. */
  + R"GLSL(  return clamp(v/0.75, 0.0, 1.0);
)GLSL"
#else
  + R"GLSL(  v += amp * snowValueNoise(p);
  return clamp(v/0.875, 0.0, 1.0);
)GLSL"
#endif
  + R"GLSL(}
/* Screen-space derivative tangent basis (shared by v15 parallax and the
   normal-map perturb below). Returns false on degenerate UVs. */
bool tangentBasis(vec3 N, out vec3 T, out vec3 B){
  vec3 dp1 = dFdx(vWorldPos);
  vec3 dp2 = dFdy(vWorldPos);
  vec2 duv1 = dFdx(vUv);
  vec2 duv2 = dFdy(vUv);
  vec3 dp2perp = cross(dp2, N);
  vec3 dp1perp = cross(N, dp1);
  T = dp2perp*duv1.x + dp1perp*duv2.x;
  B = dp2perp*duv1.y + dp1perp*duv2.y;
  float m2 = max(dot(T,T), dot(B,B));
  if(m2 < 1e-12) return false;
  float invmax = inversesqrt(m2);
  T *= invmax; B *= invmax;
  return true;
}
vec3 perturbNormal(vec3 N, vec3 nmap, vec3 T, vec3 B){
  vec3 nrm = T*nmap.x + B*nmap.y + N*nmap.z;
  float l2 = dot(nrm, nrm);
  return l2 > 1e-10 ? nrm*inversesqrt(l2) : N;
}
/* v15 snow subsurface scatter: ~20-30% wrapped diffuse concentrated at
   the terminator (where directLight's hard ndl cuts off), tinted cool
   blue-grey in shadow so snow reads translucent rather than plastic.
   radiance uses the same PI-scaled convention as directLight. */
vec3 snowScatter(vec3 L, vec3 radiance, vec3 N, vec3 albedo){
  float ndl = dot(N, L);
  float wrap = clamp((ndl + 0.35)/1.35, 0.0, 1.0);
  float terminator = wrap * (1.0 - clamp(ndl, 0.0, 1.0));
  vec3 subTint = mix(vec3(0.55, 0.72, 1.05), vec3(1.0), 0.35);
  return albedo * (radiance/PI) * terminator * 0.28 * subTint;
}
float shadowVisibility(vec3 worldPos, vec3 nrm){
  /* v15 moon PCF: 5x5 separable tent (weights 1,2,3,2,1 in each axis),
     tap spacing 1.5..3.5 texels by shadow-space depth -> 10-23cm full
     5x5 support (~5-12cm tent-effective) on a 2048 map (v14: 3x3 box at
     1.875 texels, 6.2cm full support). Receiver offset
     and slope bias are unchanged from v14 -> no added peter-panning.
     Outside the shadow map -> lit. */
  if(uShadowEnabled < 0.5) return 1.0;
  float ndl = clamp(dot(nrm, uMoonDir), 0.0, 1.0);
  float slope = clamp(1.0 - ndl, 0.0, 1.0);
  vec3 p = worldPos + nrm * (0.02 + 0.06*slope);
  vec4 sc = uShadowVP * vec4(p, 1.0);
  if(sc.w <= 0.0) return 1.0;
  vec3 uvz = sc.xyz / sc.w * 0.5 + 0.5;
  if(uvz.x < 0.0 || uvz.x > 1.0 || uvz.y < 0.0 || uvz.y > 1.0 ||
     uvz.z < 0.0 || uvz.z > 1.0) return 1.0;
  float bias = clamp(0.0012 + 0.004*slope, 0.0, 0.01);
  float z = uvz.z - bias;
  float radius = mix(1.5, 3.5, smoothstep(0.15, 0.85, uvz.z));
  vec2 tx = vec2(uShadowTexel) * radius;
  float vis = 0.0;
  float wsum = 0.0;
)GLSL"
#ifdef __ANDROID__
  /* Android fast path: single shadow-map tap, no PCF loop. Keeps the moon
     shadow silhouettes while cutting 9 texture fetches to 1 per fragment. */
  + R"GLSL(
  float d = texture(uShadowMap, clamp(uvz.xy, 0.0, 1.0)).x;
  return (z > d) ? 0.0 : 1.0;
)GLSL"
#else
  + R"GLSL(  for(int ix=-2; ix<=2; ix++){
    float wx = 3.0 - abs(float(ix));
    for(int iy=-2; iy<=2; iy++){
      float w = wx * (3.0 - abs(float(iy)));
      float d = texture(uShadowMap, clamp(uvz.xy + vec2(float(ix), float(iy))*tx, 0.0, 1.0)).x;
      vis += w * ((z > d) ? 0.0 : 1.0);
      wsum += w;
    }
  }
)GLSL"
#endif
  + R"GLSL(  return vis / wsum;
}
float fireVisibility(vec3 worldPos, vec3 nrm){
  /* v15 fire point-shadow: single wide-angle 2D perspective depth map
     taken from point slot 0 (no 6 cube faces). Returns 1.0 (fully lit)
     when disabled (ridge mode / intensity<=0 / target unavailable) or
     outside the frustum. Slope-scaled normal offset + bias keep acne and
     peter-panning in check on relief ground; 3x3 tent PCF (1-2-1) keeps
     the radial timber/brazier-rib shadow fan crisp. */
  if(uFireShadowEnabled < 0.5 || uPointIntensity[0] <= 0.0) return 1.0;
  vec3 toFire = uPointPos[0] - worldPos;
  float d = length(toFire);
  if(d < 1e-4) return 1.0;
  vec3 L = toFire / d;
  float slope = clamp(1.0 - abs(dot(nrm, L)), 0.0, 1.0);
  vec3 p = worldPos + nrm * (0.012 + 0.025*slope);
  vec4 sc = uFireShadowVP * vec4(p, 1.0);
  if(sc.w <= 0.0) return 1.0;
  vec3 uvz = sc.xyz / sc.w * 0.5 + 0.5;
  if(uvz.x < 0.0 || uvz.x > 1.0 || uvz.y < 0.0 || uvz.y > 1.0 ||
     uvz.z < 0.0 || uvz.z > 1.0) return 1.0;
  /* Perspective near=.12/far=9: 0.001 uvz ~= 1.1mm at 0.75m depth,
     ~17mm at 3m, so this bias is ~0.3-1.6mm on ground and ~5-21mm high up. */
  float bias = clamp(0.0003 + 0.0012*slope, 0.0, 0.004);
  float z = uvz.z - bias;
)GLSL"
#ifdef __ANDROID__
  /* Android fast path: 1-tap fire shadow (radial shadow fan stays visible). */
  + R"GLSL(
  float sd = texture(uFireShadowMap, clamp(uvz.xy, 0.0, 1.0)).x;
  return (z > sd) ? 0.0 : 1.0;
)GLSL"
#else
  + R"GLSL(  vec2 tx = vec2(uFireShadowTexel) * 1.35;
  float vis = 0.0;
  float wsum = 0.0;
  for(int ix=-1; ix<=1; ix++){
    float wx = 2.0 - abs(float(ix));
    for(int iy=-1; iy<=1; iy++){
      float w = wx * (2.0 - abs(float(iy)));
      float sd = texture(uFireShadowMap, clamp(uvz.xy + vec2(float(ix), float(iy))*tx, 0.0, 1.0)).x;
      vis += w * ((z > sd) ? 0.0 : 1.0);
      wsum += w;
    }
  }
  return vis / wsum;
)GLSL"
#endif
  + R"GLSL(}
void main(){
  vec3 N0 = normalize(vNormal);
  if(!gl_FrontFacing) N0 = -N0;
  vec3 V = normalize(uCamPos - vWorldPos);
  vec3 T = vec3(1.0, 0.0, 0.0);
  vec3 B = vec3(0.0, 1.0, 0.0);
)GLSL"
#ifdef __ANDROID__
  + R"GLSL(
  /* Android: parallax disabled, so tangentBasis only runs for normal maps. */
  bool hasTB = (uHasNormal > 0.5) ? tangentBasis(N0, T, B) : false;
)GLSL"
#else
  + R"GLSL(  bool hasTB = (uParallaxScale > 0.0 || uHasNormal > 0.5)
             ? tangentBasis(N0, T, B) : false;
)GLSL"
#endif
  + R"GLSL(  /* v16 soft ground snow patches: screen-space hash dither cutout
     (alpha-to-coverage), depth-write ON, no transparency sorting. Gate is
     uniform per draw so uSoftEdge=0 materials skip the feather entirely. */
  if(uSoftEdge > 0.5){
    float edgeAlpha = softPatchAlpha();
    if(edgeAlpha < hash12(vec3(gl_FragCoord.xy, mod(uTime, 64.0)))) discard;
  }
  vec2 uv = vUv;
  /* w14-wire: fine weathered cloth — mirror-tile the banner's clean outer
     strip 4x3 so the baked linen weave reads as fine cloth, not coarse burlap. */
  if(uBannerUv.x > 0.5){
    vec2 st = (vUv - vec2(0.01, 0.25)) / vec2(0.22, 0.72);
    st = 1.0 - abs(fract(st * uBannerUv.yz * 0.5) * 2.0 - 1.0);
    uv = vec2(0.01, 0.25) + st * vec2(0.22, 0.72);
  }
  float creviceAO = 1.0;
)GLSL"
#ifdef __ANDROID__
  /* Mobile tier: skip the 2 uHeightMap parallax fetches and the v26 stone
     cavity taps (stoneCav = 1.0 / creviceAO = 1.0), plus their tangent-
     space derivative math. uParallaxScale is forced to 0 in drawSolid. */
#else
  + R"GLSL(  /* v15 cheap height-derived depth (stone/ground): 2-step parallax along
     the view tangent with only 2 uHeightMap taps, plus crevice AO from
     the parallax-corrected height. Gated off completely at scale=0. */
  if(uParallaxScale > 0.0){
    float h0 = texture(uHeightMap, uv).r;
    vec2 vt = vec2(dot(V, T), dot(V, B)) / max(dot(V, N0), 0.35);
    vt = clamp(vt, vec2(-1.5), vec2(1.5));
    vec2 uv1 = uv - vt * (h0 * uParallaxScale);
    float h1 = texture(uHeightMap, uv1).r;
    uv = uv - vt * (h1 * uParallaxScale);
    creviceAO = mix(0.36, 1.0, smoothstep(0.10, 0.62, h1));
  }
)GLSL"
#endif
  + R"GLSL(  vec4 albedoTex = texture(uMap, uv);
  vec3 albedo = albedoTex.rgb * uTint;
  /* w14-wire: soften the baked coarse linen crosshatch toward weathered
     cream cloth (uBannerUv.w = weave softening, 0 for all other materials). */
  if(uBannerUv.x > 0.5)
    albedo = mix(albedo, vec3(0.30, 0.27, 0.22) * uTint, uBannerUv.w);
  /* World snow mask (boot prints + scrape trails, materials that opt in
     via uUseSnowMask): muv maps world XZ into the mask coverage square
     centred on uMaskOrigin. Upload path flips image rows (uploadTexture),
     so GL v=1 is image row 0 (the SOUTH edge, v=0 in worldToUV terms):
     sample vec2(muv.x, 1.0-muv.y) or prints mirror in Z. R = depression
     density, G = rim density. Depression is relative/multiplicative
     (darken + blue-shift toward 30%/42%/66% of albedo) so grooves darken
     on both bright snow and dark ground; an absolute target would
     brighten dark ground. Rim is a restrained absolute brightening. */
  if(uMaskOn > 0.5 && uUseSnowMask > 0.5){
    vec2 muv = (vWorldPos.xz - uMaskOrigin) / max(uMaskCoverage, 1e-4) + 0.5;
    if(all(greaterThanEqual(muv, vec2(0.0))) && all(lessThan(muv, vec2(1.0)))){
      vec4 m = texture(uSnowMask, vec2(muv.x, 1.0 - muv.y));
      float dep = m.r;
      float rim = m.g;
      albedo *= mix(vec3(1.0), vec3(0.30, 0.42, 0.66), dep);
      albedo = mix(albedo, vec3(0.50, 0.60, 0.75), rim*0.22);
    }
  }
  float roughness = clamp(mix(uRoughness, texture(uRoughMap, uv).g, uHasRough),
                          0.04, 1.0);
  float metallic = clamp(uMetallic, 0.0, 1.0);
  /* w16-shading: world-space macro breakup (biome-neutral dirt/dust drift on
     tiled PBR surfaces). Gated to textured PBR (normal+rough maps) so
     untextured cloth/figures, skin and iron are untouched. Two low-frequency
     value-noise octaves (~4 m / ~1.8 m) break tile repetition in albedo and
     roughness without any new texture unit or uniform. */
  float macroVar = 1.0;
  float microGrain = 1.0;
  if(uHasRough > 0.5){
    vec2 mp = vWorldPos.xz * 0.24 + vec2(vWorldPos.y * 0.17, -vWorldPos.y * 0.13);
    float m0 = snowValueNoise(mp);
    float m1 = snowValueNoise(mp * 2.3 + vec2(9.7, 4.1));
    float m = m0 * 0.65 + m1 * 0.35;
    macroVar = 0.86 + 0.28 * m;
    roughness = clamp(roughness + (m - 0.5) * 0.16, 0.04, 1.0);
  }
  vec3 N = N0;
  if(uHasNormal > 0.5){
    vec3 nBase = texture(uNormalMap, uv).rgb * 2.0 - 1.0;
    vec3 nmap = nBase;
    if(uHasRough > 0.5){
      /* w16-shading: second high-frequency detail-normal tile reusing the
         material normal map at 6x UV (1 extra fetch on the already-bound
         unit 1; zero new samplers/uniforms). RNM/whiteout blend preserves
         the base macro relief while adding crack/grain micro-facets that
         survive low-res downscaling. Scaled by uNormalScale so banner .15
         stays subtle. nDetail.z also supplies zero-cost micro-grain contrast. */
      vec3 nDetail = texture(uNormalMap, uv * 6.0).rgb * 2.0 - 1.0;
      nmap.xy = nBase.xy * (uNormalScale * 1.45)
              + nDetail.xy * (uNormalScale * 1.05);
      nmap.z = max(nBase.z * nDetail.z, 0.12);
      nmap = normalize(nmap);
      microGrain = clamp(nDetail.z, 0.40, 1.0);
    }else{
      /* Untextured cloth with weave normal (figures): fold/roughness response
         from weave slope + grazing fold angle; no detail tile, no extra fetch. */
      roughness = clamp(roughness + 0.08 * length(nBase.xy)
                        - 0.06 * (1.0 - clamp(dot(N0, V), 0.0, 1.0)),
                        0.25, 1.0);
      nmap.xy *= uNormalScale;
    }
    if(hasTB) N = perturbNormal(N0, nmap, T, B);
  }
)GLSL"
#ifdef __ANDROID__
  /* Android fast path: 1 sin-hash for subtle albedo variation, no 3x snowFBM
     gradient and no 3x snowValueNoise micro-relief normal perturbation. */
  + R"GLSL(
  float snowDetail = max(step(0.001, uSnowSparkle), uUseSnowMask);
  if(snowDetail > 0.5)
    albedo *= 0.965 + 0.07 * snowHash(floor(vWorldPos.xz * 3.1));
)GLSL"
#else
  + R"GLSL(  /* FBM snow/ground detail (snow mat4 sparkle=1 and ground mat0
     useSnowMask=1; stone/rock unaffected). Insertion point: AFTER the
     mask compositing above and AFTER normal-map perturb, so the wrapped
     snow diffuse picks up the perturbed N. Three FBM evaluations
     (center + 2 finite offsets, e=0.45m in world => 1.395 in scaled
     coords) form a world-space gradient vec3(hx-hc,0,hz-hc). Scale 3.1
     keeps the grain fine (~0.32m cell) rather than cloudy ~0.7m blotches. */
  float snowDetail = max(step(0.001, uSnowSparkle), uUseSnowMask);
  if(snowDetail > 0.5){
    vec2 sp = vWorldPos.xz * 3.1;
    float e = 0.45 * 3.1;
    float hc = snowFBM(sp);
    float hx = snowFBM(sp + vec2(e, 0.0));
    float hz = snowFBM(sp + vec2(0.0, e));
    vec3 grad = vec3(hx - hc, 0.0, hz - hc);
    N = normalize(N - grad * 0.13);
    albedo *= (0.965 + 0.07*hc);
  }
  /* v15 snow micro-relief (snow material only): 2 wind-ripple waves at
     ~2-2.5x the FBM frequency (0.13-0.15m wavelength) + 0.08m granular
     powder gradient (3 snowValueNoise taps), normal tilt ~0.05-0.08. */
  if(isSnowMaterial()){
    vec2 rp = vWorldPos.xz;
    float p1 = dot(rp, vec2(39.0, 14.0));
    float p2 = dot(rp, vec2(-18.0, 44.0)) + 1.7;
    float g0 = snowValueNoise(rp * 12.5);
    float gx = snowValueNoise(rp * 12.5 + vec2(0.05, 0.0)) - g0;
    float gz = snowValueNoise(rp * 12.5 + vec2(0.0, 0.05)) - g0;
    vec3 micro = vec3(0.75*cos(p1) + 0.45*cos(p2) + 2.0*gx, 0.0,
                      0.27*cos(p1) - 1.10*cos(p2) + 2.0*gz);
    N = normalize(N - micro * 0.06);
    albedo *= (0.975 + 0.05*g0);
  }
)GLSL"
#endif
  + R"GLSL(  /* Crevice AO from height: darkens albedo in mortar seams (affecting both
     direct and ambient) and is multiplied into hemi below. */
  albedo *= macroVar * mix(0.52, 1.0, creviceAO) * mix(0.78, 1.04, microGrain);
  /* v16 cold ambient grounding (soft ground snow patches only): multiply
     albedo by the cold night tint so moon-unlit drifts/caps read as blue-grey
     snow instead of glowing white against the rock bases. Affects hemi,
     direct diffuse, snow scatter and F0-consistent shading together. */
  if(uSoftEdge > 0.5)
    albedo *= mix(vec3(1.0), coldAmbientTint(), clamp(uColdMix, 0.0, 1.0));
  vec3 F0 = mix(vec3(0.04), albedo, metallic);
  /* Fake AO (supplements moon PCF shadow map): down-facing + low = darker ambient. */
  float aoN = 0.80 + 0.20*(N.y*0.5+0.5);
  float aoH = clamp(0.78 + vWorldPos.y*0.045, 0.62, 1.0);
  float ao = aoN*aoH*creviceAO;
  /* w14-wire: half-res GTAO modulates ONLY the hemispheric ambient term. */
  float gtao = aaGtaoFactor(gl_FragCoord.xy, uCamPos, vWorldPos, uAoStrength);
  /* w16-shading: slightly richer cool sky fill (no new uniform). */
  vec3 hemi = mix(uGroundAmbient, uSkyAmbient, N.y*0.5+0.5)
            * uAmbientIntensity * ao * gtao * vec3(0.96, 1.00, 1.10);
  /* Snow only: bluer hemisphere keeps moon-unlit troughs blue. */
  if(isSnowMaterial()) hemi *= vec3(0.55, 0.72, 1.05);
  vec3 diffuseCol = albedo*(1.0-metallic);
  vec3 col = hemi*(diffuseCol + F0*(0.25+0.75*metallic));
  /* w14-wire: procedural night-sky IBL (1 irradiance fetch + roughness-aware
     GGX prefiltered specular with analytic split-sum DFG; no DFG LUT).
     uIblIntensity==0 gates the whole block (debug.afterash.ib). */
  if(uIblIntensity > 0.001){
    float iblRough = clamp(roughness, 0.25, 0.95);
    col += getIBLIrradiance(N) * diffuseCol * (uAmbientIntensity * ao / PI);
    vec3 iblPre = getIBLRadiance(V, N, iblRough);
    vec3 iblE = getIBLSpecular(F0, max(dot(N, V), 0.0), iblRough);
    col += iblPre * iblE * uAmbientIntensity * mix(1.0, gtao, 0.35);
  }
  /* GGX D peaks above 1 at low roughness; clamp spec energy so flat
     tint-only surfaces (cloth tints given as sRGB fractions) don't blow out. */
  /* Radiance scaled by PI: cancels the /PI in the diffuse term below,
     keeping GGX D correct while diffuse matches lookdev intensities. */
  float moonVis = shadowVisibility(vWorldPos, N);
  col += directLight(uMoonDir, uMoonColor*uMoonIntensity*PI,
                     N, V, albedo, roughness, metallic, F0, 1.0) * moonVis;
)GLSL"
#ifdef __ANDROID__
  /* Android: keep the cheap blue hemi shadow tint, skip snowScatter. */
  + R"GLSL(
  if(isSnowMaterial())
    col += hemi * vec3(0.06, 0.09, 0.16) * (1.0 - moonVis);
)GLSL"
#else
  + R"GLSL(  if(isSnowMaterial()){
    col += snowScatter(uMoonDir, uMoonColor*uMoonIntensity*PI, N, albedo) * moonVis;
    /* Cool blue-grey subsurface scatter in moon-shadowed snow troughs. */
    col += hemi * vec3(0.06, 0.09, 0.16) * (1.0 - moonVis);
  }
)GLSL"
#endif
  + R"GLSL(  for(int i=0;i<4;i++){
    if(i >= uPointCount) break;
    float inten = uPointIntensity[i];
    if(inten <= 0.0) continue;
    vec3 Lp = uPointPos[i] - vWorldPos;
    float d2 = dot(Lp, Lp);
    float rng = max(uPointRange[i], 0.001);
    if(d2 < 1e-6) continue;
    float d = sqrt(d2);
    if(d >= rng) continue;
    float window = 1.0 - d/rng;
    window *= window;
    /* w16-shading: soft range penumbra (no hard cutoff shell). */
    window *= mix(1.0, 1.0 - smoothstep(0.78, 1.0, d/rng), 0.7);
    float att = inten * window / (1.0 + d2*(3.0/(rng*rng)));
    /* v15: point slot 0 (fire) is shadowed by the single wide-angle
       perspective fire map; all other points stay unshadowed. */
    float vis = (i == 0) ? fireVisibility(vWorldPos, N) : 1.0;
    /* v20 charcoal-preserving fire GGX: dark upright cloth/skin keeps a
       matte warm rim (0.30x specular) instead of bright orange blobs;
       snow, ground/rocks and bright banner cloth stay fully specular. */
    float fireSpecUp = smoothstep(0.05, 0.65, N.y);
    float fireSpecAlb = smoothstep(0.012, 0.034, dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
    float fireSpecMul = (i == 0) ? mix(1.0, mix(0.30, 1.0, fireSpecUp), 1.0 - fireSpecAlb) : 1.0;
    /* v23: roughness- and material-aware fire damping on skin only. The
       orange GGX glint + diffuse from fire slots 0/1 pushed the face to
       122/76/56 (B/R .46) vs p3's neutral-warm 78/67/70 (B/R .89). Moon
       directional and cool point slot 2 are untouched so skin cools. */
    if(i <= 1) fireSpecMul *= 1.0 - 0.75 * uSkinShade;
    vec3 ptDirect = directLight(Lp/d, uPointColor[i]*att*PI,
                                N, V, albedo, roughness, metallic, F0,
                                fireSpecMul) * vis;
    if(i <= 1) ptDirect *= 1.0 - 0.30 * uSkinShade;
    col += ptDirect;
    /* v21 upward-ground-only warm fire bounce: adds 2.0x the fire's diffuse
       term on ground/rock/timber faces (smoothstep(0.55,0.92,N.y)), keeping
       the same fire-shadow visibility vis so the radial shadow fan stays
       crisp. Upright charcoal cloth/skin (N.y ~ 0) gets 0, preserving the
       v20 dark-coat look. */
    if(i == 0)
      col += uPointColor[i] * att * albedo * max(dot(N, Lp/d), 0.0)
           * vis * 2.0 * smoothstep(0.55, 0.92, N.y);
)GLSL"
#ifndef __ANDROID__
  + R"GLSL(    if(isSnowMaterial()){
      col += min(snowScatter(Lp/d, uPointColor[i]*att*PI, N, albedo) * vis,
                 vec3(0.20));
    }
)GLSL"
#endif
  + R"GLSL(    /* v20 shadow- and albedo-weighted fire in-scatter (point slot 0 only),
       plus v21 wide upward-ground warm bounce: the old unshadowed
       albedo-independent 0.025 wash orange-washed dark charcoal cloth/skin.
       Upright faces now get only 0.008 * vis, further weighted by albedo
       luminance (0.35..1.0); upward ground/rocks and the immediate fire
       pool keep a reduced 0.018 base (avoids over-brightening the core)
       while a wider 0.020 * (1 - smoothstep(1.55,4.20,d)) term gated by
       smoothstep(0.55,0.92,N.y) spreads the warm pool outward onto ground
       and timber. Shadow visibility vis is preserved throughout. */
    float fireHazeUp = smoothstep(0.05, 0.65, N.y);
    float fireHazePool = 1.0 - smoothstep(1.10, 1.55, d);
    float fireHazeAlb = smoothstep(0.012, 0.034, dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
    float fireGroundUp = smoothstep(0.55, 0.92, N.y);
    float fireWidePool = 1.0 - smoothstep(1.55, 4.20, d);
    if(i == 0)
      col += uPointColor[i] * att
           * (mix(0.008 * vis * mix(0.35, 1.0, fireHazeAlb) * (1.0 - 0.30*uSkinShade),
                  0.018 * (1.0 - 0.35*uSkinShade), max(fireHazeUp, fireHazePool))
              + 0.020 * fireGroundUp * fireWidePool);
  }
  /* Spotlights (headlamp cones): point attenuation + cone falloff.
     Shadows ignored in v1 (no shadowVisibility term). */
  for(int i=0;i<2;i++){
    if(i >= uSpotCount) break;
    vec4 sp = uSpotParam[i];
    float inten = sp.x;
    if(inten <= 0.0) continue;
    float rng = max(sp.y, 0.001);
    vec3 Lp = uSpotPos[i] - vWorldPos;
    float d2 = dot(Lp, Lp);
    if(d2 < 1e-6) continue;
    float d = sqrt(d2);
    if(d >= rng) continue;
    float window = 1.0 - d/rng;
    window *= window;
    /* w16-shading: soft range penumbra (no hard cutoff shell). */
    window *= mix(1.0, 1.0 - smoothstep(0.78, 1.0, d/rng), 0.7);
    float att = inten * window / (1.0 + d2*(3.0/(rng*rng)));
    float cosT = dot(-Lp/d, normalize(uSpotDir[i]));
    float cone = smoothstep(sp.w, sp.z, cosT);
    /* w16-shading: wider soft cone penumbra for headlamp falloff. */
    cone = mix(cone, sqrt(cone), 0.45);
    if(cone <= 0.0) continue;
    col += directLight(Lp/d, uSpotColor[i]*att*cone*PI,
                       N, V, albedo, roughness, metallic, F0, 1.0);
  }
  /* View-dependent snow sparkle (snow material only). uSnowSparkle>0
     gates the whole block: for non-snow materials the branch is uniform
     per draw and the driver skips the hashes entirely. World-space cells
     keep glints glued to the surface as the camera moves. */
  if(uSnowSparkle > 0.0){
    /* v16: cool/dim glints on soft ground patches so no bright white
       pinpoints survive the cold ambient grounding. */
    vec3 softGlintTint = (uSoftEdge > 0.5)
      ? mix(vec3(1.0), vec3(0.55, 0.70, 0.95), clamp(uColdMix, 0.0, 1.0))
      : vec3(1.0);
    /* v15: finer cells (14 -> 16/m) and denser gate (.996..1 -> .993..1,
       0.4% -> 0.7% of cells) for a powdery sparkle without star-dots. */
    vec3 cell = floor(vWorldPos * 16.0);
    float h1 = sparkHash(cell + vec3(0.0, 0.0, 0.0));
    float gate = smoothstep(0.993, 1.0, h1);
    if(gate > 0.0){
      float h2 = sparkHash(cell + vec3(19.19, 7.13, 3.71));
      float h3 = sparkHash(cell + vec3(4.37, 23.11, 9.53));
      float h4 = sparkHash(cell + vec3(11.31, 2.97, 17.41));
      vec3 nSpark = normalize(N + 0.55 * (vec3(h2, h3, h4) - 0.5) * 2.0);
      /* Cheap moon-visibility replicate (shadow result wasn't saved):
         faces turned from the moon get no glints. */
      float moonVisDot = max(dot(N, uMoonDir), 0.0);
      /* Wrapped moon side for the glint tint (and to keep faint terminator
         glints): cool skylight on the shadow side, warm on the lit side. */
      float wrapMoon = clamp((dot(N, uMoonDir) + 0.35) / 1.35, 0.0, 1.0);
      if(wrapMoon > 0.0){
        float g = pow(max(dot(reflect(-V, nSpark), uMoonDir), 0.0), 8.0);
        vec3 moonRad = uMoonColor * uMoonIntensity;
        vec3 glintTint = mix(vec3(0.45, 0.62, 1.05), vec3(1.0, 0.88, 0.68), wrapMoon);
        /* v12: ~25% dimmer than v11's (2.5*g + 0.15) / cap 1.2 so snow
           reads as fine glints instead of star-like white dots around the
           hero in court shots. */
        vec3 glint = uSnowSparkle * gate * moonVisDot * moonRad * (1.9 * g + 0.11) * glintTint * softGlintTint;
        col += min(glint, vec3(0.95));
      }
      /* v15: fire-lit snow glints (point slot 0), respecting the fire
         shadow map so the radial shadow fan also reads on snow. */
      if(uPointIntensity[0] > 0.0){
        vec3 Lf = uPointPos[0] - vWorldPos;
        float df = length(Lf);
        float rngF = max(uPointRange[0], 0.001);
        if(df > 1e-4 && df < rngF){
          vec3 Lfn = Lf / df;
          float wf = 1.0 - df/rngF; wf *= wf;
          float attf = uPointIntensity[0] * wf / (1.0 + df*df*(3.0/(rngF*rngF)));
          float visf = fireVisibility(vWorldPos, N);
          float gf = pow(max(dot(reflect(-V, nSpark), Lfn), 0.0), 8.0);
          vec3 fireGlint = uSnowSparkle * gate * max(dot(N, Lfn), 0.0) * visf
                         * uPointColor[0] * attf * (1.9 * gf + 0.11)
                         * vec3(1.0, 0.86, 0.66) * softGlintTint;
          col += min(fireGlint, vec3(0.95));
        }
      }
    }
  }
  /* Ice sheen: subtle teal grazing fill on unlit ice wall/strip/slabs so
     they read as translucent ice against the dark navy surroundings.
     Added in linear HDR space, after all direct/point/spot lighting and
     snow sparkle, before fog and tonemap. */
  if(uIceSheen > 0.5){
    /* w16-shading: depth gradient + rim translucency instead of flat teal.
       Deep/low pockets get a dark saturated blue-teal body, raised strata
       and grazing silhouettes get a brighter cold cyan rim, modulated by
       crevice AO and the detail-perturbed N (no new uniforms or fetches). */
    float fres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 3.0);
    float depth = clamp(0.5 - 0.5*N.y, 0.0, 1.0);
    float strata = 0.5 + 0.5 * sin(vWorldPos.y * 2.7 + vWorldPos.x * 0.9
                                 + dot(N.xz, vec2(2.0, 1.4)));
    float body = mix(0.42, 1.0, 0.55*depth + 0.45*strata) * creviceAO;
    vec3 deepIce = vec3(0.010, 0.046, 0.058);
    vec3 rimIce  = vec3(0.032, 0.135, 0.145);
    col += mix(deepIce, rimIce, fres) * (0.42 + 0.95*fres) * body;
  }
  /* v20 charcoal moon rim: in the fire courtyard only (point slot 0 active,
     so ridge is bit-identical), dark upright cloth/skin gets a restrained
     cool sky/moon fill on its moon-facing side. Gated to dark albedo and
     upright normals so bright banners, snow, ground and stone are untouched;
     the fire's warm rim on the opposite edge is preserved by directLight. */
  if(uPointIntensity[0] > 0.0 || (uSpotCount > 0 && uPointIntensity[3] > 0.0)){
    float charcoalDark = 1.0 - smoothstep(0.012, 0.045,
                       dot(albedo, vec3(0.2126, 0.7152, 0.0722)));
    float charcoalMoon = smoothstep(-0.25, 0.70, dot(N, uMoonDir));
    float charcoalFres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.0);
    float charcoalFill = charcoalDark * (1.0 - smoothstep(0.05, 0.65, N.y))
                       * charcoalMoon * (0.40 + 0.60 * charcoalFres);
    col += uSkyAmbient * uAmbientIntensity * 2.0
         * vec3(0.50, 0.78, 1.45) * charcoalFill;
    /* v23 additive cool slate-blue moon rim on the charcoal coat's moon-
       facing/shaded side (p3 body 56/64/74 B/R 1.32 vs v22 76/64/58 B/R .76).
       The v20 fill above is left untouched so dark ground/stone/timber keep
       their exact v22 shading; uCoatDark restricts this term to the figure. */
    float coatMoon = smoothstep(-0.50, 0.60, dot(N, uMoonDir));
    float coatFres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.0);
    float coatRim = uCoatDark * (1.0 - smoothstep(0.15, 0.75, N.y))
                  * coatMoon * (0.30 + 0.70 * coatFres);
    col += uSkyAmbient * uAmbientIntensity * 3.4
         * vec3(0.22, 0.58, 1.80) * coatRim;
    /* v23 restrained cool moon rim on skin so the damped face keeps p3's
       neutral-warm cast instead of turning orange-only. */
    col += uSkyAmbient * uAmbientIntensity * 2.2
         * vec3(0.32, 0.78, 1.65) * uSkinShade * coatMoon
         * (0.35 + 0.65 * coatFres);
    /* w15-instagram-look: subtle warm fire-facing rim on the heroine's
       charcoal coat / skin edge in the courtyard (ref1), fading with range
       and gated to upright surfaces so ground/stone/timber stay unchanged. */
    if(uPointIntensity[0] > 0.0){
      vec3 Lf = uPointPos[0] - vWorldPos;
      float df = length(Lf);
      float fireFace = smoothstep(0.0, 0.85, dot(N, Lf/max(df, 1e-4)));
      float fireProx = 1.0 - smoothstep(1.0, 4.2, df);
      float fireRim = (uCoatDark + 0.5*uSkinShade) * (1.0 - smoothstep(0.15, 0.75, N.y))
                    * fireFace * fireProx * (0.30 + 0.70 * charcoalFres);
      col += uPointColor[0] * 0.012 * fireRim;
    }
  }
  /* w15-instagram-look: on the lamp-lit ridge, the roped pair gets a warm
     headlamp rim on the beam side and a cool moon rim on the opposite side.
     uPointIntensity[3] > 0 + uSpotCount > 0 isolates the ridge lamp; the
     material gate catches all untextured figure cloth + skin, not environment
     snow/rock/ice. */
  if(uSpotCount > 0 && uPointIntensity[3] > 0.0){
    float figCloth = uHasNormal * (1.0 - uHasRough) * (1.0 - clamp(uMetallic, 0.0, 1.0));
    float figMask = max(max(uCoatDark, uSkinShade), figCloth);
    float rimFres = pow(1.0 - clamp(dot(N, V), 0.0, 1.0), 2.0);
    float rimUp = 1.0 - smoothstep(0.15, 0.75, N.y);
    vec3 Ls = uSpotPos[0] - vWorldPos;
    float lampFace = smoothstep(-0.25, 0.75, dot(N, Ls/max(length(Ls), 1e-4)));
    float moonFace = smoothstep(-0.25, 0.75, dot(N, uMoonDir));
    col += uSpotColor[0] * 0.055 * figMask * rimUp * lampFace * (0.35 + 0.65 * rimFres);
    col += uMoonColor * uMoonIntensity * 0.22 * vec3(0.55, 0.78, 1.20)
         * figMask * rimUp * moonFace * (0.35 + 0.65 * rimFres);
  }
  /* w14-wire: closed-form Beer-Lambert height fog + moon/fire in-scatter
     in linear HDR space before tonemap (premultiplied radiance + opacity). */
  vec4 f = aaComputeFog(vWorldPos);
  vec3 fogged = col * (1.0 - f.a) + f.rgb;
  fragColor = vec4(tonemapOutput(fogged, uExposure), albedoTex.a*uOpacity);
}
)GLSL";

#ifdef __ANDROID__
/* ------------------- Android compact shader tier (Adreno 610) -------------------
   Separate, specialised programs instead of one highp uber-shader with runtime
   branches: fp16 (mediump) ALU runs at 2x fp16 rate on Adreno 6xx, highp is
   kept only for world position, camera vector and shadow coordinates. No
   snow FBM / sparkle hashes, no tangentBasis or normal-map perturb, no height
   parallax, no fire-haze smoothstep stack, no charcoal/coat/skin rim stacks,
   at most 1 fire point + 1 lamp spot, 1 hardware-compared shadow tap per map,
   Narkowicz ACES + sqrt() sRGB encode. Desktop sources above/below are
   untouched and remain bit-identical. */
const char* kSolidVSMobile = R"GLSL(#version 300 es
precision highp float;
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNrm;
layout(location=2) in vec2 aUv;
uniform mat4 uModel;
uniform mat4 uViewProj;
uniform mediump mat3 uNormalMat;
out highp vec3 vWorldPos;
out mediump vec3 vNormal;
out mediump vec2 vUv;
out mediump vec3 vLocalPos;
void main(){
  highp vec4 wp = uModel * vec4(aPos, 1.0);
  vWorldPos = wp.xyz;
  vNormal = normalize(uNormalMat * aNrm);
  vUv = aUv;
  vLocalPos = aPos;
  gl_Position = uViewProj * wp;
}
)GLSL";

/* w15-perf: compact height fog for Adreno 610 — one exp2, no pow, rational
   fire in-scatter; same uniform contract as aaComputeFog so the fog knobs
   remain live. uFogDensCam is the camera-height density folded on CPU. */
const char* kFogChunkMobile = R"GLSL(
vec4 aaComputeFogMobile(highp vec3 worldPos, highp float camDist) {
  if (uFogStrength <= 0.0 || camDist < uFogStart) return vec4(0.0);
  highp vec3 view = worldPos - uFogCamPos;
  highp float slope = clamp(1.0 + uFogHeightFalloff * view.y * 0.5, 0.35, 1.65);
  float optical = uFogDensCam * max(camDist - uFogStart, 0.0) * slope * 1.4427;
  float opacity = min(uFogMaxOpacity, 1.0 - exp2(-optical)) * uFogStrength;
  /* w16-shading: layered blue-grey distance haze (2 mads, no exp/pow, no new
     uniform); distant arches/abyss recede into cold air instead of black. */
  float veil = 0.45 + 0.55 * clamp(1.0 - abs(view.y) * 0.09, 0.0, 1.0);
  vec3 fogRgb = uFogColor * 0.87
              + uFogMoonColor * ((0.18 + 0.16 * veil) * opacity);
  /* Warm fire in-scatter: 1/(1+d^2) from the fragment to the fire, no
     ray projection divide, no exp/pow. */
  highp vec3 fd = worldPos - uFogFirePos;
  fogRgb += uFogFireColor * (0.28 / (1.0 + dot(fd, fd) * 0.38));
  return vec4(fogRgb * opacity, opacity);
}
)GLSL";

const std::string kSolidFSMobile = std::string(R"GLSL(#version 300 es
#define AA_MOBILE 1
precision mediump float;
uniform mediump sampler2D uMap;      /* unit 0 */
uniform mediump sampler2D uSnowMask; /* unit 1 */
uniform highp sampler2DShadow uShadowMap;     /* unit 2 */
uniform highp sampler2DShadow uFireShadowMap; /* unit 3 */
uniform mediump sampler2D uNormalMap; /* unit 4 */
uniform mediump sampler2D uRoughMap;  /* unit 5 */
uniform mediump sampler2D uHeightMap; /* unit 6 */
uniform float uHasNormal;
uniform float uHasRough;
uniform float uHasHeight;
uniform float uParallaxScale;
uniform float uNormalScale;
uniform vec3 uTint;
uniform float uRoughness;
uniform float uMetallic;
uniform float uOpacity;
uniform float uSnowSparkle;  /* >0 -> blue snow hemi + 1-hash detail, no sparkle */
uniform float uUseSnowMask;
uniform vec2 uMaskOrigin;
uniform float uMaskCoverage;
uniform float uIceSheen;
uniform float uSoftEdge;
uniform float uColdMix;
uniform float uSoftFeather;
uniform float uSoftPlanar;
uniform float uCoatDark;
uniform float uSkinShade;
uniform highp vec3 uCamPos;
uniform vec3 uMoonDir;
uniform vec3 uMoonColor;
uniform float uMoonIntensity;
uniform vec3 uSkyAmbient;
uniform vec3 uGroundAmbient;
uniform float uAmbientIntensity;
uniform vec3 uFogColor;
uniform highp float uFogDensity;
uniform float uExposure;
/* w14-wire: fog/IBL/AO contract (mobile tier). */
uniform highp vec3 uFogCamPos;
uniform highp float uFogHeightFalloff;
uniform highp float uFogHeight;
uniform float uFogStart;
uniform float uFogMaxOpacity;
uniform float uFogStrength;
uniform highp float uFogDensCam; /* w15-perf: camera-height fog density (CPU) */
uniform highp vec3 uFogMoonDir;
uniform vec3 uFogMoonColor;
uniform highp vec3 uFogFirePos;
uniform vec3 uFogFireColor;
uniform highp sampler2D uIblEnvMap;
uniform mediump float uIblIntensity;
uniform mediump float uIblYaw;
uniform mediump sampler2D uAo;
uniform highp vec2 uAoInvSize;
uniform float uAoStrength;
uniform vec4 uBannerUv; /* x=enable, y=U tiles, z=V tiles */
uniform highp mat4 uShadowVP;
uniform float uShadowEnabled;
uniform highp mat4 uFireShadowVP;
uniform float uFireShadowEnabled;
uniform vec3 uFirePos;
uniform vec3 uFireColor;
uniform float uFireIntensity;
uniform float uFireRange;
uniform vec3 uSpotPos;
uniform vec3 uSpotDir;
uniform vec3 uSpotColor;
uniform vec4 uSpotParam; /* (intensity, range, cosInner, cosOuter) */
in highp vec3 vWorldPos;
in mediump vec3 vNormal;
in mediump vec2 vUv;
in mediump vec3 vLocalPos;
out vec4 fragColor;
)GLSL") + kFogChunkMobile + aa::IblEnv::glslChunk()
 + aa::GtaoPass::glslChunk() + R"GLSL(

float dither12(vec2 p){
  return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}
float shadowVis(highp vec3 wp, vec3 nrm){
  if(uShadowEnabled < 0.5) return 1.0;
  float slope = clamp(1.0 - clamp(dot(nrm, uMoonDir), 0.0, 1.0), 0.0, 1.0);
  highp vec4 sc = uShadowVP * vec4(wp + nrm * (0.02 + 0.06*slope), 1.0);
  if(sc.w <= 0.0) return 1.0;
  highp vec3 uvz = sc.xyz / sc.w * 0.5 + 0.5;
  if(any(lessThan(uvz, vec3(0.0))) || any(greaterThan(uvz, vec3(1.0)))) return 1.0;
  float bias = clamp(0.0012 + 0.004*slope, 0.0, 0.01);
  return texture(uShadowMap, vec3(uvz.xy, uvz.z - bias));
}
float fireVis(highp vec3 wp, vec3 nrm){
  if(uFireShadowEnabled < 0.5 || uFireIntensity <= 0.0) return 1.0;
  highp vec3 toFire = uFirePos - wp;
  highp float d2 = dot(toFire, toFire);
  if(d2 < 1e-6) return 1.0;
  vec3 L = toFire * inversesqrt(d2);
  float slope = clamp(1.0 - abs(dot(nrm, L)), 0.0, 1.0);
  highp vec4 sc = uFireShadowVP * vec4(wp + nrm * (0.012 + 0.025*slope), 1.0);
  if(sc.w <= 0.0) return 1.0;
  highp vec3 uvz = sc.xyz / sc.w * 0.5 + 0.5;
  if(any(lessThan(uvz, vec3(0.0))) || any(greaterThan(uvz, vec3(1.0)))) return 1.0;
  float bias = clamp(0.0003 + 0.0012*slope, 0.0, 0.004);
  return texture(uFireShadowMap, vec3(uvz.xy, uvz.z - bias));
}
void main(){
  /* Soft ground snow patches: cheap dithered alpha-to-coverage feather. */
  if(uSoftEdge > 0.5){
    float core = (uSoftPlanar > 0.5)
      ? 1.0 - clamp(length((vUv - 0.5) * 2.0), 0.0, 1.0)
      : 1.0 - cos(clamp(vUv.y - 1.0, 0.0, 1.0) * 1.5707963);
    core *= mix(0.70, 1.0, smoothstep(-0.015, 0.085, vLocalPos.y));
    if(smoothstep(0.0, clamp(uSoftFeather, 0.10, 0.60), core) < dither12(gl_FragCoord.xy)) discard;
  }
  highp vec3 camVec = uCamPos - vWorldPos;
  highp float camD2 = dot(camVec, camVec);
  highp float invCamDist = inversesqrt(camD2);
  highp float camDist = camD2 * invCamDist;
  vec3 N0 = normalize(vNormal);
  if(!gl_FrontFacing) N0 = -N0;
  vec3 V = camVec * invCamDist;
  /* Derivative cotangent frame lifted from ashfall-native shaders.h:497-509
     (author's prior project; identical to three.js r180 MIT
     normalmap_pars_fragment.glsl.js getTangentFrame). Evaluated ONLY when
     this draw has a normal map or near-field height parallax. */
  mediump vec3 T = vec3(1.0, 0.0, 0.0);
  mediump vec3 B = vec3(0.0, 1.0, 0.0);
  bool nearRelief = (uHasHeight > 0.5 && uParallaxScale > 0.0 && camDist < 8.0);
  if(uHasNormal > 0.5 || nearRelief){
    /* w15-perf: fp16 cotangent frame (Adreno 610 half-rate highp ALU). */
    mediump vec3 dp1 = dFdx(vWorldPos), dp2 = dFdy(vWorldPos);
    mediump vec2 duv1 = dFdx(vUv), duv2 = dFdy(vUv);
    mediump vec3 dp2perp = cross(dp2, N0), dp1perp = cross(N0, dp1);
    mediump vec3 t = dp2perp * duv1.x + dp1perp * duv2.x;
    mediump vec3 b = dp2perp * duv1.y + dp1perp * duv2.y;
    mediump float m = max(dot(t, t), dot(b, b));
    if(m > 1e-10){
      mediump float inv = inversesqrt(m);
      T = t * inv; B = b * inv;
    }
  }
  /* 1 height tap max: near-field 1-step parallax + crevice AO from the same
     sample (desktop kSolidFS formula, deepened to 0.55 in mortar joints).
     Beyond 8 m both parallax and the height fetch are skipped. */
  vec2 uv = vUv;
  if(uBannerUv.x > 0.5){
    vec2 st = (vUv - vec2(0.01, 0.25)) / vec2(0.22, 0.72);
    st = 1.0 - abs(fract(st * uBannerUv.yz * 0.5) * 2.0 - 1.0);
    uv = vec2(0.01, 0.25) + st * vec2(0.22, 0.72);
  }
  float creviceAO = 1.0;
  vec2 reliefTilt = vec2(0.0);
  if(nearRelief){
    float h0 = texture(uHeightMap, uv).r;
    vec2 vt = vec2(dot(V, T), dot(V, B)) / max(dot(V, N0), 0.35);
    vt = clamp(vt, vec2(-1.5), vec2(1.5));
    uv = uv - vt * (h0 * uParallaxScale);
    creviceAO = mix(0.38, 1.0, smoothstep(0.10, 0.62, h0));
    /* w16-shading: screen-space height gradient adds micro-relief with zero
       extra texture fetches (1 dFdx/1 dFdy + 1 mad); readable at 400x225. */
    reliefTilt = clamp(vec2(dFdx(h0), dFdy(h0)) * 1.6, vec2(-0.40), vec2(0.40));
  }
  vec4 tex = texture(uMap, uv);
  vec3 albedo = tex.rgb * uTint * mix(0.68, 1.02, creviceAO);
  if(uBannerUv.x > 0.5)
    albedo = mix(albedo, vec3(0.30, 0.27, 0.22) * uTint, uBannerUv.w);
  if(uUseSnowMask > 0.5){
    vec2 muv = (vWorldPos.xz - uMaskOrigin) / max(uMaskCoverage, 1e-4) + 0.5;
    if(muv.x >= 0.0 && muv.x <= 1.0 && muv.y >= 0.0 && muv.y <= 1.0){
      vec4 m = texture(uSnowMask, vec2(muv.x, 1.0 - muv.y));
      albedo *= mix(vec3(1.0), vec3(0.30, 0.42, 0.66), m.r);
      albedo = mix(albedo, vec3(0.50, 0.60, 0.75), m.g*0.22);
    }
  }
  bool snow = uSnowSparkle > 0.001;
  if(max(step(0.001, uSnowSparkle), uUseSnowMask) > 0.5)
    albedo *= 0.965 + 0.07 * dither12(floor(vWorldPos.xz * 3.1));
  /* w16-shading: world-space macro breakup (biome-neutral, textured PBR only,
     0 fetches). Smooth 2x2 bilinear gradient noise at ~4 m scale breaks tile
     repetition without hard cell edges or any new uniform. */
  if(uHasRough > 0.5){
    /* Fold highp world coords before the mediump hash so macro breakup stays
       anchored (no swimming) even metres/centuries into an infinite world. */
    highp vec2 wp = mod(vWorldPos.xz, 256.0);
    highp float wy = mod(vWorldPos.y, 128.0);
    mediump vec2 mp = wp * 0.24 + vec2(wy * 0.17, -wy * 0.13);
    mediump vec2 mi = floor(mp), mf = fract(mp);
    mf = mf * mf * (3.0 - 2.0 * mf);
    mediump float m = mix(mix(dither12(mi), dither12(mi + vec2(1.0, 0.0)), mf.x),
                          mix(dither12(mi + vec2(0.0, 1.0)), dither12(mi + vec2(1.0, 1.0)), mf.x),
                          mf.y);
    albedo *= 0.88 + 0.24 * m;
  }
  if(uSoftEdge > 0.5){
    vec3 amb = uSkyAmbient + uGroundAmbient + vec3(0.008, 0.012, 0.022);
    albedo *= mix(vec3(1.0), amb * (0.86 / max(amb.b, 1e-4)), clamp(uColdMix, 0.0, 1.0));
  }
  vec3 N = N0;
  if(uHasNormal > 0.5){
    /* 1 normal tap; three.js r180 MIT normal_fragment_maps.glsl.js tbn*mapN.
       w16-shading: 1.45x normal contrast + height-gradient tilt (1-2 mads,
       zero extra fetches) keeps micro-relief legible at 400x225. */
    vec2 nxy = texture(uNormalMap, uv).xy * 2.0 - 1.0;
    nxy *= uNormalScale * 1.45;
    nxy += reliefTilt;
    nxy = clamp(nxy, vec2(-0.85), vec2(0.85));
    float nz = sqrt(max(1.0 - dot(nxy, nxy), 0.05));
    N = normalize(T * nxy.x + B * nxy.y + N0 * nz);
  }
  float rough = uRoughness;
  if(uHasRough > 0.5) rough = clamp(texture(uRoughMap, uv).g, 0.04, 1.0);
  float kdScale = 1.0 - uMetallic;
  float ny = N.y*0.5 + 0.5;
  float ao = (0.80 + 0.20*ny) * clamp(0.78 + vWorldPos.y*0.045, 0.62, 1.0)
           * mix(1.0, creviceAO, 0.55);
  float gtao = aaGtaoFactor(gl_FragCoord.xy, uCamPos, vWorldPos, uAoStrength);
  vec3 hemi = mix(uGroundAmbient, uSkyAmbient, ny) * uAmbientIntensity * ao * gtao
            * vec3(0.96, 1.00, 1.10);
  if(snow) hemi *= vec3(0.55, 0.72, 1.05);
  vec3 F0 = mix(vec3(0.04), albedo, uMetallic);
  vec3 diffuseCol = albedo * kdScale;
  vec3 col = hemi * (diffuseCol + F0*(0.25 + 0.75*uMetallic));
  /* w15-perf mobile IBL tier: 1 irradiance fetch at integer mip 4, no yaw
     trig, no prefiltered specular fetch and no DFG math. Blended with the
     existing hemisphere ambient via ao. */
  if(uIblIntensity > 0.001){
    col += aaIblSampleAtlas(N, 1.0) * uIblIntensity * diffuseCol
         * (uAmbientIntensity * ao);
  }

  /* Moon directional + 1 hardware shadow compare. */
  float moonVis = shadowVis(vWorldPos, N);
  float mdl = max(dot(N, uMoonDir), 0.0);
  vec3 moonRad = uMoonColor * uMoonIntensity;
  col += albedo * kdScale * moonRad * mdl * moonVis;
  if(rough < 0.9){
    vec3 H = normalize(uMoonDir + V);
    float s = max(dot(N, H), 0.0);
    s *= s; s *= s; s *= s; /* ^8, no pow */
    float rf = 1.0 - rough;
    col += F0 * s * rf * rf * 1.6 * moonRad * mdl * moonVis;
  }
  if(snow) col += hemi * vec3(0.06, 0.09, 0.16) * (1.0 - moonVis);

  /* Fire (point slot 0): 1 point, 1 shadow tap, merged warm ground bounce. */
  if(uFireIntensity > 0.0){
    highp vec3 Lp = uFirePos - vWorldPos;
    highp float d2 = dot(Lp, Lp);
    float rng = max(uFireRange, 0.001);
    if(d2 < rng*rng && d2 > 1e-6){
      highp float d = sqrt(d2);
      float w = 1.0 - d/rng; w *= w;
      w *= mix(1.0, 1.0 - smoothstep(0.78, 1.0, d/rng), 0.7);
      float att = uFireIntensity * w / (1.0 + d2*(3.0/(rng*rng)));
      float ndl = max(dot(N, Lp/d), 0.0);
      float fvis = fireVis(vWorldPos, N);
      vec3 fRad = uFireColor * att * (1.0 - 0.42*uSkinShade);
      col += albedo * kdScale * fRad * ndl * fvis;
      col += fRad * albedo * fvis * (0.018 + 2.00*smoothstep(0.55, 0.92, N.y)*ndl);
    }
  }
  /* Lamp cone (spot slot 0 only). */
  if(uSpotParam.x > 0.0){
    highp vec3 Lp = uSpotPos - vWorldPos;
    highp float d2 = dot(Lp, Lp);
    float rng = max(uSpotParam.y, 0.001);
    if(d2 < rng*rng && d2 > 1e-6){
      highp float d = sqrt(d2);
      float w = 1.0 - d/rng; w *= w;
      w *= mix(1.0, 1.0 - smoothstep(0.78, 1.0, d/rng), 0.7);
      float att = uSpotParam.x * w / (1.0 + d2*(3.0/(rng*rng)));
      float cone = smoothstep(uSpotParam.w, uSpotParam.z,
                              dot(-Lp/d, normalize(uSpotDir)));
      col += albedo * kdScale * uSpotColor * att * cone * max(dot(N, Lp/d), 0.0);
    }
  }
  if(uIceSheen > 0.5){
    /* w16-shading: compact depth gradient + rim translucency (0 fetches). */
    float f = 1.0 - clamp(dot(N, V), 0.0, 1.0); f *= f * f;
    float body = mix(0.42, 1.0, 0.55 * clamp(0.5 - 0.5*N.y, 0.0, 1.0)
                              + 0.45 * (0.5 + 0.5 * sin(vWorldPos.y * 2.7)));
    col += mix(vec3(0.010, 0.046, 0.058), vec3(0.032, 0.135, 0.145), f)
         * (0.42 + 0.95*f) * body;
  }
  // Soft sky fill keeps skin legible under the fringe at phone resolution.
  col += albedo * uSkinShade * vec3(0.13, 0.16, 0.23) * (0.55 + 0.45*ny);
  /* Compact cool moon rim on the charcoal coat (replaces the v20/v23 stacks). */
  col += uSkyAmbient * uAmbientIntensity * 0.9
       * vec3(0.22, 0.58, 1.80) * uCoatDark * max(dot(N, uMoonDir), 0.0);
  /* w15-instagram-look: compact warm headlamp rim on the ridge pair's
     lamp-facing edge (uSpotParam.x > 0 only). */
  if(uSpotParam.x > 0.0){
    highp vec3 Ls = uSpotPos - vWorldPos;
    float lampFace = max(dot(N, Ls/max(length(Ls), 1e-4)), 0.0);
    float fres = 1.0 - clamp(dot(N, V), 0.0, 1.0);
    col += uSpotColor * 0.045 * (uCoatDark + uSkinShade) * lampFace * fres;
  }

  vec4 f = aaComputeFogMobile(vWorldPos, camDist);
  vec3 x = (col * (1.0 - f.a) + f.rgb) * uExposure;
  vec3 tm = clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14), 0.0, 1.0);
  fragColor = vec4(sqrt(tm), tex.a*uOpacity);
}
)GLSL";

const char* kTonemapChunkMobile = R"GLSL(
vec3 tonemapOutput(vec3 linearHDR, float exposure){
  vec3 x = max(linearHDR * exposure, vec3(0.0));
  vec3 c = clamp((x*(2.51*x+0.03))/(x*(2.43*x+0.59)+0.14), 0.0, 1.0);
  return sqrt(c); /* ~sRGB, no pow() */
}
float fogFactorExp2(float density, float dist){
  float d2 = density*density*dist*dist;
  return clamp(1.0 - exp(-d2), 0.0, 1.0);
}
)GLSL";

const std::string kFlatFSMobile = std::string(R"GLSL(#version 300 es
precision mediump float;
uniform vec3 uColor;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uExposure;
in highp vec3 vWorldPos;
out vec4 fragColor;
)GLSL") + kTonemapChunkMobile + R"GLSL(
void main(){
  float ff = fogFactorExp2(uFogDensity, length(uCamPos - vWorldPos));
  fragColor = vec4(tonemapOutput(mix(uColor, uFogColor, ff), uExposure), 1.0);
}
)GLSL";

const std::string kSpriteFSMobile = std::string(R"GLSL(#version 300 es
precision mediump float;
uniform mediump sampler2D uTex;
uniform vec3 uTint;
uniform float uOpacity;
uniform float uExposure;
in vec2 vUv;
in float vFogFade;
out vec4 fragColor;
)GLSL") + kTonemapChunkMobile + R"GLSL(
void main(){
  vec4 t = texture(uTex, vUv);
  fragColor = vec4(tonemapOutput(t.rgb*uTint, uExposure), t.a*uOpacity*vFogFade);
}
)GLSL";

/* Post pass: 3 bloom taps (center + 2 axis), mild toe/warm-highlight grade,
   sqrt-free vignette and 1-op interleaved-gradient grain. Drops the desktop
   aurora sine stack and the 6-hash stipple/grain/grade stack. */
const char* kPostFSMobile = R"GLSL(#version 300 es
precision mediump float;
uniform mediump sampler2D uScene;
uniform mediump sampler2D uGodRayTex;
uniform vec2 uRes;
uniform float uVignette;
uniform float uGrain;
uniform float uBloom;
uniform vec3 uGodRayTint;
uniform float uGodRay;
in vec2 vUv;
out vec4 fragColor;
/* w15-instagram-look: compact 4x4 Bayer ordered dither (0..15). */
float aaBayer4(vec2 p){
  vec2 q = floor(mod(p, 4.0));
  vec2 lo = mod(q, 2.0);
  vec2 hi = floor(q * 0.5);
  return 4.0*(2.0*abs(lo.x-lo.y)+lo.y) + (2.0*abs(hi.x-hi.y)+hi.y);
}
void main(){
  vec4 c = texture(uScene, vUv);
  vec3 col = c.rgb;
  if(uBloom > 0.0){
    vec2 px = 2.0 / max(uRes, vec2(1.0));
    vec3 b = max(texture(uScene, vUv).rgb - 0.45, 0.0)*0.40;
    b += max(texture(uScene, vUv + vec2(px.x, 0.0)).rgb - 0.45, 0.0)*0.30;
    b += max(texture(uScene, vUv - vec2(0.0, px.y)).rgb - 0.45, 0.0)*0.30;
    col += uBloom * b;
  }
  if(uGodRay > 0.001){
    col += uGodRayTint * (texture(uGodRayTex, vUv).r * (uGodRay * 0.18));
  }
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col *= mix(0.78, 1.0, smoothstep(0.0, 0.34, lum));
  col += vec3(0.022 * (1.0 - smoothstep(0.0, 0.18, lum)));
  col *= mix(vec3(1.0), vec3(1.05, 0.99, 0.93), smoothstep(0.45, 0.85, lum));
  vec2 q = vUv - 0.5;
  col *= 1.0 - uVignette * smoothstep(0.10, 0.45, dot(q, q));
  float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
  col += (n - 0.5) * uGrain;
  float bayLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float bayGate = smoothstep(0.015, 0.07, bayLum) * (1.0 - smoothstep(0.22, 0.48, bayLum));
  col += vec3(0.022 * ((aaBayer4(gl_FragCoord.xy) + 0.5)/16.0 - 0.5) * bayGate);
  fragColor = vec4(clamp(col, 0.0, 1.0), c.a);
}
)GLSL";
#endif

const char* kFlatVS = R"GLSL(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uModel;
uniform mat4 uViewProj;
out vec3 vWorldPos;
void main(){
  vec4 wp = uModel * vec4(aPos, 1.0);
  vWorldPos = wp.xyz;
  gl_Position = uViewProj * wp;
}
)GLSL";

const std::string kFlatFS = std::string(R"GLSL(#version 300 es
precision highp float;
uniform vec3 uColor;
uniform vec3 uCamPos;
uniform vec3 uFogColor;
uniform float uFogDensity;
uniform float uExposure;
in vec3 vWorldPos;
out vec4 fragColor;
)GLSL") + kTonemapChunk + R"GLSL(
void main(){
  float dist = length(uCamPos - vWorldPos);
  float ff = fogFactorExp2(uFogDensity, dist);
  vec3 fogged = mix(uColor, uFogColor, ff);
  fragColor = vec4(tonemapOutput(fogged, uExposure), 1.0);
}
)GLSL";

/* Post pass: fullscreen triangle from gl_VertexID (no attribs, empty VAO).
   Works on display values: scene shaders already ACES-tonemapped +
   sRGB-encoded into the FBO, so this pass only adds bloom, darkens
   (vignette) and adds grain. No tonemapping here. Bloom is
   display-referred (post-tonemap) cheap bloom: soft 9-tap bright-pass
   blur on the copied frame, no HDR buffer or mip chain. */
const char* kPostVS = R"GLSL(#version 300 es
out vec2 vUv;
void main(){
  vec2 p = vec2(float((gl_VertexID<<1)&2), float(gl_VertexID&2));
  vUv = p;
  gl_Position = vec4(p*2.0-1.0, 0.0, 1.0);
}
)GLSL";

const std::string kPostFS = std::string(R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uScene;
uniform vec2 uRes;
uniform float uTime;
uniform float uVignette;
uniform float uGrain;
uniform float uBloom;
uniform float uStipple;
/* v17 opt-in procedural aurora borealis: 0 = off (bit-identical to v16). */
uniform float uAurora;
/* v18 opt-in half-res radial god-ray shafts: 0 = off (bit-identical to v17). */
uniform sampler2D uGodRayTex;
uniform vec3 uGodRayTint;
uniform float uGodRay;
in vec2 vUv;
out vec4 fragColor;
float hash12(vec2 p){
  vec3 p3 = fract(vec3(p.xyx)*0.1031);
  p3 += dot(p3, p3.yzx+33.33);
  return fract((p3.x+p3.y)*p3.z);
}
float grainChannel(vec2 px, float frame, float chan){
  return hash12(px + vec2(chan*17.0, chan*29.0) + vec2(frame*19.19, frame*7.13));
}
/* w15-instagram-look: 4x4 Bayer ordered dither (0..15), recursive
   B4 = 4*B2(lo) + B2(hi), B2(a,b) = 2*(a^b)+b for 0/1 bits. */
float aaBayer4(vec2 p){
  vec2 q = floor(mod(p, 4.0));
  vec2 lo = mod(q, 2.0);
  vec2 hi = floor(q * 0.5);
  float b2lo = 2.0 * abs(lo.x - lo.y) + lo.y;
  float b2hi = 2.0 * abs(hi.x - hi.y) + hi.y;
  return 4.0 * b2lo + b2hi;
}
vec3 brightOf(vec3 rgb){
  float lum = dot(rgb, vec3(0.2126, 0.7152, 0.0722));
  /* Lowered from (.55,.95) to (.42,.85) so HDR-tinted flames/embers
     (~2.4-3.6 before tonemap) and warm lamp pools still bloom. */
  return rgb * smoothstep(0.42, 0.85, lum);
}
/* v17 procedural aurora borealis — analytic screen-space night sky, no
   geometry/textures. Three cheap sine layers form slow-drifting vertical
   curtain folds in vec2(uv.x*k + t*drift, uv.y*k); a soft ribbon envelope
   peaked around uv.y ~0.72..0.90 with tapered wispy vertical striations and
   a faint violet upper fringe keeps it atmospheric rather than neon. t is
   stepped to 24fps to match the stipple/grain cadence. */
vec3 auroraCurtain(vec2 uv, float t){
  float x = uv.x;
  float fold = sin(x * 7.3 + t * 0.15) * 0.050
             + sin(x * 14.7 - t * 0.10 + 1.9) * 0.022
             + sin(x * 26.1 + t * 0.06 + 0.7) * 0.009;
  /* Signed vertical distance to the ribbon centre (~0.90 + fold); d>0 is
     the upper sky edge where the faint violet fringe lives. */
  float d = uv.y - (0.90 + fold);
  float ribbon = 1.0 - smoothstep(0.015, 0.215, abs(d));
  float sway = sin(x * 9.0 + t * 0.12) * 1.6;
  float rayA = 0.55 + 0.45 * sin(x * 39.0 + sway + t * 0.18);
  float rayB = 0.62 + 0.38 * sin(x * 83.0 - sway * 0.7 - t * 0.14 + 2.3);
  float stria = mix(0.28, 1.0, rayA * rayB);
  float band = smoothstep(0.72, 0.86, uv.y)
             * (1.0 - smoothstep(0.96, 1.00, uv.y));
  float mask = ribbon * stria * band;
  float fringe = smoothstep(0.01, 0.10, d)
               * (1.0 - smoothstep(0.10, 0.27, d)) * band * (0.45 + 0.55*rayA);
  return vec3(0.10, 0.20, 0.48) * (0.130 * mask)
       + vec3(0.16, 0.11, 0.40) * (0.075 * fringe);
}
void main(){
  vec4 c = texture(uScene, vUv);
  vec3 col = c.rgb;
  /* v22: subtle cold blue-violet wisp in the uppermost dark sky only.
     v21's green-heavy (0.08,0.55,0.42)*0.235 ribbon at 1.8x washed the
     whole upper sky teal (top15 L 50.5) and tinted the arch mist. Trim to
     blue-dominant low-amplitude folds at 0.85x (0.47x of v21) and raise
     the gate to lum 0.20..0.30 with vUv.y 0.78..0.88 so no glow spills
     into archFog, banners, fire or snow. A separate coldVoid depth tint
     restores navy-blue arch mist without green. */
  if(uAurora > 0.001){
    /* Gentle upper-sky deepening toward ref1's dark navy frees luminance
       headroom for the blue-violet wisp without touching arch mist/ground. */
    col *= 1.0 - 0.045 * smoothstep(0.80, 0.94, vUv.y);
    float skyLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float skyGate = (1.0 - smoothstep(0.20, 0.30, skyLum))
                  * smoothstep(0.78, 0.88, vUv.y);
    float aurTime = floor(uTime*24.0)/24.0;
    col += auroraCurtain(vUv, aurTime)
         * (0.85 * clamp(uAurora, 0.0, 1.25) * skyGate);
    float voidLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float coldVoid = smoothstep(1.10, 1.45, col.b/max(col.r, 1e-3))
                   * (1.0 - smoothstep(0.12, 0.32, voidLum))
                   * smoothstep(0.35, 0.60, vUv.y);
    col.r *= 1.0 - 0.18 * coldVoid * clamp(uAurora, 0.0, 1.25);
    col.b += 0.025 * coldVoid * clamp(uAurora, 0.0, 1.25);
  }
  if(uBloom > 0.0){
    vec2 texel = 1.0 / max(uRes, vec2(1.0));
)GLSL")
#ifdef __ANDROID__
  + R"GLSL(
    /* Mobile tier: 5-tap bright-pass bloom (center .44 + 4 axis .14,
       weights sum to 1.0) instead of 17 taps; keeps a soft fire/lamp halo. */
    vec3 blur = brightOf(texture(uScene, vUv).rgb) * 0.44;
    blur += brightOf(texture(uScene, vUv + vec2( 2.0, 0.0)*texel).rgb) * 0.14;
    blur += brightOf(texture(uScene, vUv + vec2(-2.0, 0.0)*texel).rgb) * 0.14;
    blur += brightOf(texture(uScene, vUv + vec2(0.0,  2.0)*texel).rgb) * 0.14;
    blur += brightOf(texture(uScene, vUv + vec2(0.0, -2.0)*texel).rgb) * 0.14;
)GLSL"
#else
  + R"GLSL(    /* Weighted bright-pass blur; weights sum to exactly 1.000. Inner 9
       taps scaled to 0.84 of v11 (center .248, edges .099, corners .049)
       plus a soft outer halo ring (axis +-6px .025 each, diagonal
       +-10px .015 each, total .16) so fire/headlamp get a gentle halo.
       Bright-pass is per-tap: a bright neighbor blooms even if the
       center is dark. */
    vec3 blur = brightOf(texture(uScene, vUv).rgb) * 0.248;
    blur += brightOf(texture(uScene, vUv + vec2( 2.0, 0.0)*texel).rgb) * 0.099;
    blur += brightOf(texture(uScene, vUv + vec2(-2.0, 0.0)*texel).rgb) * 0.099;
    blur += brightOf(texture(uScene, vUv + vec2(0.0,  2.0)*texel).rgb) * 0.099;
    blur += brightOf(texture(uScene, vUv + vec2(0.0, -2.0)*texel).rgb) * 0.099;
    blur += brightOf(texture(uScene, vUv + vec2( 3.0,  3.0)*texel).rgb) * 0.049;
    blur += brightOf(texture(uScene, vUv + vec2(-3.0,  3.0)*texel).rgb) * 0.049;
    blur += brightOf(texture(uScene, vUv + vec2( 3.0, -3.0)*texel).rgb) * 0.049;
    blur += brightOf(texture(uScene, vUv + vec2(-3.0, -3.0)*texel).rgb) * 0.049;
    blur += brightOf(texture(uScene, vUv + vec2( 6.0,  0.0)*texel).rgb) * 0.025;
    blur += brightOf(texture(uScene, vUv + vec2(-6.0,  0.0)*texel).rgb) * 0.025;
    blur += brightOf(texture(uScene, vUv + vec2( 0.0,  6.0)*texel).rgb) * 0.025;
    blur += brightOf(texture(uScene, vUv + vec2( 0.0, -6.0)*texel).rgb) * 0.025;
    blur += brightOf(texture(uScene, vUv + vec2(10.0, 10.0)*texel).rgb) * 0.015;
    blur += brightOf(texture(uScene, vUv + vec2(-10.0, 10.0)*texel).rgb) * 0.015;
    blur += brightOf(texture(uScene, vUv + vec2(10.0,-10.0)*texel).rgb) * 0.015;
    blur += brightOf(texture(uScene, vUv + vec2(-10.0,-10.0)*texel).rgb) * 0.015;
)GLSL"
#endif
  + R"GLSL(    col = col + uBloom*blur;
  }
  /* v18 cheap god rays: additive half-res radial shafts with warm tint,
     gated to lum<0.45 so snow/fire/hero never clip. One bilinear tap only
     for dark pixels; the grade/vignette/grain below treat it like the sky. */
  if(uGodRay > 0.001){
    float grLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
    float grGate = 1.0 - smoothstep(0.36, 0.45, grLum);
    if(grGate > 0.001){
      float shaft = texture(uGodRayTex, vUv).r;
      col += uGodRayTint * (shaft * (uGodRay * 0.18 * grGate));
    }
  }
  /* Painterly grade (display-referred, after bloom, before vignette/grain):
     1) Softened shadow-floor toe (.77 vs .74) + gentle S-curve + neutral
        shadow pedestal keeps p10 ~14-15 and %<12 ~5 without crushing the
        dark arch silhouettes; released above lum .34 so fire/lamp
        highlights are protected. 2) Blue-cast neutralization at 60% of v12
        weight on low-lum blue snow via unchanged B/G guard: teal ice
        (b/g<=1.18) stays cyan, dark navy sky keeps its hue. 3) Split-tone:
        warm amber highlights at .25, deep navy shadows at .45, plus a
        strictly gated warm highlight boost (r>b*.95, lum>.45) that pushes
        headlamp/fire R/B warmer without touching dark snow or cyan ice.
        4) Gentle shoulder over lum .82 (no hard clipping). */
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float toe = smoothstep(0.0, 0.34, lum);
  float shadowMul = mix(0.77, 1.0, toe);
  float sCurve = mix(lum, lum*lum*(3.0-2.0*lum), 0.10);
  col *= shadowMul * (sCurve / max(lum, 1e-4));
  float lum1 = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float blueDom = smoothstep(1.18, 1.48, col.b / max(col.g, 1e-3));
  float midN = smoothstep(0.12, 0.26, lum1) * (1.0 - smoothstep(0.70, 0.95, lum1));
  float darkN = smoothstep(0.015, 0.04, lum1) * (1.0 - smoothstep(0.08, 0.14, lum1));
  col.b *= 1.0 - (0.204*midN + 0.132*darkN) * blueDom;
  col.r += (0.036*midN + 0.0072*darkN) * blueDom;
  col.g += 0.0084 * midN * blueDom;
  lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col *= mix(vec3(1.0), vec3(1.06, 0.99, 0.92),
             smoothstep(0.35, 0.85, lum)*0.25);
  /* Targeted warm highlight boost: bright warm-ish pixels only (lum>.45
     and r>0.95*b) gain R/B so the headlamp beam and fire core read warm
     white; dark blue snow (lum<.35) and strict-cyan ice (r/b<.6) get 0. */
  float warmHi = smoothstep(0.45, 0.85, lum)
               * smoothstep(0.95, 1.05, col.r / max(col.b, 1e-3));
  col.r *= 1.0 + 0.06*warmHi;
  col.b *= 1.0 - 0.06*warmHi;
  col = mix(col, col*vec3(0.96, 0.96, 1.02) + vec3(0.0, 0.0, 0.004),
            (1.0 - smoothstep(0.10, 0.45, lum))*0.45);
  col *= 1.0 - 0.10 * smoothstep(0.82, 1.0,
                                 dot(col, vec3(0.2126, 0.7152, 0.0722)));
  float sh = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col += vec3(0.024*(1.0 - smoothstep(0.0, 0.18, sh))
            + 0.006*(1.0 - smoothstep(0.0, 0.05, sh)));
  vec2 q = vUv - 0.5;
  float vg = smoothstep(0.45, 0.95, length(q)*1.42);
  col *= 1.0 - uVignette*vg;
  float frame = floor(uTime*24.0);
  /* v15 optional halftone/stipple grain (24fps via hash12): positive-only
     specks in dark blue sky (cannot raise %<12), zero-mean dither in
     midtones; cyan ice and bright warm cores excluded by guards. */
  if(uStipple > 0.0){
    float lumS = dot(col, vec3(0.2126, 0.7152, 0.0722));
    /* v22: dark-sky snow stipple — widen the lum window to the navy sky
       (lumS ~0.16) and exempt dark sky from the cyan-ice guard so faint
       drifting specks read in the upper negative space like ref1; ground,
       banners, fire and bright cyan ice stay unchanged. */
    float blueSky = smoothstep(1.00, 1.30, col.b/max(col.g, 1e-3))
                  * (1.0 - smoothstep(0.12, 0.24, lumS));
    float midBand = smoothstep(0.10, 0.28, lumS)
                  * (1.0 - smoothstep(0.50, 0.80, lumS));
    float cyanGuard = 1.0 - 0.85
                      * smoothstep(0.95, 1.25, col.b/max(col.r, 1e-3))
                      * smoothstep(1.20, 1.40, col.g/max(col.r, 1e-3))
                      * smoothstep(0.18, 0.30, lumS);
    vec2 sPx = floor(vUv*uRes*0.5); /* 2x2 px stipple cells */
    float hS = hash12(sPx + vec2(frame*3.71, frame*11.3));
    /* v23: courtyard-only navy-sky snow stipple/dash contrast. Courtyard
       god-ray strength is .80 (ridge is 0..0.45), and its clear sky has
       b/r ~2.83 vs ridge blizzard sky ~2.0; gate to upper dark navy sky so
       the ridge blizzard, midtones and ground stay byte-identical. */
    float courtSky = step(0.60, uGodRay)
                   * smoothstep(2.25, 2.60, col.b/max(col.r, 1e-3))
                   * smoothstep(0.52, 0.70, vUv.y);
    float darkSpeck = step(0.78, hS) * ((hS - 0.78)/0.22)
                    * uStipple * (0.40 + 0.35*courtSky) * blueSky * cyanGuard;
    /* Sparse 3x2 px drifting dashes (~10-20 display L) in dark upper sky. */
    vec2 dPx = floor(vUv*uRes / vec2(3.0, 2.0));
    float hD = hash12(dPx + vec2(frame*5.17, frame*9.31) + vec2(31.7, 17.3));
    float darkDash = step(0.994, hD) * ((hD - 0.994)/0.006)
                   * (uStipple*5.0) * courtSky * blueSky * cyanGuard;
    /* hash12 mean ~0.374 on this coordinate range (bias of the sin-free
       hash), so subtract its measured mean to keep midtone dither zero-mean. */
    float midDither = (hash12(sPx + vec2(frame*13.7, frame*5.3)) - 0.374)
                    * (uStipple*1.0) * midBand * cyanGuard;
    col += vec3(darkSpeck + midDither) + vec3(0.86, 0.93, 1.0) * darkDash;
  }
  vec2 px = floor(vUv*uRes);
  col.r += (grainChannel(px, frame, 0.0)-0.5)*uGrain;
  col.g += (grainChannel(px, frame, 1.0)-0.5)*uGrain;
  col.b += (grainChannel(px, frame, 2.0)-0.5)*uGrain;
  /* w15-instagram-look: 4x4 Bayer ordered dither on dark/mid navy values
     (~2-3 display luma amplitude, 2-4 px dot screen after the low-res FBO
     upscale), giving Deathzone's gritty retro atmospheric texture while the
     warm cone and bright ice/snow stay clean. */
  float bayLum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float bayGate = smoothstep(0.015, 0.07, bayLum) * (1.0 - smoothstep(0.22, 0.48, bayLum));
  float bay = (aaBayer4(px) + 0.5)/16.0 - 0.5;
  col += vec3(0.022 * bay * bayGate);
  fragColor = vec4(clamp(col, 0.0, 1.0), c.a);
}
)GLSL";

/* v18 cheap god rays — pass 1 (half-res occlusion source). Reads the
   full-res display-space scene copy (postTex), extracts bright warm/light
   pixels around the projected light source and adds a soft core glow there.
   Dark sky and arch silhouettes stay exactly 0 so geometry naturally cuts
   the shafts in pass 2. Pixels outside the radial gate early-out before
   sampling, so typical cost is well under one tap per half-res pixel. */
const char* kGodRayOccFS = R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uScene;
uniform vec2 uLightPos;
uniform float uAspect;
in vec2 vUv;
out vec4 fragColor;
void main(){
  vec2 d = (vUv - uLightPos) * vec2(uAspect, 1.0);
  float dist = length(d);
  /* Gate radius in screen-height units; core glow is negligible past it. */
  if(dist > 0.62){ fragColor = vec4(0.0, 0.0, 0.0, 1.0); return; }
  vec3 c = texture(uScene, vUv).rgb;
  float lum = dot(c, vec3(0.2126, 0.7152, 0.0722));
  float bright = smoothstep(0.42, 0.72, lum);
  /* Warm firelit pixels weigh full; cold blue snow only 0.45. */
  float warm = mix(0.45, 1.0, smoothstep(0.95, 1.18, c.r / max(c.b, 1e-3)));
  float gate = 1.0 - smoothstep(0.16, 0.62, dist);
  float core = exp(-dist * dist * 85.0) * 0.85;
  float occ = clamp(bright * warm * gate + core, 0.0, 1.0);
  fragColor = vec4(vec3(occ), 1.0);
}
)GLSL";

/* v18 cheap god rays — pass 2 (half-res 14-tap radial blur). March from each
   pixel toward uLightPos over 0.75 of the remaining distance with decay
   0.94^i, normalised by accumulated weight (so a shaft is the visible-light
   fraction along the ray to the source; occluders zero the samples behind
   them). Height-normalised coordinates keep the step isotropic on any
   aspect. Fully deterministic: no time jitter or frame-counter noise. */
const std::string kGodRayBlurFS = std::string(R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uOcc;
uniform vec2 uLightPos;
uniform float uAspect;
in vec2 vUv;
out vec4 fragColor;
void main(){
  vec2 p = vec2(vUv.x * uAspect, vUv.y);
  vec2 L = vec2(uLightPos.x * uAspect, uLightPos.y);
)GLSL")
#ifdef __ANDROID__
  /* Mobile tier: 7 radial taps (half the 14 desktop taps) over the same
     0.75 ray length, decay 0.94^2 per step for a comparable falloff. */
  + R"GLSL(
  vec2 delta = (L - p) * (0.75 / 7.0);
  vec2 s = p;
  float decay = 1.0, sum = 0.0, wsum = 0.0;
  for(int i = 0; i < 7; ++i){
    s += delta;
    if(s.x < 0.0 || s.x > uAspect || s.y < 0.0 || s.y > 1.0) break;
    sum += texture(uOcc, vec2(s.x / uAspect, s.y)).r * decay;
    wsum += decay;
    decay *= 0.8836;
  }
)GLSL"
#else
  + R"GLSL(  vec2 delta = (L - p) * (0.75 / 14.0);
  vec2 s = p;
  float decay = 1.0, sum = 0.0, wsum = 0.0;
  for(int i = 0; i < 14; ++i){
    s += delta;
    if(s.x < 0.0 || s.x > uAspect || s.y < 0.0 || s.y > 1.0) break;
    sum += texture(uOcc, vec2(s.x / uAspect, s.y)).r * decay;
    wsum += decay;
    decay *= 0.94;
  }
)GLSL"
#endif
  + R"GLSL(  float shaft = sum / max(wsum, 1e-4);
  fragColor = vec4(vec3(shaft), 1.0);
}
)GLSL";

/* Rolled billboard: the local quad offset (aPos.xy * uSize) is rotated by
   uRoll in the camera plane before the camera basis is applied. Positive
   roll rotates +X toward +Y (counterclockwise in the camera-right /
   camera-up plane); for an elongated quad with sizeX >> sizeY the long
   axis follows this rotation. uRoll=0 is the legacy unrolled sprite. */
const char* kSpriteVS = R"GLSL(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=2) in vec2 aUv;
uniform mat4 uViewProj;
uniform vec3 uCamRight;
uniform vec3 uCamUp;
uniform vec3 uCamPos;
uniform vec3 uCenter;
uniform vec2 uSize;
uniform float uRoll;
uniform float uFogDensity;
out vec2 vUv;
out float vFogFade;
void main(){
  vec2 p = vec2(aPos.x * uSize.x, aPos.y * uSize.y);
  float c = cos(uRoll); float s = sin(uRoll);
  vec2 rp = vec2(c * p.x - s * p.y, s * p.x + c * p.y);
  vec3 world = uCenter + uCamRight * rp.x + uCamUp * rp.y;
  float dist = length(uCenter - uCamPos);
  float d2 = uFogDensity*uFogDensity*dist*dist;
  vFogFade = clamp(exp(-d2), 0.0, 1.0);
  vUv = aUv;
  gl_Position = uViewProj * vec4(world, 1.0);
}
)GLSL";

/* Pos-only depth pass. The VS writes clip-space position via
   uShadowVP*uModel; the FS is empty so fragment depth is implicit
   gl_FragCoord.z from the interpolated clip position (no gl_FragDepth
   needed). Winding: pipeline is right-handed with glFrontFace(GL_CCW)
   (see init()), so the depth pass keeps that same CCW convention;
   drawDepth also disables culling so winding can never invert the
   shadow mask. */
const char* kDepthVS = R"GLSL(#version 300 es
layout(location=0) in vec3 aPos;
uniform mat4 uModel;
uniform mat4 uShadowVP;
void main(){
  gl_Position = uShadowVP * uModel * vec4(aPos, 1.0);
}
)GLSL";

const char* kDepthFS = R"GLSL(#version 300 es
precision highp float;
void main(){}
)GLSL";

const std::string kSpriteFS = std::string(R"GLSL(#version 300 es
precision highp float;
uniform sampler2D uTex;
uniform vec3 uTint;
uniform float uOpacity;
uniform float uExposure;
in vec2 vUv;
in float vFogFade;
out vec4 fragColor;
)GLSL") + kTonemapChunk + R"GLSL(
void main(){
  vec4 t = texture(uTex, vUv);
  vec3 colDisp = tonemapOutput(t.rgb*uTint, uExposure);
  /* Additive sprites (GL_SRC_ALPHA, GL_ONE): fog fades once via alpha,
     which multiplies colDisp in the blend equation. Applying vFogFade
     to colDisp too double-faded (vFogFade^2), making blizzard streaks
     and flames far too dim. */
  float a = t.a * uOpacity * vFogFade;
  fragColor = vec4(colDisp, a);
}
)GLSL";

/* --------------------------- compile helpers ---------------------------- */

GLuint compileShader(GLenum type, const std::string& src, std::string& log,
                     const char* tag){
  GLuint sh = glCreateShader(type);
  if(!sh){ log += tag; log += ": glCreateShader failed\n"; return 0; }
  const char* srcPtr = src.c_str();
  glShaderSource(sh, 1, &srcPtr, nullptr);
  glCompileShader(sh);
  GLint ok = 0;
  glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
  if(!ok){
    GLint len = 0;
    glGetShaderiv(sh, GL_INFO_LOG_LENGTH, &len);
    log += tag; log += " compile failed:\n";
    if(len > 1){
      std::string info((size_t)len, '\0');
      glGetShaderInfoLog(sh, len, nullptr, info.data());
      log += info;
    }
    glDeleteShader(sh);
    return 0;
  }
  return sh;
}

GLuint compileProgram(const std::string& vsSrc, const std::string& fsSrc,
                      std::string& log, const char* tag){
  GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc, log, tag);
  if(!vs) return 0;
  GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc, log, tag);
  if(!fs){ glDeleteShader(vs); return 0; }
  GLuint prog = glCreateProgram();
  if(!prog){
    log += tag; log += ": glCreateProgram failed\n";
    glDeleteShader(vs); glDeleteShader(fs);
    return 0;
  }
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glLinkProgram(prog);
  glDeleteShader(vs);
  glDeleteShader(fs);
  GLint ok = 0;
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if(!ok){
    GLint len = 0;
    glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
    log += tag; log += " link failed:\n";
    if(len > 1){
      std::string info((size_t)len, '\0');
      glGetProgramInfoLog(prog, len, nullptr, info.data());
      log += info;
    }
    glDeleteProgram(prog);
    return 0;
  }
  return prog;
}

GLint uloc(GLuint prog, const char* name){ return glGetUniformLocation(prog, name); }

/* Cached uniform locations. Single Renderer instance assumed (one World);
   re-init() re-queries everything. */
struct SolidLocs {
  GLint viewProj=-1, model=-1, normalMat=-1;
  GLint tint=-1, roughness=-1, metallic=-1, normalScale=-1;
  GLint hasNormal=-1, hasRough=-1, opacity=-1, snowSparkle=-1, camPos=-1;
  GLint moonDir=-1, moonColor=-1, moonIntensity=-1;
  GLint skyAmbient=-1, groundAmbient=-1, ambientIntensity=-1;
  GLint fogColor=-1, fogDensity=-1, exposure=-1;
  GLint pointCount=-1, pointPos=-1, pointColor=-1, pointIntensity=-1, pointRange=-1;
  GLint spotCount=-1, spotPos=-1, spotDir=-1, spotColor=-1, spotParam=-1;
  GLint shadowVP=-1, shadowEnabled=-1, shadowTexel=-1;
  GLint fireShadowVP=-1, fireShadowEnabled=-1, fireShadowTexel=-1;
  GLint parallaxScale=-1;
  GLint snowMask=-1, maskOrigin=-1, maskCoverage=-1, maskOn=-1, useSnowMask=-1, iceSheen=-1;
  GLint softEdge=-1, coldMix=-1, softFeather=-1, softPlanar=-1, time=-1;
  GLint skinShade=-1, coatDark=-1, bannerUv=-1;
};
struct DepthLocs {
  GLint shadowVP=-1, model=-1;
};
struct FlatLocs {
  GLint viewProj=-1, model=-1, color=-1, camPos=-1;
  GLint fogColor=-1, fogDensity=-1, exposure=-1;
};
struct SpriteLocs {
  GLint viewProj=-1, camRight=-1, camUp=-1, camPos=-1;
  GLint center=-1, size=-1, roll=-1, tint=-1, opacity=-1, fogDensity=-1, exposure=-1;
};
struct PostLocs {
  GLint scene=-1, res=-1, time=-1, vignette=-1, grain=-1, bloom=-1, stipple=-1, aurora=-1;
  GLint godRayTex=-1, godRayTint=-1, godRay=-1;
};
struct GodRayLocs {
  GLint scene=-1, occ=-1, lightPos=-1, aspect=-1;
};
/* w14-wire frame/sampler locations shared by desktop and mobile solid shaders. */
struct W14Locs {
  GLint fogCamPos=-1, fogHeightFalloff=-1, fogHeight=-1, fogStart=-1;
  GLint fogMaxOpacity=-1, fogStrength=-1, fogDensCam=-1, fogMoonDir=-1, fogMoonColor=-1;
  GLint fogFirePos=-1, fogFireColor=-1;
  GLint ao=-1, aoInvSize=-1, aoStrength=-1;
  GLint iblEnv=-1, iblIntensity=-1, iblYaw=-1;
};
W14Locs gW14Locs;

#ifdef __ANDROID__
extern "C" int __system_property_get(const char* name, char* value);
/* w14-wire: Android runtime knobs (read once at init; setprop + restart app).
   Defaults target <=16.6 ms @576x324 on Adreno 610. */
float w14Prop(const char* name, float def, float lo, float hi){
  char buf[32] = {};
  if(__system_property_get(name, buf) > 0){
    char* end = nullptr;
    float v = std::strtof(buf, &end);
    if(end && end != buf && *end == '\0' && v >= lo && v <= hi) return v;
  }
  return def;
}
#else
/* Desktop lookdev knobs (env overrides for A/B tests; defaults are locked). */
float w14Env(const char* name, float def){
  const char* s = std::getenv(name);
  if(!s) return def;
  char* end = nullptr;
  float v = std::strtof(s, &end);
  return (end && end != s && *end == '\0') ? v : def;
}
#endif

SolidLocs gSolidLocs;
FlatLocs gFlatLocs;
SpriteLocs gSpriteLocs;
DepthLocs gDepthLocs;
PostLocs gPostLocs;
GodRayLocs gGodOccLocs, gGodBlurLocs;

/* 1x1 fallbacks (bound when Material has no map of that kind). */
GLuint gWhiteTex = 0;      /* (255,255,255,255) linear */
GLuint gFlatNormalTex = 0; /* (128,128,255,255) linear tangent-space flat */
GLuint gBlackTex = 0;      /* (0,0,0,255) linear: snow-mask fallback —
                              black, NOT white: R=1 would depress the whole
                              surface if ever sampled ungated */

#ifdef __ANDROID__
/* w15-perf: per-frame texture-unit cache for drawSolid's 7-unit layout.
   Most consecutive draws share 5-6 of the 7 textures, so skipping redundant
   glActiveTexture/glBindTexture calls removes ~700 driver state changes/frame. */
unsigned gTexUnitBound[8] = {};
inline void resetTexCache(){
  for(int i=0;i<8;i++) gTexUnitBound[i] = 0;
}
inline void bindTexCached(int u, unsigned tex){
  if(gTexUnitBound[u] != tex){
    glActiveTexture(GL_TEXTURE0 + u);
    glBindTexture(GL_TEXTURE_2D, tex);
    gTexUnitBound[u] = tex;
  }
}
#endif

GLuint makeSolidTex(uint8_t r, uint8_t g, uint8_t b, uint8_t a){
  GLuint tex = 0;
  glGenTextures(1, &tex);
  if(!tex) return 0;
  const uint8_t px[4] = {r, g, b, a};
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glBindTexture(GL_TEXTURE_2D, 0);
  return tex;
}

void destroyFallbackTextures(){
  if(gWhiteTex){ glDeleteTextures(1, &gWhiteTex); gWhiteTex = 0; }
  if(gFlatNormalTex){ glDeleteTextures(1, &gFlatNormalTex); gFlatNormalTex = 0; }
  if(gBlackTex){ glDeleteTextures(1, &gBlackTex); gBlackTex = 0; }
}

void ensureFallbackTextures(){
  if(!gWhiteTex) gWhiteTex = makeSolidTex(255, 255, 255, 255);
  if(!gFlatNormalTex) gFlatNormalTex = makeSolidTex(128, 128, 255, 255);
  if(!gBlackTex) gBlackTex = makeSolidTex(0, 0, 0, 255);
}

/* ------------------------------ math helpers ---------------------------- */

/* Column-major 4x4 inverse via cofactors. Returns false if singular. */
bool invertMat4(const float m[16], float inv[16]){
  float a[4][4];
  for(int r=0;r<4;r++) for(int c=0;c<4;c++) a[r][c] = m[c*4+r];
  auto det3 = [](const float x[3][3]){
    return x[0][0]*(x[1][1]*x[2][2]-x[1][2]*x[2][1])
         - x[0][1]*(x[1][0]*x[2][2]-x[1][2]*x[2][0])
         + x[0][2]*(x[1][0]*x[2][1]-x[1][1]*x[2][0]);
  };
  float cof[4][4];
  for(int r=0;r<4;r++) for(int c=0;c<4;c++){
    float minor[3][3];
    int ii = 0;
    for(int i=0;i<4;i++){
      if(i == r) continue;
      int jj = 0;
      for(int j=0;j<4;j++){
        if(j == c) continue;
        minor[ii][jj++] = a[i][j];
      }
      ii++;
    }
    float d = det3(minor);
    cof[r][c] = ((r+c)&1) ? -d : d;
  }
  float det = a[0][0]*cof[0][0] + a[0][1]*cof[0][1]
            + a[0][2]*cof[0][2] + a[0][3]*cof[0][3];
  if(std::fabs(det) < 1e-12f) return false;
  float s = 1.0f/det;
  for(int r=0;r<4;r++) for(int c=0;c<4;c++) inv[c*4+r] = cof[c][r]*s;
  return true;
}

/* Inverse-transpose of model's upper 3x3 (= cofactor matrix / det),
   written column-major for glUniformMatrix3fv. Identity if degenerate. */
void normalMatrixFromModel(const Mat4& model, float out9[9]){
  const float a00=model.m[0], a01=model.m[4], a02=model.m[8];
  const float a10=model.m[1], a11=model.m[5], a12=model.m[9];
  const float a20=model.m[2], a21=model.m[6], a22=model.m[10];
  float c00 =  (a11*a22 - a12*a21);
  float c01 = -(a10*a22 - a12*a20);
  float c02 =  (a10*a21 - a11*a20);
  float c10 = -(a01*a22 - a02*a21);
  float c11 =  (a00*a22 - a02*a20);
  float c12 = -(a00*a21 - a01*a20);
  float c20 =  (a01*a12 - a02*a11);
  float c21 = -(a00*a12 - a02*a10);
  float c22 =  (a00*a11 - a01*a10);
  float det = a00*c00 + a01*c01 + a02*c02;
  if(std::fabs(det) < 1e-12f){
    for(int i=0;i<9;i++) out9[i] = 0.f;
    out9[0] = out9[4] = out9[8] = 1.f;
    return;
  }
  float s = 1.0f/det;
  /* element (row,col) at out9[col*3+row] */
  out9[0]=c00*s; out9[1]=c10*s; out9[2]=c20*s;
  out9[3]=c01*s; out9[4]=c11*s; out9[5]=c21*s;
  out9[6]=c02*s; out9[7]=c12*s; out9[8]=c22*s;
}

bool isPow2(int v){ return v > 0 && (v & (v-1)) == 0; }

/* Gribb-Hartmann frustum extraction from a column-major VP (clip = VP*p).
   Math rows of VP are r_j = {m[j], m[4+j], m[8+j], m[12+j]} (storage is
   column-major); the 6 clip planes are r3 +/- r_j, normalized by xyz
   length, stored as (nx,ny,nz,d) with inside = dot(n,p)+d >= 0. Order:
   left,right,bottom,top,near,far. VP is right-handed GL clip space
   (lookAt det=+1), so the standard row combinations already face
   inward — no sign correction. */
bool extractFrustumPlanes(const Mat4& vp, float out24[24]){
  const float* m = vp.m;
  float r[4][4];
  for(int j=0;j<4;j++){
    r[j][0]=m[j]; r[j][1]=m[4+j]; r[j][2]=m[8+j]; r[j][3]=m[12+j];
  }
  float planes[6][4];
  for(int k=0;k<4;k++){
    planes[0][k] = r[3][k] + r[0][k];
    planes[1][k] = r[3][k] - r[0][k];
    planes[2][k] = r[3][k] + r[1][k];
    planes[3][k] = r[3][k] - r[1][k];
    planes[4][k] = r[3][k] + r[2][k];
    planes[5][k] = r[3][k] - r[2][k];
  }
  for(int p=0;p<6;p++){
    float nx=planes[p][0], ny=planes[p][1], nz=planes[p][2], d=planes[p][3];
    float l = std::sqrt(nx*nx+ny*ny+nz*nz);
    if(l < 1e-12f) return false;
    out24[p*4+0]=nx/l; out24[p*4+1]=ny/l; out24[p*4+2]=nz/l; out24[p*4+3]=d/l;
  }
  return true;
}

/* Depth-texture + FBO for the shadow map. Try 2048 first, fall back to
   1024 when the FBO is incomplete (small GPUs / strict llvmpipe limits).
   Texture is sampled with texture() (no compare mode) in the solid FS. */
bool makeShadowTarget(unsigned& texOut, unsigned& fboOut, int size){
  texOut = 0; fboOut = 0;
  GLuint tex = 0, fbo = 0;
  glGenTextures(1, &tex);
  if(!tex) return false;
  glBindTexture(GL_TEXTURE_2D, tex);
#ifdef __ANDROID__
  /* Adreno 610: 16-bit depth + hardware compare (sampler2DShadow, 1 tap).
     Half the depth bandwidth of DEPTH_COMPONENT24 and no ALU depth compare. */
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT16, size, size, 0,
               GL_DEPTH_COMPONENT, GL_UNSIGNED_SHORT, nullptr);
#else
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, size, size, 0,
               GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
#endif
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glGenFramebuffers(1, &fbo);
  if(!fbo){ glDeleteTextures(1, &tex); glBindTexture(GL_TEXTURE_2D, 0); return false; }
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tex, 0);
  { const GLenum none = GL_NONE; glDrawBuffers(1, &none); }
  bool ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  if(!ok){ glDeleteTextures(1, &tex); glDeleteFramebuffers(1, &fbo); return false; }
#ifdef __ANDROID__
  /* Enable hardware compare only after the FBO is proven complete. */
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
#endif
  texOut = tex; fboOut = fbo;
  return true;
}

void destroyShadowTarget(unsigned& tex, unsigned& fbo){
  if(tex){ glDeleteTextures(1, &tex); tex = 0; }
  if(fbo){ glDeleteFramebuffers(1, &fbo); fbo = 0; }
}

/* Half-resolution RGBA8 render target for the v18 god-ray ping-pong.
   LINEAR filtering lets the post pass upsample the shafts with one tap.
   Caller disables god rays gracefully if the FBO is incomplete. */
bool makeColorTarget(unsigned& texOut, unsigned& fboOut, int w, int h){
  texOut = 0; fboOut = 0;
  /* Preserve the caller's FBO + active-unit texture bindings: this helper
     can be called lazily from inside drawPost while the caller's FBO is
     bound as both READ and DRAW. */
  GLint savedFBO = 0, savedTex = 0;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFBO);
  glGetIntegerv(GL_TEXTURE_BINDING_2D, &savedTex);
  GLuint tex = 0, fbo = 0;
  glGenTextures(1, &tex);
  if(!tex) return false;
  glBindTexture(GL_TEXTURE_2D, tex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA,
               GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glGenFramebuffers(1, &fbo);
  if(!fbo){
    glDeleteTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, (GLuint)savedTex);
    return false;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
  bool ok = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)savedFBO);
  glBindTexture(GL_TEXTURE_2D, (GLuint)savedTex);
  if(!ok){ glDeleteTextures(1, &tex); glDeleteFramebuffers(1, &fbo); return false; }
  texOut = tex; fboOut = fbo;
  return true;
}

/* Shared depth-only pass setup (moon and fire shadow targets). Suspends
   caller's FBO + viewport, clears depth, and binds progDepth with the
   pass's VP. Culling disabled so winding can never invert the shadow mask. */
void setupDepthTarget(unsigned fbo, int size, const Mat4& vp, unsigned progDepth,
                      const DepthLocs& locs, int savedViewport[4], int& savedFramebuffer){
  glGetIntegerv(GL_VIEWPORT, savedViewport);
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFramebuffer);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glViewport(0, 0, size, size);
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glClearDepthf(1.0f);
  glClear(GL_DEPTH_BUFFER_BIT);
  glUseProgram(progDepth);
  if(locs.shadowVP >= 0) glUniformMatrix4fv(locs.shadowVP, 1, GL_FALSE, vp.m);
}

void restoreDepthTarget(const int savedViewport[4], int savedFramebuffer){
  glUseProgram(0);
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)savedFramebuffer);
  glViewport(savedViewport[0], savedViewport[1], savedViewport[2], savedViewport[3]);
  glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);
  glDisable(GL_BLEND);
}

float srgbEncodef(float c){
  c = clampf(c, 0.f, 1.f);
  if(c <= 0.0031308f) return c*12.92f;
  return 1.055f*std::pow(c, 0.41666666f) - 0.055f;
}

#ifdef __ANDROID__
/* Production path is fully async: zero glFinish(), zero chrono probes.
   Opt in to the legacy synchronised stage timings with
   `setprop debug.afterash.profile 1`. */
bool debugProfileEnabled(){
  static const bool enabled = []{
    char buf[16] = {};
    return __system_property_get("debug.afterash.profile", buf) > 0 && buf[0] == '1';
  }();
  return enabled;
}
/* Uniform locations for the compact Android solid program (only the uniforms
   that program declares; unused desktop gates are compiled out). */
struct MobileSolidLocs {
  GLint viewProj=-1, model=-1, normalMat=-1;
  GLint tint=-1, roughness=-1, metallic=-1, opacity=-1;
  GLint hasNormal=-1, hasRough=-1, hasHeight=-1, parallaxScale=-1, normalScale=-1;
  GLint snowSparkle=-1, useSnowMask=-1, maskOrigin=-1, maskCoverage=-1;
  GLint iceSheen=-1, softEdge=-1, coldMix=-1, softFeather=-1, softPlanar=-1;
  GLint skinShade=-1, coatDark=-1;
  GLint camPos=-1, moonDir=-1, moonColor=-1, moonIntensity=-1;
  GLint skyAmbient=-1, groundAmbient=-1, ambientIntensity=-1;
  GLint fogColor=-1, fogDensity=-1, exposure=-1;
  GLint shadowVP=-1, shadowEnabled=-1, fireShadowVP=-1, fireShadowEnabled=-1;
  GLint firePos=-1, fireColor=-1, fireIntensity=-1, fireRange=-1;
  GLint spotPos=-1, spotDir=-1, spotColor=-1, spotParam=-1;
  GLint bannerUv=-1;
};
MobileSolidLocs gMobileSolidLocs;

/* Diagnostic stage timings: glFinish() stalls the pipeline, so accumulate
   per-frame costs and emit one averaged line every ~30 frames from drawPost. */
struct Timing {
  using Clock = std::chrono::steady_clock;
  static double ms(Clock::time_point a, Clock::time_point b){
    return std::chrono::duration<double, std::milli>(b - a).count();
  }
  int frames = 0;
  double moonShadowMs = 0.0, solidSubmitMs = 0.0, sceneMs = 0.0;
  double godRaysMs = 0.0, postMs = 0.0;
  double solidDrawMs = 0.0, spriteDrawMs = 0.0, frameSolidMs = 0.0;
  bool solidTimed = false;
  Clock::time_point sceneStart, shadowStart, solidStart, godStart, postStart;
};
Timing gTiming;
#endif

} // namespace

/* ------------------------------ textures -------------------------------- */

unsigned uploadTexture(const Image& img, bool srgb){
  if(img.empty()) return 0;
  if(img.w <= 0 || img.h <= 0) return 0;
  GLuint tex = 0;
  glGenTextures(1, &tex);
  if(!tex) return 0;
  glBindTexture(GL_TEXTURE_2D, tex);
  /* Image rows are top-first; GL UV (0,0) is bottom-left, and the Three.js
     original used flipY textures — flip rows so image-up == V-up. */
  std::vector<uint8_t> flipped;
  const uint8_t* data = img.rgba.data();
  if(img.h > 1){
    flipped.resize(img.rgba.size());
    size_t rowBytes = (size_t)img.w*4;
    for(int y=0;y<img.h;y++){
      std::memcpy(&flipped[(size_t)y*rowBytes],
                  &img.rgba[(size_t)(img.h-1-y)*rowBytes], rowBytes);
    }
    data = flipped.data();
  }
  GLint internal = srgb ? (GLint)GL_SRGB8_ALPHA8 : (GLint)GL_RGBA8;
  glTexImage2D(GL_TEXTURE_2D, 0, internal, img.w, img.h, 0,
               GL_RGBA, GL_UNSIGNED_BYTE, data);
  flipped.clear();
  flipped.shrink_to_fit();
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  if(isPow2(img.w) && isPow2(img.h)){
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glGenerateMipmap(GL_TEXTURE_2D);
#ifndef GL_EXT_texture_filter_anisotropic
#define GL_EXT_texture_filter_anisotropic 1
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif
    /* Cheap oblique-view sharpness for flagstone/masonry; opt-in via extension. */
    static float maxAniso = -1.f;
    if(maxAniso < 0.f){
      maxAniso = 1.f;
      GLint exts = 0;
      glGetIntegerv(GL_NUM_EXTENSIONS, &exts);
      for(GLint i = 0; i < exts; ++i){
        const GLubyte* e = glGetStringi(GL_EXTENSIONS, (GLuint)i);
        if(e && std::strcmp((const char*)e, "GL_EXT_texture_filter_anisotropic") == 0){
          glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
          break;
        }
      }
    }
    if(maxAniso > 1.f){
#ifdef __ANDROID__
      /* w15-perf: 1x aniso on Adreno 610 — oblique ground/stone planes
         dominate the courtyard and 4x aniso multiplied their texel fetches. */
      const float want = 1.f;
#else
      const float want = 16.f;
#endif
      glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT,
                      std::min(want, maxAniso));
    }
  }else{
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
  return (unsigned)tex;
}

void releaseTexture(unsigned& texId){
  if(texId){
    GLuint t = (GLuint)texId;
    glDeleteTextures(1, &t);
    texId = 0;
  }
}

bool replaceTexture(unsigned& texId, const Image& img, bool srgb){
  unsigned fresh = uploadTexture(img, srgb);
  if(!fresh) return false; /* old id kept: caller can retry next frame */
  releaseTexture(texId);
  texId = fresh;
  return true;
}

/* -------------------------------- meshes -------------------------------- */

void GpuMesh::release(){
  if(vao) glDeleteVertexArrays(1, &vao);
  if(vbo) glDeleteBuffers(1, &vbo);
  if(nbo) glDeleteBuffers(1, &nbo);
  if(uvo) glDeleteBuffers(1, &uvo);
  if(ibo) glDeleteBuffers(1, &ibo);
  vao = vbo = nbo = uvo = ibo = 0;
  indexCount = 0;
  boundCenter = Vec3{0,0,0};
  boundRadius = 0.f;
}

GpuMesh uploadMesh(const Mesh& m){
  GpuMesh gm;
  if(m.empty() || m.pos.empty() || m.idx.empty()) return gm;
  GLuint vao = 0, vbo = 0, nbo = 0, uvo = 0, ibo = 0;
  glGenVertexArrays(1, &vao);
  if(!vao) return gm;
  glBindVertexArray(vao);

  glGenBuffers(1, &vbo);
  glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.pos.size()*3*sizeof(float)),
               m.pos.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
  glEnableVertexAttribArray(0);

  if(!m.nrm.empty()){
    glGenBuffers(1, &nbo);
    glBindBuffer(GL_ARRAY_BUFFER, nbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.nrm.size()*3*sizeof(float)),
                 m.nrm.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(1);
  }

  if(!m.uv.empty()){
    glGenBuffers(1, &uvo);
    glBindBuffer(GL_ARRAY_BUFFER, uvo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.uv.size()*2*sizeof(float)),
                 m.uv.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glEnableVertexAttribArray(2);
  }

  glGenBuffers(1, &ibo);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m.idx.size()*sizeof(uint32_t)),
               m.idx.data(), GL_STATIC_DRAW);

  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindVertexArray(0);

  gm.vao = vao; gm.vbo = vbo; gm.nbo = nbo; gm.uvo = uvo; gm.ibo = ibo;
  gm.indexCount = (uint32_t)m.idx.size();
  /* Local bounding sphere: bbox center, radius = max dist to bbox corners.
     Big single planes (ground) get a huge radius and always pass the
     frustum test — intended. */
  Vec3 mn = m.pos[0], mx = m.pos[0];
  for(const Vec3& p : m.pos){
    mn.x = std::min(mn.x, p.x); mn.y = std::min(mn.y, p.y); mn.z = std::min(mn.z, p.z);
    mx.x = std::max(mx.x, p.x); mx.y = std::max(mx.y, p.y); mx.z = std::max(mx.z, p.z);
  }
  gm.boundCenter = (mn + mx) * 0.5f;
  float r2 = 0.f;
  for(int cx=0;cx<2;cx++) for(int cy=0;cy<2;cy++) for(int cz=0;cz<2;cz++){
    Vec3 c{cx?mx.x:mn.x, cy?mx.y:mn.y, cz?mx.z:mn.z};
    float d2 = (c.x-gm.boundCenter.x)*(c.x-gm.boundCenter.x)
             + (c.y-gm.boundCenter.y)*(c.y-gm.boundCenter.y)
             + (c.z-gm.boundCenter.z)*(c.z-gm.boundCenter.z);
    if(d2 > r2) r2 = d2;
  }
  gm.boundRadius = std::sqrt(r2);
  return gm;
}

void drawMesh(const GpuMesh& gm){
  if(!gm.valid() || gm.indexCount == 0) return;
  glBindVertexArray(gm.vao);
  glDrawElements(GL_TRIANGLES, (GLsizei)gm.indexCount, GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);
}

/* ------------------------------- renderer ------------------------------- */

bool Renderer::init(std::string* err){
  shutdown();
  std::string log;
#ifdef __ANDROID__
  progSolid  = compileProgram(kSolidVSMobile, kSolidFSMobile, log, "progSolid");
  if(progSolid) progFlat  = compileProgram(kFlatVS, kFlatFSMobile, log, "progFlat");
  if(progSolid && progFlat)
    progSprite = compileProgram(kSpriteVS, kSpriteFSMobile, log, "progSprite");
#else
  progSolid  = compileProgram(kSolidVS, kSolidFS, log, "progSolid");
  if(progSolid) progFlat  = compileProgram(kFlatVS, kFlatFS, log, "progFlat");
  if(progSolid && progFlat)
    progSprite = compileProgram(kSpriteVS, kSpriteFS, log, "progSprite");
#endif
  /* Depth pass is optional: a missing depth program disables shadows
     but must not fail the whole renderer. */
  if(progSolid && progFlat && progSprite)
    progDepth = compileProgram(kDepthVS, kDepthFS, log, "progDepth");
  /* Post pass is likewise optional: drawPost() no-ops without it. */
  if(progSolid && progFlat && progSprite){
#ifdef __ANDROID__
    progPost = compileProgram(kPostVS, kPostFSMobile, log, "progPost");
#else
    progPost = compileProgram(kPostVS, kPostFS, log, "progPost");
#endif
  }
  /* v18 cheap god rays: two tiny optional programs sharing kPostVS.
     Failure simply disables shafts; never fatal to init(). */
  godRaysDisabled = false;
  if(progPost){
    progGodOcc  = compileProgram(kPostVS, kGodRayOccFS,  log, "progGodOcc");
    progGodBlur = compileProgram(kPostVS, kGodRayBlurFS, log, "progGodBlur");
  }
  if(!progSolid || !progFlat || !progSprite){
    if(err) *err = log;
    shutdown();
    return false;
  }
  /* Sensible pipeline defaults (draw*() override/restore per-draw state). */
  glEnable(GL_DEPTH_TEST);
  glDepthFunc(GL_LESS);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  /* Right-handed pipeline (lookAt det=+1, authored geometry CCW):
     CCW triangles are front faces. */
  glFrontFace(GL_CCW);
  glDisable(GL_BLEND);

  ensureFallbackTextures();

  /* w14-wire: procedural IBL, half-res GTAO, bloom+FXAA. Optional: any init
     failure disables just that feature (stock lighting/post remain intact). */
  ibl.setEnvUnit(7);
  std::string w14err;
  if(!ibl.init(&w14err)) ibl.shutdown();
  gtaoInit = gtao.init(&w14err); /* aoTex_ is allocated on first render() */
  if(!gtaoInit) gtao.shutdown();
  fx.setInputIsDisplay(true); /* kSolidFS/Mobile output ACES+sRGB display values */
#ifdef __ANDROID__
  fx.setHdrEnabled(false);    /* RGBA8 bloom targets save tiler bandwidth */
  gtao.setStrength(1.f); /* total AO attenuation controlled by aoStrength */
  /* w15-perf Android defaults: GTAO off (crevice AO already in the PBR
     shader), full PostFx chain off (kPostFSMobile keeps a 3-tap bloom +
     vignette + grain), compact fog + 1-fetch IBL stay on. Every knob can
     still be enabled live via setprop + app restart. */
  aoStrength    = w14Prop("debug.afterash.ao", 0.50f, 0.f, 1.f);
  ibl.setIntensity(w14Prop("debug.afterash.ib", 0.25f, 0.f, 2.f));
  bloomStrength = w14Prop("debug.afterash.bloom", 0.f, 0.f, 1.f);
  fxaaStrength  = w14Prop("debug.afterash.fxaa", 0.f, 0.f, 1.f);
  fogStrength   = w14Prop("debug.afterash.fog", 1.0f, 0.f, 2.f);
  fogDensityScale = w14Prop("debug.afterash.fog_dens", 0.55f, 0.f, 3.f);
  fogFalloff    = w14Prop("debug.afterash.fog_falloff", 0.04f, 0.f, 1.f);
  godRaysScale  = w14Prop("debug.afterash.godrays", 0.f, 0.f, 1.f);
#else
  gtao.setStrength(1.f);
  aoStrength    = w14Env("AA_AO", 0.85f);
  ibl.setIntensity(w14Env("AA_IBL", 0.25f));
  bloomStrength = w14Env("AA_BLOOM", 0.20f);
  fxaaStrength  = w14Env("AA_FXAA", 0.80f);
  fogStrength   = w14Env("AA_FOG", 1.0f);
  fogDensityScale = w14Env("AA_FOGDENS", 0.55f);
  fogFalloff    = w14Env("AA_FOGFALLOFF", 0.04f);
#endif
  if(!fx.init(&w14err)) fx.shutdown();

  /* Cache uniform locations. */
#ifdef __ANDROID__
  {
    MobileSolidLocs& M = gMobileSolidLocs;
    M.viewProj = uloc(progSolid, "uViewProj");
    M.model = uloc(progSolid, "uModel");
    M.normalMat = uloc(progSolid, "uNormalMat");
    M.tint = uloc(progSolid, "uTint");
    M.roughness = uloc(progSolid, "uRoughness");
    M.metallic = uloc(progSolid, "uMetallic");
    M.opacity = uloc(progSolid, "uOpacity");
    M.hasNormal = uloc(progSolid, "uHasNormal");
    M.hasRough = uloc(progSolid, "uHasRough");
    M.hasHeight = uloc(progSolid, "uHasHeight");
    M.parallaxScale = uloc(progSolid, "uParallaxScale");
    M.normalScale = uloc(progSolid, "uNormalScale");
    M.snowSparkle = uloc(progSolid, "uSnowSparkle");
    M.useSnowMask = uloc(progSolid, "uUseSnowMask");
    M.maskOrigin = uloc(progSolid, "uMaskOrigin");
    M.maskCoverage = uloc(progSolid, "uMaskCoverage");
    M.iceSheen = uloc(progSolid, "uIceSheen");
    M.softEdge = uloc(progSolid, "uSoftEdge");
    M.coldMix = uloc(progSolid, "uColdMix");
    M.softFeather = uloc(progSolid, "uSoftFeather");
    M.softPlanar = uloc(progSolid, "uSoftPlanar");
    M.skinShade = uloc(progSolid, "uSkinShade");
    M.coatDark = uloc(progSolid, "uCoatDark");
    M.camPos = uloc(progSolid, "uCamPos");
    M.moonDir = uloc(progSolid, "uMoonDir");
    M.moonColor = uloc(progSolid, "uMoonColor");
    M.moonIntensity = uloc(progSolid, "uMoonIntensity");
    M.skyAmbient = uloc(progSolid, "uSkyAmbient");
    M.groundAmbient = uloc(progSolid, "uGroundAmbient");
    M.ambientIntensity = uloc(progSolid, "uAmbientIntensity");
    M.fogColor = uloc(progSolid, "uFogColor");
    M.fogDensity = uloc(progSolid, "uFogDensity");
    M.exposure = uloc(progSolid, "uExposure");
    M.shadowVP = uloc(progSolid, "uShadowVP");
    M.shadowEnabled = uloc(progSolid, "uShadowEnabled");
    M.fireShadowVP = uloc(progSolid, "uFireShadowVP");
    M.fireShadowEnabled = uloc(progSolid, "uFireShadowEnabled");
    M.firePos = uloc(progSolid, "uFirePos");
    M.fireColor = uloc(progSolid, "uFireColor");
    M.fireIntensity = uloc(progSolid, "uFireIntensity");
    M.fireRange = uloc(progSolid, "uFireRange");
    M.spotPos = uloc(progSolid, "uSpotPos");
    M.spotDir = uloc(progSolid, "uSpotDir");
    M.spotColor = uloc(progSolid, "uSpotColor");
    M.spotParam = uloc(progSolid, "uSpotParam");
    M.bannerUv = uloc(progSolid, "uBannerUv");
  }
#else
  SolidLocs& S = gSolidLocs;
  S.viewProj = uloc(progSolid, "uViewProj");
  S.model = uloc(progSolid, "uModel");
  S.normalMat = uloc(progSolid, "uNormalMat");
  S.tint = uloc(progSolid, "uTint");
  S.roughness = uloc(progSolid, "uRoughness");
  S.metallic = uloc(progSolid, "uMetallic");
  S.normalScale = uloc(progSolid, "uNormalScale");
  S.hasNormal = uloc(progSolid, "uHasNormal");
  S.hasRough = uloc(progSolid, "uHasRough");
  S.opacity = uloc(progSolid, "uOpacity");
  S.snowSparkle = uloc(progSolid, "uSnowSparkle");
  S.camPos = uloc(progSolid, "uCamPos");
  S.moonDir = uloc(progSolid, "uMoonDir");
  S.moonColor = uloc(progSolid, "uMoonColor");
  S.moonIntensity = uloc(progSolid, "uMoonIntensity");
  S.skyAmbient = uloc(progSolid, "uSkyAmbient");
  S.groundAmbient = uloc(progSolid, "uGroundAmbient");
  S.ambientIntensity = uloc(progSolid, "uAmbientIntensity");
  S.fogColor = uloc(progSolid, "uFogColor");
  S.fogDensity = uloc(progSolid, "uFogDensity");
  S.exposure = uloc(progSolid, "uExposure");
  S.pointCount = uloc(progSolid, "uPointCount");
  S.pointPos = uloc(progSolid, "uPointPos[0]");
  S.pointColor = uloc(progSolid, "uPointColor[0]");
  S.pointIntensity = uloc(progSolid, "uPointIntensity[0]");
  S.pointRange = uloc(progSolid, "uPointRange[0]");
  S.spotCount = uloc(progSolid, "uSpotCount");
  S.spotPos = uloc(progSolid, "uSpotPos[0]");
  S.spotDir = uloc(progSolid, "uSpotDir[0]");
  S.spotColor = uloc(progSolid, "uSpotColor[0]");
  S.spotParam = uloc(progSolid, "uSpotParam[0]");
  S.shadowVP = uloc(progSolid, "uShadowVP");
  S.shadowEnabled = uloc(progSolid, "uShadowEnabled");
  S.shadowTexel = uloc(progSolid, "uShadowTexel");
  S.fireShadowVP = uloc(progSolid, "uFireShadowVP");
  S.fireShadowEnabled = uloc(progSolid, "uFireShadowEnabled");
  S.fireShadowTexel = uloc(progSolid, "uFireShadowTexel");
  S.parallaxScale = uloc(progSolid, "uParallaxScale");
  S.snowMask = uloc(progSolid, "uSnowMask");
  S.maskOrigin = uloc(progSolid, "uMaskOrigin");
  S.maskCoverage = uloc(progSolid, "uMaskCoverage");
  S.maskOn = uloc(progSolid, "uMaskOn");
  S.useSnowMask = uloc(progSolid, "uUseSnowMask");
  S.iceSheen = uloc(progSolid, "uIceSheen");
  S.softEdge = uloc(progSolid, "uSoftEdge");
  S.coldMix = uloc(progSolid, "uColdMix");
  S.softFeather = uloc(progSolid, "uSoftFeather");
  S.softPlanar = uloc(progSolid, "uSoftPlanar");
  S.time = uloc(progSolid, "uTime");
  S.skinShade = uloc(progSolid, "uSkinShade");
  S.coatDark = uloc(progSolid, "uCoatDark");
  S.bannerUv = uloc(progSolid, "uBannerUv");
#endif

  if(progDepth){
    gDepthLocs.shadowVP = uloc(progDepth, "uShadowVP");
    gDepthLocs.model = uloc(progDepth, "uModel");
  }

  FlatLocs& F = gFlatLocs;
  F.viewProj = uloc(progFlat, "uViewProj");
  F.model = uloc(progFlat, "uModel");
  F.color = uloc(progFlat, "uColor");
  F.camPos = uloc(progFlat, "uCamPos");
  F.fogColor = uloc(progFlat, "uFogColor");
  F.fogDensity = uloc(progFlat, "uFogDensity");
  F.exposure = uloc(progFlat, "uExposure");

  SpriteLocs& X = gSpriteLocs;
  X.viewProj = uloc(progSprite, "uViewProj");
  X.camRight = uloc(progSprite, "uCamRight");
  X.camUp = uloc(progSprite, "uCamUp");
  X.camPos = uloc(progSprite, "uCamPos");
  X.center = uloc(progSprite, "uCenter");
  X.size = uloc(progSprite, "uSize");
  X.roll = uloc(progSprite, "uRoll");
  X.tint = uloc(progSprite, "uTint");
  X.opacity = uloc(progSprite, "uOpacity");
  X.fogDensity = uloc(progSprite, "uFogDensity");
  X.exposure = uloc(progSprite, "uExposure");

  /* Sampler -> texture-unit bindings (program state, set once). */
  glUseProgram(progSolid);
  {
    W14Locs& W = gW14Locs;
    W.fogCamPos = uloc(progSolid, "uFogCamPos");
    W.fogHeightFalloff = uloc(progSolid, "uFogHeightFalloff");
    W.fogHeight = uloc(progSolid, "uFogHeight");
    W.fogStart = uloc(progSolid, "uFogStart");
    W.fogMaxOpacity = uloc(progSolid, "uFogMaxOpacity");
    W.fogStrength = uloc(progSolid, "uFogStrength");
    W.fogDensCam = uloc(progSolid, "uFogDensCam");
    W.fogMoonDir = uloc(progSolid, "uFogMoonDir");
    W.fogMoonColor = uloc(progSolid, "uFogMoonColor");
    W.fogFirePos = uloc(progSolid, "uFogFirePos");
    W.fogFireColor = uloc(progSolid, "uFogFireColor");
    W.ao = uloc(progSolid, "uAo");
    W.aoInvSize = uloc(progSolid, "uAoInvSize");
    W.aoStrength = uloc(progSolid, "uAoStrength");
    W.iblEnv = uloc(progSolid, "uIblEnvMap");
    W.iblIntensity = uloc(progSolid, "uIblIntensity");
    W.iblYaw = uloc(progSolid, "uIblYaw");
    glUniform1i(W.ao, 8);
#ifdef __ANDROID__
    /* w15-perf: bind uIblEnvMap once at init; drawSolid keeps unit 7 resident
       and beginFrame only updates uIblIntensity. */
    glUniform1i(W.iblEnv, 7);
    glActiveTexture(GL_TEXTURE7);
    glBindTexture(GL_TEXTURE_2D, ibl.ready() ? ibl.envTexture() : gBlackTex);
#else
    ibl.bindUniforms(progSolid); /* uIblEnvMap -> unit 7, intensity, yaw */
#endif
  }
  glActiveTexture(GL_TEXTURE8);
  glBindTexture(GL_TEXTURE_2D, gWhiteTex);
  glActiveTexture(GL_TEXTURE0);
#ifdef __ANDROID__
  /* Compact 7-unit layout: albedo, snow mask, moon shadow, fire shadow,
     + gated normal / roughness / height PBR maps. */
  glUniform1i(uloc(progSolid, "uMap"), 0);
  glUniform1i(uloc(progSolid, "uSnowMask"), 1);
  glUniform1i(uloc(progSolid, "uShadowMap"), 2);
  glUniform1i(uloc(progSolid, "uFireShadowMap"), 3);
  glUniform1i(uloc(progSolid, "uNormalMap"), 4);
  glUniform1i(uloc(progSolid, "uRoughMap"), 5);
  glUniform1i(uloc(progSolid, "uHeightMap"), 6);
#else
  glUniform1i(uloc(progSolid, "uMap"), 0);
  glUniform1i(uloc(progSolid, "uNormalMap"), 1);
  glUniform1i(uloc(progSolid, "uRoughMap"), 2);
  glUniform1i(uloc(progSolid, "uShadowMap"), 3);
  glUniform1i(uloc(progSolid, "uSnowMask"), 4);
  glUniform1i(uloc(progSolid, "uHeightMap"), 5);
  glUniform1i(uloc(progSolid, "uFireShadowMap"), 6);
#endif
  /* Moon shadow target: prefer 2048, fall back to 1024, else shadows off
     (uShadowEnabled=0 -> fully lit). Never fatal. */
  shadowReady = false;
  if(progDepth){
#ifdef __ANDROID__
    /* Mobile tier: 512^2 moon shadow (16x fewer depth texels than 2048^2),
       fallback 256; paired with the 3x3 PCF loop above. */
    if(makeShadowTarget(shadowTex, shadowFBO, 512)){ shadowSize = 512; shadowReady = true; }
    else if(makeShadowTarget(shadowTex, shadowFBO, 256)){ shadowSize = 256; shadowReady = true; }
#else
    if(makeShadowTarget(shadowTex, shadowFBO, 2048)){ shadowSize = 2048; shadowReady = true; }
    else if(makeShadowTarget(shadowTex, shadowFBO, 1024)){ shadowSize = 1024; shadowReady = true; }
#endif
  }
  /* Fire shadow target: incomplete FBO simply leaves fire shadows off
     (uFireShadowEnabled=0). Never fatal. */
  fireShadowReady = false;
  fireShadowCaptured = false;
  if(progDepth){
#ifdef __ANDROID__
    /* Mobile tier: 256^2 fire shadow (16x fewer depth texels than 1024^2),
       fallback 128. */
    if(makeShadowTarget(fireShadowTex, fireShadowFBO, 256)){ fireShadowSize = 256; fireShadowReady = true; }
    else if(makeShadowTarget(fireShadowTex, fireShadowFBO, 128)){ fireShadowSize = 128; fireShadowReady = true; }
#else
    if(makeShadowTarget(fireShadowTex, fireShadowFBO, 1024)){ fireShadowSize = 1024; fireShadowReady = true; }
    else if(makeShadowTarget(fireShadowTex, fireShadowFBO, 512)){ fireShadowSize = 512; fireShadowReady = true; }
#endif
  }
  glUseProgram(progSprite);
  glUniform1i(uloc(progSprite, "uTex"), 0);
  if(progPost){
    PostLocs& P = gPostLocs;
    P.scene = uloc(progPost, "uScene");
    P.res = uloc(progPost, "uRes");
    P.time = uloc(progPost, "uTime");
    P.vignette = uloc(progPost, "uVignette");
    P.grain = uloc(progPost, "uGrain");
    P.bloom = uloc(progPost, "uBloom");
    P.stipple = uloc(progPost, "uStipple");
    P.aurora = uloc(progPost, "uAurora");
    P.godRayTex = uloc(progPost, "uGodRayTex");
    P.godRayTint = uloc(progPost, "uGodRayTint");
    P.godRay = uloc(progPost, "uGodRay");
    glUseProgram(progPost);
    glUniform1i(P.scene, 0);
    glUniform1i(P.godRayTex, 1);
  }
  if(progGodOcc){
    gGodOccLocs.scene = uloc(progGodOcc, "uScene");
    gGodOccLocs.lightPos = uloc(progGodOcc, "uLightPos");
    gGodOccLocs.aspect = uloc(progGodOcc, "uAspect");
    glUseProgram(progGodOcc);
    glUniform1i(gGodOccLocs.scene, 0);
  }
  if(progGodBlur){
    gGodBlurLocs.occ = uloc(progGodBlur, "uOcc");
    gGodBlurLocs.lightPos = uloc(progGodBlur, "uLightPos");
    gGodBlurLocs.aspect = uloc(progGodBlur, "uAspect");
    glUseProgram(progGodBlur);
    glUniform1i(gGodBlurLocs.occ, 0);
  }
  if(progPost || progGodOcc || progGodBlur){
    glGenVertexArrays(1, &postVao);
    if(postVao){ glBindVertexArray(postVao); glBindVertexArray(0); }
  }
  /* v18: programs + fullscreen VAO are valid here, so god rays are ready;
     the two half-res FBOs are allocated lazily on first drawGodRays() call.
     Any missing program/VAO or incomplete FBO clears godRaysReady below /
     in drawGodRays() and latches godRaysDisabled for a clean fallback. */
  godRaysReady = (progGodOcc != 0 && progGodBlur != 0 && postVao != 0);
  godRaysDisabled = !godRaysReady;
  glUseProgram(0);
  return true;
}

void Renderer::shutdown(){
  if(progSolid) glDeleteProgram(progSolid);
  if(progFlat) glDeleteProgram(progFlat);
  if(progSprite) glDeleteProgram(progSprite);
  if(progDepth) glDeleteProgram(progDepth);
  if(progPost) glDeleteProgram(progPost);
  if(progGodOcc) glDeleteProgram(progGodOcc);
  if(progGodBlur) glDeleteProgram(progGodBlur);
  progSolid = progFlat = progSprite = progDepth = progPost = 0;
  progGodOcc = progGodBlur = 0;
  destroyShadowTarget(godOccTex, godOccFBO);
  destroyShadowTarget(godBlurTex, godBlurFBO);
  godW = godH = 0;
  godRaysReady = false;
  godRaysDisabled = false;
#ifdef __ANDROID__
  if(postFbo){ glDeleteFramebuffers(1, &postFbo); postFbo = 0; }
#endif
  if(postTex){ glDeleteTextures(1, &postTex); postTex = 0; }
  postTexW = postTexH = 0;
  solidTime = 0.f;
  if(postVao){ glDeleteVertexArrays(1, &postVao); postVao = 0; }
  ibl.shutdown();
  gtao.shutdown();
  gtaoInit = false;
  fx.shutdown();
  aoStrength = 0.f;
  gW14Locs = W14Locs{};
  destroyFallbackTextures();
  destroyShadowTarget(shadowTex, shadowFBO);
  shadowSize = 0;
  shadowReady = false;
  shadowActive = false;
  destroyShadowTarget(fireShadowTex, fireShadowFBO);
  fireShadowSize = 0;
  fireShadowReady = false;
  fireShadowCaptured = false;
  fireShadowActive = false;
  cachedFireIntensity = 0.f;
  skyClearColor = Vec3{0.f, 0.f, 0.f};
  heightTex = 0;
  maskTex = 0;
  maskOriginX = maskOriginZ = 0.f;
  maskCoverage = 14.f;
  maskValid = false;
  frustumValid = false;
  for(int i=0;i<24;i++) frustumPlanes[i] = 0.f;
  shadowVP = Mat4::identity();
  frameViewProj = Mat4::identity();
  gSolidLocs = SolidLocs{};
  gFlatLocs = FlatLocs{};
  gSpriteLocs = SpriteLocs{};
  gDepthLocs = DepthLocs{};
  gPostLocs = PostLocs{};
  gGodOccLocs = GodRayLocs{};
  gGodBlurLocs = GodRayLocs{};
#ifdef __ANDROID__
  gMobileSolidLocs = MobileSolidLocs{};
#endif
}

void Renderer::setSnowMask(unsigned tex, float originX, float originZ, float coverage){
  maskTex = tex;
  maskOriginX = originX;
  maskOriginZ = originZ;
  maskCoverage = coverage;
  maskValid = (tex != 0 && coverage > 0.f);
}

void Renderer::setHeightMap(unsigned tex){
  heightTex = tex;
}

void Renderer::setAurora(float strength){
  /* No GL calls: drawPost uploads uAurora from auroraStrength. */
  auroraStrength = strength > 0.f ? strength : 0.f;
}

void Renderer::setGodRays(float strength){
  /* No GL calls: drawPost uploads uGodRay from godRayStrength. */
  godRayStrength = strength > 0.f ? strength * godRaysScale : 0.f;
}

void Renderer::setGodRayScreenPos(float u, float v){
  godRayScreenU = u;
  godRayScreenV = v;
}

void Renderer::setGodRayTint(const Vec3& tint){
  godRayTint = tint;
}

void Renderer::setViewport(int w, int h){
  if(w <= 0 || h <= 0) return;
  vpW = w; vpH = h;
  glViewport(0, 0, w, h);
}

void Renderer::setSkyClearColor(const Vec3& color){
  skyClearColor = color;
}

void Renderer::clear(const Vec3& color, float exposure) const{
  /* Match fogged geometry: ACES + exposure then sRGB-encode the linear
     fog color, so empty sky/void == fully-fogged silhouettes. v20: an
     opt-in skyClearColor (sum > 0) lifts only the clear color, decoupling
     far voids through arches from near/mid ground fog. */
  Vec3 c = (skyClearColor.x + skyClearColor.y + skyClearColor.z > 0.f)
         ? skyClearColor : color;
  auto aces = [=](float x){ x*=exposure; return clampf((x*(2.51f*x+0.03f))/(x*(2.43f*x+0.59f)+0.14f), 0.f, 1.f); };
  glClearColor(srgbEncodef(aces(c.x)), srgbEncodef(aces(c.y)), srgbEncodef(aces(c.z)), 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::beginFrame(const Mat4& viewProj, const Lights& lights){
#ifdef __ANDROID__
  resetTexCache(); /* shadow passes before beginFrame may bind arbitrary units */
  lastRoughness = lastMetallic = lastOpacity = -1.f;
  lastNormalScale = lastSnowSparkle = lastIceSheen = -1.f;
  lastSkin = lastCoatDark = lastBannerEnable = -1;
  if(debugProfileEnabled()){
    gTiming.sceneStart = Timing::Clock::now();
    gTiming.solidTimed = false;
    gTiming.frameSolidMs = 0.0;
  }
#endif
  frameViewProj = viewProj;
  frameExposure = lights.exposure;
  frustumValid = extractFrustumPlanes(viewProj, frustumPlanes);
  /* Camera basis/position from inverse viewProj. Columns 0/1 of inv(VP)
     are proportional to camera right/up (perspective/ortho diagonal maps
     them by positive scale), column 3 is the camera world position. */
  float inv[16];
  Vec3 camPos{0,0,0}, camRight{1,0,0}, camUp{0,1,0};
  if(invertMat4(viewProj.m, inv)){
    /* Column 3 of inv(VP) is homogeneous camera pos: divide by w
       (perspective inv scales it by ~far/near-ish factor). */
    float w = inv[15];
    if(std::fabs(w) > 1e-9f) camPos = Vec3{inv[12]/w, inv[13]/w, inv[14]/w};
    camRight = Vec3{inv[0], inv[1], inv[2]}.normalized();
    camUp = Vec3{inv[4], inv[5], inv[6]}.normalized();
  }

  int pc = lights.pointCount;
  if(pc < 0) pc = 0;
  if(pc > 4) pc = 4;
#ifdef __ANDROID__
  /* Android fast path: cap dynamic point lights at 2 in the solid shader. */
  if(pc > 2) pc = 2;
#endif
  cachedFireIntensity = (pc > 0) ? lights.points[0].intensity : 0.f;
#ifndef __ANDROID__
  float ptPos[12] = {0};
  float ptCol[12] = {0};
  float ptInt[4] = {0,0,0,0};
  float ptRange[4] = {1,1,1,1};
  for(int i=0;i<pc;i++){
    const Lights::Point& p = lights.points[i];
    ptPos[i*3+0] = p.pos.x; ptPos[i*3+1] = p.pos.y; ptPos[i*3+2] = p.pos.z;
    ptCol[i*3+0] = p.color.x; ptCol[i*3+1] = p.color.y; ptCol[i*3+2] = p.color.z;
    ptInt[i] = p.intensity;
    ptRange[i] = p.range > 0.f ? p.range : 1.f;
  }
#endif

  int sc = lights.spotCount;
  if(sc < 0) sc = 0;
  if(sc > 2) sc = 2;
#ifndef __ANDROID__
  float spPos[6] = {0};
  float spDir[6] = {0,0,0, 0,0,0};
  float spCol[6] = {0};
  float spParam[8] = {0,0,0.88f,0.72f, 0,0,0.88f,0.72f};
  for(int i=0;i<sc;i++){
    const Lights::Spot& s = lights.spots[i];
    spPos[i*3+0] = s.pos.x; spPos[i*3+1] = s.pos.y; spPos[i*3+2] = s.pos.z;
    Vec3 d = s.dir.length() > 1e-9f ? s.dir.normalized() : Vec3{0,-0.3f,-1}.normalized();
    spDir[i*3+0] = d.x; spDir[i*3+1] = d.y; spDir[i*3+2] = d.z;
    spCol[i*3+0] = s.color.x; spCol[i*3+1] = s.color.y; spCol[i*3+2] = s.color.z;
    spParam[i*4+0] = s.intensity;
    spParam[i*4+1] = s.range > 0.f ? s.range : 1.f;
    spParam[i*4+2] = s.cosInner;
    spParam[i*4+3] = s.cosOuter;
  }
#endif

  if(progSolid){
#ifdef __ANDROID__
    /* Compact frame constants for kSolidFSMobile: only 1 fire point + 1 spot. */
    const MobileSolidLocs& M = gMobileSolidLocs;
    Vec3 moonDir = lights.moonDir.normalized();
    glUseProgram(progSolid);
    glUniformMatrix4fv(M.viewProj, 1, GL_FALSE, viewProj.m);
    glUniform3f(M.camPos, camPos.x, camPos.y, camPos.z);
    glUniform3f(M.moonDir, moonDir.x, moonDir.y, moonDir.z);
    glUniform3f(M.moonColor, lights.moonColor.x, lights.moonColor.y, lights.moonColor.z);
    glUniform1f(M.moonIntensity, lights.moonIntensity);
    glUniform3f(M.skyAmbient, lights.skyAmbient.x, lights.skyAmbient.y, lights.skyAmbient.z);
    glUniform3f(M.groundAmbient, lights.groundAmbient.x, lights.groundAmbient.y, lights.groundAmbient.z);
    glUniform1f(M.ambientIntensity, lights.ambientIntensity);
    glUniform3f(M.fogColor, lights.fogColor.x, lights.fogColor.y, lights.fogColor.z);
    glUniform1f(M.fogDensity, lights.fogDensity * fogDensityScale);
    glUniform1f(M.exposure, lights.exposure);
    glUniformMatrix4fv(M.shadowVP, 1, GL_FALSE, shadowVP.m);
    glUniform1f(M.shadowEnabled, shadowReady ? 1.f : 0.f);
    glUniformMatrix4fv(M.fireShadowVP, 1, GL_FALSE, fireShadowVP.m);
    glUniform1f(M.fireShadowEnabled,
                (fireShadowReady && fireShadowCaptured && cachedFireIntensity > 0.f) ? 1.f : 0.f);
    if(pc > 0){
      const Lights::Point& p = lights.points[0];
      glUniform3f(M.firePos, p.pos.x, p.pos.y, p.pos.z);
      glUniform3f(M.fireColor, p.color.x, p.color.y, p.color.z);
      glUniform1f(M.fireIntensity, p.intensity);
      glUniform1f(M.fireRange, p.range > 0.f ? p.range : 1.f);
    }else{
      glUniform1f(M.fireIntensity, 0.f);
    }
    if(sc > 0){
      const Lights::Spot& s = lights.spots[0];
      Vec3 d = s.dir.length() > 1e-9f ? s.dir.normalized() : Vec3{0,-0.3f,-1}.normalized();
      glUniform3f(M.spotPos, s.pos.x, s.pos.y, s.pos.z);
      glUniform3f(M.spotDir, d.x, d.y, d.z);
      glUniform3f(M.spotColor, s.color.x, s.color.y, s.color.z);
      glUniform4f(M.spotParam, s.intensity, s.range > 0.f ? s.range : 1.f,
                  s.cosInner, s.cosOuter);
    }else{
      glUniform4f(M.spotParam, 0.f, 1.f, 0.88f, 0.72f);
    }
#else
    const SolidLocs& S = gSolidLocs;
    Vec3 moonDir = lights.moonDir.normalized();
    glUseProgram(progSolid);
    glUniformMatrix4fv(S.viewProj, 1, GL_FALSE, viewProj.m);
    glUniform3f(S.camPos, camPos.x, camPos.y, camPos.z);
    glUniform3f(S.moonDir, moonDir.x, moonDir.y, moonDir.z);
    glUniform3f(S.moonColor, lights.moonColor.x, lights.moonColor.y, lights.moonColor.z);
    glUniform1f(S.moonIntensity, lights.moonIntensity);
    glUniform3f(S.skyAmbient, lights.skyAmbient.x, lights.skyAmbient.y, lights.skyAmbient.z);
    glUniform3f(S.groundAmbient, lights.groundAmbient.x, lights.groundAmbient.y, lights.groundAmbient.z);
    glUniform1f(S.ambientIntensity, lights.ambientIntensity);
    glUniform3f(S.fogColor, lights.fogColor.x, lights.fogColor.y, lights.fogColor.z);
    glUniform1f(S.fogDensity, lights.fogDensity * fogDensityScale);
    glUniform1f(S.exposure, lights.exposure);
    /* Shadow uniforms: active only when a valid map exists. */
    glUniformMatrix4fv(S.shadowVP, 1, GL_FALSE, shadowVP.m);
    glUniform1f(S.shadowEnabled, shadowReady ? 1.f : 0.f);
    glUniform1f(S.shadowTexel, shadowSize > 0 ? 1.f/(float)shadowSize : 0.f);
    /* Fire shadows strictly gated on point slot 0 intensity > 0 (ridge mode
       has fire intensity 0 -> zero fire shadow contribution). */
    glUniformMatrix4fv(S.fireShadowVP, 1, GL_FALSE, fireShadowVP.m);
    glUniform1f(S.fireShadowEnabled,
                (fireShadowReady && fireShadowCaptured && cachedFireIntensity > 0.f) ? 1.f : 0.f);
    glUniform1f(S.fireShadowTexel, fireShadowSize > 0 ? 1.f/(float)fireShadowSize : 0.f);
    glUniform1i(S.pointCount, pc);
    glUniform3fv(S.pointPos, 4, ptPos);
    glUniform3fv(S.pointColor, 4, ptCol);
    glUniform1fv(S.pointIntensity, 4, ptInt);
    glUniform1fv(S.pointRange, 4, ptRange);
    glUniform1i(S.spotCount, sc);
    glUniform3fv(S.spotPos, 2, spPos);
    glUniform3fv(S.spotDir, 2, spDir);
    glUniform3fv(S.spotColor, 2, spCol);
    glUniform4fv(S.spotParam, 2, spParam);
    /* Wrapped dither phase; material-specific soft uniforms are per-draw only. */
    solidTime = std::fmod(solidTime + 0.0416667f, 64.f);
    glUniform1f(S.time, solidTime);
#endif
    /* w14-wire: per-frame atmospheric height fog + IBL/AO frame uniforms. */
    {
      const W14Locs& W = gW14Locs;
      Vec3 moonDir = lights.moonDir.normalized();
      Vec3 firePos{0.f, -100.f, 0.f}, fireCol{0.f, 0.f, 0.f};
      float fireInten = 0.f;
      if(pc > 0){
        firePos = lights.points[0].pos;
        fireCol = lights.points[0].color;
        fireInten = lights.points[0].intensity;
      }
      glUniform3f(W.fogCamPos, camPos.x, camPos.y, camPos.z);
      glUniform1f(W.fogHeightFalloff, fogFalloff);
      glUniform1f(W.fogHeight, 0.0f);
      glUniform1f(W.fogStart, 0.0f);
      glUniform1f(W.fogMaxOpacity, 0.95f);
      glUniform1f(W.fogStrength, fogStrength);
      if(W.fogDensCam >= 0)
        glUniform1f(W.fogDensCam,
                    lights.fogDensity * fogDensityScale *
                    std::exp(-fogFalloff * (camPos.y - 0.0f)));
      glUniform3f(W.fogMoonDir, moonDir.x, moonDir.y, moonDir.z);
      glUniform3f(W.fogMoonColor, lights.moonColor.x * 0.18f,
                  lights.moonColor.y * 0.18f, lights.moonColor.z * 0.18f);
      glUniform3f(W.fogFirePos, firePos.x, firePos.y, firePos.z);
      float fs = std::min(fireInten, 8.f) * 0.035f;
      glUniform3f(W.fogFireColor, fireCol.x * fs, fireCol.y * fs, fireCol.z * fs);
#ifdef __ANDROID__
      /* w15-perf: IBL uniform (intensity/yaw only; uIblEnvMap sampler is
         bound once at init and left on unit 7). */
      if(W.iblIntensity >= 0) glUniform1f(W.iblIntensity, ibl.intensity());
#else
      ibl.setMoonDir(moonDir);
      if(pc > 0) ibl.setFireDir(firePos - camPos);
      ibl.bindUniforms(progSolid);
#endif
      glUniform2f(W.aoInvSize, gtao.aoScaleX(), gtao.aoScaleY());
      glUniform1f(W.aoStrength, aoStrength);
    }
  }
  if(progFlat){
    const FlatLocs& F = gFlatLocs;
    glUseProgram(progFlat);
    glUniformMatrix4fv(F.viewProj, 1, GL_FALSE, viewProj.m);
    glUniform3f(F.camPos, camPos.x, camPos.y, camPos.z);
    glUniform3f(F.fogColor, lights.fogColor.x, lights.fogColor.y, lights.fogColor.z);
    glUniform1f(F.fogDensity, lights.fogDensity);
    glUniform1f(F.exposure, lights.exposure);
  }
  if(progSprite){
    const SpriteLocs& X = gSpriteLocs;
    glUseProgram(progSprite);
    glUniformMatrix4fv(X.viewProj, 1, GL_FALSE, viewProj.m);
    glUniform3f(X.camRight, camRight.x, camRight.y, camRight.z);
    glUniform3f(X.camUp, camUp.x, camUp.y, camUp.z);
    glUniform3f(X.camPos, camPos.x, camPos.y, camPos.z);
    glUniform1f(X.fogDensity, lights.fogDensity);
    glUniform1f(X.exposure, lights.exposure);
  }
  glUseProgram(0);
}

void Renderer::applyAo(unsigned depthTex, int sceneW, int sceneH){
#ifdef __ANDROID__
  /* w15-perf: ao=0 skips the GTAO pass, FBO/state queries and AO bind
     completely; uAoStrength was uploaded in beginFrame and aaGtaoFactor
     short-circuits on strength<=0.001 (no AO texture fetch). */
  if(aoStrength <= 0.f || !gtaoInit || !depthTex) return;
#endif
  /* GtaoPass::resize() binds FBO 0 before its own state save, so save and
     restore the caller's FBO/viewport around the whole call. */
  GLint savedFbo = 0, savedVp[4] = {};
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFbo);
  glGetIntegerv(GL_VIEWPORT, savedVp);
  unsigned aoTex = 0;
  if(progSolid && gtaoInit && depthTex && sceneW > 0 && sceneH > 0 && aoStrength > 0.f){
    float inv[16];
    if(invertMat4(frameViewProj.m, inv)){
      Mat4 invVP;
      std::memcpy(invVP.m, inv, sizeof(inv));
      Vec3 camRight = Vec3{inv[0], inv[1], inv[2]}.normalized();
      Vec3 camUp = Vec3{inv[4], inv[5], inv[6]}.normalized();
      aoTex = gtao.render(depthTex, invVP, camRight, camUp, sceneW, sceneH);
    }
  }
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)savedFbo);
  glViewport(savedVp[0], savedVp[1], savedVp[2], savedVp[3]);
  if(!aoTex) aoStrength = 0.f;
  glActiveTexture(GL_TEXTURE8);
  glBindTexture(GL_TEXTURE_2D, aoTex ? (GLuint)aoTex : gWhiteTex);
  glActiveTexture(GL_TEXTURE0);
  if(progSolid){
    glUseProgram(progSolid);
    glUniform2f(gW14Locs.aoInvSize, gtao.aoScaleX(), gtao.aoScaleY());
    glUniform1f(gW14Locs.aoStrength, aoStrength);
    glUseProgram(0);
  }
}

void Renderer::drawSolid(const GpuMesh& gm, const Mat4& model, const Material& mat){
  if(!gm.valid() || !progSolid) return;
#ifdef __ANDROID__
  const bool profile = debugProfileEnabled();
  if(profile) gTiming.solidStart = Timing::Clock::now();
  {
    /* Compact mobile draw: ~16 uniform uploads and <=4 texture binds. */
    const MobileSolidLocs& M = gMobileSolidLocs;
    glUseProgram(progSolid);
    glUniformMatrix4fv(M.model, 1, GL_FALSE, model.m);
    float nm[9];
    normalMatrixFromModel(model, nm);
    if(std::memcmp(nm, lastNormalMat, sizeof(nm)) != 0){
      glUniformMatrix3fv(M.normalMat, 1, GL_FALSE, nm);
      std::memcpy(lastNormalMat, nm, sizeof(nm));
    }
    /* w15-perf: skip redundant scalar uniform uploads between consecutive
       draws sharing a material (saves ~20 glUniform calls/frame per field). */
    if(lastTint.x != mat.albedoTint.x || lastTint.y != mat.albedoTint.y ||
       lastTint.z != mat.albedoTint.z){
      glUniform3f(M.tint, mat.albedoTint.x, mat.albedoTint.y, mat.albedoTint.z);
      lastTint = mat.albedoTint;
    }
    if(lastRoughness != mat.roughness){ glUniform1f(M.roughness, mat.roughness); lastRoughness = mat.roughness; }
    if(lastMetallic != mat.metallic){ glUniform1f(M.metallic, mat.metallic); lastMetallic = mat.metallic; }
    if(lastOpacity != mat.opacity){ glUniform1f(M.opacity, mat.opacity); lastOpacity = mat.opacity; }
    /* Per-draw PBR gates: materials without maps pay zero extra taps. */
    glUniform1f(M.hasNormal, (mat.hasNormal && mat.normal) ? 1.f : 0.f);
    glUniform1f(M.hasRough, (mat.hasRough && mat.rough) ? 1.f : 0.f);
    unsigned mHeight = (mat.hasHeight && mat.height) ? (unsigned)mat.height : heightTex;
    bool mRelief = (mat.hasHeight && mHeight && mat.parallaxScale > 0.f);
    glUniform1f(M.hasHeight, mRelief ? 1.f : 0.f);
    glUniform1f(M.parallaxScale, mRelief ? mat.parallaxScale : 0.f);
    if(lastNormalScale != mat.normalScale){ glUniform1f(M.normalScale, mat.normalScale); lastNormalScale = mat.normalScale; }
    if(lastSnowSparkle != mat.snowSparkle){ glUniform1f(M.snowSparkle, mat.snowSparkle); lastSnowSparkle = mat.snowSparkle; }
    if(lastIceSheen != mat.iceSheen){ glUniform1f(M.iceSheen, mat.iceSheen); lastIceSheen = mat.iceSheen; }
    glUniform1f(M.softEdge, mat.softEdge ? 1.f : 0.f);
    glUniform1f(M.coldMix, mat.coldMix);
    glUniform1f(M.softFeather, mat.softFeather);
    glUniform1f(M.softPlanar, mat.softPlanar ? 1.f : 0.f);
    glUniform1f(M.useSnowMask, (mat.useSnowMask && maskValid) ? 1.f : 0.f);
    glUniform2f(M.maskOrigin, maskOriginX, maskOriginZ);
    glUniform1f(M.maskCoverage, maskCoverage);
    int cd = (!mat.hasMap && !mat.hasRough && mat.hasNormal
              && mat.metallic < 0.1f && mat.roughness >= 0.85f
              && mat.albedoTint.z > mat.albedoTint.x
              && mat.albedoTint.x < 0.05f) ? 1 : 0;
    if(lastSkin != mat.skin){
      glUniform1f(M.skinShade, mat.skin ? 1.f : 0.f);
      lastSkin = mat.skin;
    }
    if(lastCoatDark != cd){ glUniform1f(M.coatDark, (float)cd); lastCoatDark = cd; }
    if(lastBannerEnable != mat.fineWeave){
      glUniform4f(M.bannerUv, mat.fineWeave ? 1.f : 0.f, 4.f, 3.f,
                  mat.fineWeave ? 0.55f : 0.f);
      lastBannerEnable = mat.fineWeave;
    }
    /* w15-perf: cached texture binds; only changed units touch the driver. */
    bindTexCached(0, (mat.hasMap && mat.map) ? (unsigned)mat.map : gWhiteTex);
    bindTexCached(1, (maskValid && maskTex) ? (unsigned)maskTex : gBlackTex);
    bindTexCached(2, shadowReady ? shadowTex : gWhiteTex);
    bindTexCached(3, fireShadowReady ? fireShadowTex : gWhiteTex);
    bindTexCached(4, (mat.hasNormal && mat.normal) ? (unsigned)mat.normal : gFlatNormalTex);
    bindTexCached(5, (mat.hasRough && mat.rough) ? (unsigned)mat.rough : gWhiteTex);
    bindTexCached(6, mHeight ? (unsigned)mHeight : gWhiteTex);
    bindTexCached(7, ibl.ready() ? ibl.envTexture() : gBlackTex);
    glActiveTexture(GL_TEXTURE0);
    if(mat.additive){
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE);
      glDepthMask(GL_FALSE);
    }else if(mat.opacity < 0.999f){
      glEnable(GL_BLEND);
      glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
      glDepthMask(GL_FALSE);
    }else{
      glDisable(GL_BLEND);
      glDepthMask(GL_TRUE);
    }
    if(mat.doubleSide) glDisable(GL_CULL_FACE);
    else glEnable(GL_CULL_FACE);
    drawMesh(gm);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    if(profile) gTiming.solidSubmitMs += Timing::ms(gTiming.solidStart, Timing::Clock::now());
    return;
  }
#endif
  const SolidLocs& S = gSolidLocs;
  glUseProgram(progSolid);
  glUniformMatrix4fv(S.model, 1, GL_FALSE, model.m);
  float nm[9];
  normalMatrixFromModel(model, nm);
  glUniformMatrix3fv(S.normalMat, 1, GL_FALSE, nm);
  glUniform3f(S.tint, mat.albedoTint.x, mat.albedoTint.y, mat.albedoTint.z);
  glUniform1f(S.roughness, mat.roughness);
  glUniform1f(S.metallic, mat.metallic);
  glUniform1f(S.normalScale, mat.normalScale);
  glUniform1f(S.hasNormal, mat.hasNormal ? 1.f : 0.f);
  glUniform1f(S.hasRough, mat.hasRough ? 1.f : 0.f);
  glUniform1f(S.opacity, mat.opacity);
  glUniform1f(S.snowSparkle, mat.snowSparkle);
  glUniform1f(S.iceSheen, mat.iceSheen);
  /* v16 soft ground snow patches: uploaded per draw only; all default
     materials get uSoftEdge=0 and skip the dither + cold tint branches. */
  glUniform1f(S.softEdge, mat.softEdge ? 1.f : 0.f);
  glUniform1f(S.coldMix, mat.coldMix);
  glUniform1f(S.softFeather, mat.softFeather);
  glUniform1f(S.softPlanar, mat.softPlanar ? 1.f : 0.f);
  /* v23 material-property gates (no hard-coded material indices):
     skin = untextured smooth-ish dielectric (figure skin, roughness .68);
     coat = untextured cool-tinted dark cloth with cloth normal map and
     roughness >= .85 (figure mat9/mat11 charcoal coat/trim). All environment
     materials have albedo maps or are metallic, so these isolate the figure. */
  float skinLike = (!mat.hasMap && !mat.hasNormal && !mat.hasRough
                    && mat.metallic < 0.1f
                    && mat.roughness >= 0.55f && mat.roughness <= 0.80f) ? 1.f : 0.f;
  glUniform1f(S.skinShade, skinLike);
  float darkCloth = (!mat.hasMap && !mat.hasRough && mat.hasNormal
                     && mat.metallic < 0.1f && mat.roughness >= 0.85f
                     && mat.albedoTint.z > mat.albedoTint.x
                     && mat.albedoTint.x < 0.05f) ? 1.f : 0.f;
  glUniform1f(S.coatDark, darkCloth);
  /* Snow mask: per-draw gate (material opt-in AND a valid mask published),
     frame uniforms from the last setSnowMask call. Black fallback on
     unit 4 when invalid so the (gated-off) sampler never sees white. */
  glUniform1f(S.useSnowMask, (mat.useSnowMask && maskValid) ? 1.f : 0.f);
  glUniform1f(S.maskOn, maskValid ? 1.f : 0.f);
  glUniform2f(S.maskOrigin, maskOriginX, maskOriginZ);
  glUniform1f(S.maskCoverage, maskCoverage);
  /* Height parallax: per-material map overrides the shared default; scale
     is forced to 0 unless a usable height texture exists (default 0.0). */
  unsigned hTex = (mat.hasHeight && mat.height) ? (unsigned)mat.height : heightTex;
#ifdef __ANDROID__
  /* Mobile tier: height parallax compiled out of kSolidFS; force scale 0. */
  glUniform1f(S.parallaxScale, 0.f);
#else
  glUniform1f(S.parallaxScale, (mat.parallaxScale > 0.f && hTex) ? mat.parallaxScale : 0.f);
#endif
  glUniform4f(S.bannerUv, mat.fineWeave ? 1.f : 0.f, 4.f, 3.f,
              mat.fineWeave ? 0.55f : 0.f);

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, (mat.hasMap && mat.map) ? mat.map : gWhiteTex);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, (mat.hasNormal && mat.normal) ? mat.normal : gFlatNormalTex);
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, (mat.hasRough && mat.rough) ? mat.rough : gWhiteTex);
  glActiveTexture(GL_TEXTURE3);
  glBindTexture(GL_TEXTURE_2D, shadowReady ? shadowTex : gWhiteTex);
  glActiveTexture(GL_TEXTURE4);
  glBindTexture(GL_TEXTURE_2D, (maskValid && maskTex) ? (GLuint)maskTex : gBlackTex);
  glActiveTexture(GL_TEXTURE5);
  glBindTexture(GL_TEXTURE_2D, hTex ? (GLuint)hTex : gWhiteTex);
  glActiveTexture(GL_TEXTURE6);
  glBindTexture(GL_TEXTURE_2D, fireShadowReady ? fireShadowTex : gWhiteTex);
  glActiveTexture(GL_TEXTURE0);

  if(mat.additive){
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
  }else if(mat.opacity < 0.999f){
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
  }else{
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
  }
  if(mat.doubleSide) glDisable(GL_CULL_FACE);
  else glEnable(GL_CULL_FACE);

  drawMesh(gm);

  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
}

/* ------------------------------ shadow pass ------------------------------ */

bool Renderer::beginShadowPass(const Mat4& shadowVP_){
  if(!shadowReady || !progDepth || !shadowFBO) return false;
#ifdef __ANDROID__
  if(debugProfileEnabled()) gTiming.shadowStart = Timing::Clock::now();
#endif
  shadowVP = shadowVP_;
  setupDepthTarget(shadowFBO, shadowSize, shadowVP, progDepth,
                   gDepthLocs, savedViewport, savedFramebuffer);
  shadowActive = true;
  return true;
}

void Renderer::endShadowPass(){
  if(!shadowActive) return;
#ifdef __ANDROID__
  if(debugProfileEnabled()){
    glFinish();
    gTiming.moonShadowMs += Timing::ms(gTiming.shadowStart, Timing::Clock::now());
  }
#endif
  shadowActive = false;
  restoreDepthTarget(savedViewport, savedFramebuffer);
  /* If a fire pass was nested inside, put depth state back on its FBO/VP. */
  if(fireShadowActive && fireShadowFBO){
    glBindFramebuffer(GL_FRAMEBUFFER, fireShadowFBO);
    glViewport(0, 0, fireShadowSize, fireShadowSize);
    glUseProgram(progDepth);
    if(gDepthLocs.shadowVP >= 0)
      glUniformMatrix4fv(gDepthLocs.shadowVP, 1, GL_FALSE, fireShadowVP.m);
    glDisable(GL_CULL_FACE);
  }
}

bool Renderer::beginFireShadowPass(const Mat4& fireVP){
  if(!fireShadowReady || !progDepth || !fireShadowFBO) return false;
  fireShadowVP = fireVP;
  fireShadowCaptured = true;
  /* Upload fire uniforms here too so beginFrame order does not matter. */
  if(progSolid){
    const SolidLocs& S = gSolidLocs;
    glUseProgram(progSolid);
    glUniformMatrix4fv(S.fireShadowVP, 1, GL_FALSE, fireShadowVP.m);
    glUniform1f(S.fireShadowEnabled,
                (cachedFireIntensity > 0.f) ? 1.f : 0.f);
    glUniform1f(S.fireShadowTexel,
                fireShadowSize > 0 ? 1.f/(float)fireShadowSize : 0.f);
  }
  setupDepthTarget(fireShadowFBO, fireShadowSize, fireShadowVP, progDepth,
                   gDepthLocs, fireSavedViewport, fireSavedFramebuffer);
  fireShadowActive = true;
  return true;
}

void Renderer::endFireShadowPass(){
  if(!fireShadowActive) return;
  fireShadowActive = false;
  restoreDepthTarget(fireSavedViewport, fireSavedFramebuffer);
  /* If moon pass was still active (nested case), restore its FBO/VP. */
  if(shadowActive && shadowFBO){
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFBO);
    glViewport(0, 0, shadowSize, shadowSize);
    glUseProgram(progDepth);
    if(gDepthLocs.shadowVP >= 0)
      glUniformMatrix4fv(gDepthLocs.shadowVP, 1, GL_FALSE, shadowVP.m);
    glDisable(GL_CULL_FACE);
  }
}

#ifdef __ANDROID__
/* w15-perf: skip unchanged depth-pass model matrices across shadow draws. */
static Mat4 gLastDepthModel;
static bool gLastDepthValid = false;
#endif
void Renderer::drawDepth(const GpuMesh& gm, const Mat4& model){
  if(!(shadowActive || fireShadowActive) || !progDepth || !gm.valid()) return;
  glUseProgram(progDepth);
  if(gDepthLocs.model >= 0){
#ifdef __ANDROID__
    if(!gLastDepthValid || std::memcmp(model.m, gLastDepthModel.m, sizeof(model.m)) != 0){
      glUniformMatrix4fv(gDepthLocs.model, 1, GL_FALSE, model.m);
      gLastDepthModel = model;
      gLastDepthValid = true;
    }
#else
    glUniformMatrix4fv(gDepthLocs.model, 1, GL_FALSE, model.m);
#endif
  }
  glDepthMask(GL_TRUE);
  drawMesh(gm);
}

/* ------------------------------- culling --------------------------------- */

bool Renderer::frustumVisible(const GpuMesh& gm, const Mat4& model) const{
  if(!frustumValid) return true;
  if(gm.boundRadius <= 0.f) return true;
  Vec3 wc = model.transformPoint(gm.boundCenter);
  /* Radius scale = largest basis-column length (max scale factor). */
  Vec3 c0{model.m[0], model.m[1], model.m[2]};
  Vec3 c1{model.m[4], model.m[5], model.m[6]};
  Vec3 c2{model.m[8], model.m[9], model.m[10]};
  float s = std::max(c0.length(), std::max(c1.length(), c2.length()));
  float r = gm.boundRadius * s;
  for(int p=0;p<6;p++){
    float nx=frustumPlanes[p*4+0], ny=frustumPlanes[p*4+1];
    float nz=frustumPlanes[p*4+2], d=frustumPlanes[p*4+3];
    if(nx*wc.x + ny*wc.y + nz*wc.z + d < -r) return false;
  }
  return true;
}

void Renderer::drawFlat(const GpuMesh& gm, const Mat4& model, const Vec3& color){
  if(!gm.valid() || !progFlat) return;
  const FlatLocs& F = gFlatLocs;
  glUseProgram(progFlat);
  glUniformMatrix4fv(F.model, 1, GL_FALSE, model.m);
  glUniform3f(F.color, color.x, color.y, color.z);
  glDisable(GL_BLEND);
  glDepthMask(GL_TRUE);
  glEnable(GL_CULL_FACE);
  drawMesh(gm);
}

void Renderer::drawGodRays(int W, int H){
  if(godRayStrength <= 0.f || godRaysDisabled || !progGodOcc || !progGodBlur || !postVao || !postTex) return;
#ifdef __ANDROID__
  const bool profile = debugProfileEnabled();
  if(profile) gTiming.godStart = Timing::Clock::now();
#endif
  int savedFBO = 0, savedVP[4] = {0,0,0,0};
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFBO);
  glGetIntegerv(GL_VIEWPORT, savedVP);
#ifdef __ANDROID__
  int gw = W / 4, gh = H / 4; /* w15-perf: quarter-res shafts on Adreno */
#else
  int gw = W / 2, gh = H / 2;
#endif
  if(gw < 1) gw = 1;
  if(gh < 1) gh = 1;
  /* Lazily size the half-res RGBA8 occlusion/blur ping-pong pair. */
  if(!godRaysReady || godW != gw || godH != gh){
    destroyShadowTarget(godOccTex, godOccFBO);
    destroyShadowTarget(godBlurTex, godBlurFBO);
    godRaysReady = false;
    if(!makeColorTarget(godOccTex, godOccFBO, gw, gh) ||
       !makeColorTarget(godBlurTex, godBlurFBO, gw, gh)){
      destroyShadowTarget(godOccTex, godOccFBO);
      destroyShadowTarget(godBlurTex, godBlurFBO);
      godW = godH = 0;
      godRaysDisabled = true; /* graceful permanent fallback */
      glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)savedFBO);
      return;
    }
    godW = gw; godH = gh; godRaysReady = true;
  }
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_FALSE);
  glBindVertexArray(postVao);
  float aspect = (float)W / (float)H;
  /* Pass 1: half-res bright/warm occlusion from the full-res scene copy. */
  glUseProgram(progGodOcc);
  glUniform2f(gGodOccLocs.lightPos, godRayScreenU, godRayScreenV);
  glUniform1f(gGodOccLocs.aspect, aspect);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, postTex);
  glBindFramebuffer(GL_FRAMEBUFFER, godOccFBO);
  glViewport(0, 0, gw, gh);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  /* Pass 2: 14-tap radial blur toward the light source into godBlurTex. */
  glUseProgram(progGodBlur);
  glUniform2f(gGodBlurLocs.lightPos, godRayScreenU, godRayScreenV);
  glUniform1f(gGodBlurLocs.aspect, aspect);
  glBindTexture(GL_TEXTURE_2D, godOccTex);
  glBindFramebuffer(GL_FRAMEBUFFER, godBlurFBO);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  /* Restore the caller's FBO, viewport and steady-state pipeline invariants. */
  glBindVertexArray(0);
  glUseProgram(0);
  glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)savedFBO);
  glViewport(savedVP[0], savedVP[1], savedVP[2], savedVP[3]);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);
#ifdef __ANDROID__
  if(profile){
    glFinish();
    gTiming.godRaysMs += Timing::ms(gTiming.godStart, Timing::Clock::now());
  }
#endif
}

void Renderer::drawPost(float time, float vignette, float grain, float bloom, float stipple){
  if(shadowActive || fireShadowActive) return; /* never copy a depth-only shadow FBO */
  if(!progPost || !postVao) return;
#ifdef __ANDROID__
  /* w15-perf zero-cost disable: with every post knob at 0 there is no
     god-ray, bloom or FXAA work; leave the scene texture for nativeRender
     to blit directly instead of copying + fullscreen-grading it. */
  if(bloomStrength <= 0.f && fxaaStrength <= 0.f && godRayStrength <= 0.f) return;
#endif
  int W = vpW, H = vpH;
  if(W <= 0 || H <= 0) return;
#ifdef __ANDROID__
  /* Production path stays async (no glFinish). Only when debugProfile is on
     do we drain the GPU to split scene/post stage timings. */
  const bool profile = debugProfileEnabled();
  if(profile){
    glFinish();
    double sceneThis = Timing::ms(gTiming.sceneStart, Timing::Clock::now());
    gTiming.sceneMs += sceneThis;
    /* Split scene into solid (moon shadow + solid geometry, timed at the first
       drawSpriteRoll) vs sprites/particles (the remainder up to drawPost). */
    double solidThis = gTiming.solidTimed ? gTiming.frameSolidMs : sceneThis;
    gTiming.solidDrawMs += solidThis;
    gTiming.spriteDrawMs += (sceneThis - solidThis);
    gTiming.postStart = Timing::Clock::now();
  }
#endif
  if(!postTex || postTexW != W || postTexH != H){
    if(postTex){ glDeleteTextures(1, &postTex); postTex = 0; }
#ifdef __ANDROID__
    if(postFbo){ glDeleteFramebuffers(1, &postFbo); postFbo = 0; }
#endif
    GLuint tex = 0;
    glGenTextures(1, &tex);
    if(!tex) return;
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, W, H, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glBindTexture(GL_TEXTURE_2D, 0);
    postTex = tex; postTexW = W; postTexH = H;
#ifdef __ANDROID__
    glGenFramebuffers(1, &postFbo);
    glBindFramebuffer(GL_FRAMEBUFFER, postFbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           postTex, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
#endif
  }
  /* Copy current framebuffer color into postTex (display values). Save
     the bound FBO, split READ to it for the copy, restore DRAW to it. */
  int savedFBO = 0;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &savedFBO);
  glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)savedFBO);
#ifdef __ANDROID__
  /* On tiled Adreno GPUs, glCopyTexSubImage2D from an FBO attachment forces
     a GMEM resolve + texture re-upload; an FBO-to-FBO blit keeps the scene
     copy entirely in GPU memory (same RGBA8 size/format -> BLIT_FRAMEBUFFER
     never needs a format conversion). */
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, postFbo);
  glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
#else
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, postTex);
  glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, W, H);
#endif
  glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)savedFBO);
#ifdef __ANDROID__
  /* Tiler hint: the scene's depth buffer is dead once the color copy is taken
     (all remaining passes are fullscreen with depth test off; next frame's
     shadow passes use their own FBOs and clear() clears main depth). Lets
     Adreno discard the depth tile instead of writing it back to system RAM. */
  if(savedFBO != 0){
    const GLenum deadDepth = GL_DEPTH_ATTACHMENT;
    glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &deadDepth);
  }
#endif
  /* v18: half-res god-ray passes read the postTex copy and restore our FBO
     and viewport before the main post triangle runs. Do NOT require
     godRaysReady before calling drawGodRays: on the first frame (including
     single-frame shot mode) that helper lazily creates the half-res FBOs and
     sets godRaysReady, so shafts composite on frame 1, not frame 2. */
  bool godOn = godRayStrength > 0.f && !godRaysDisabled
            && progGodOcc && progGodBlur && postVao && postTex;
  if(godOn){
    drawGodRays(W, H);
    godOn = godRaysReady; /* false if the half-res FBOs were incomplete */
  }
  /* Fullscreen triangle: no depth/blend/cull issues, no depth writes. */
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glDisable(GL_CULL_FACE);
  glDepthMask(GL_FALSE);
  glUseProgram(progPost);
  const PostLocs& P = gPostLocs;
  glUniform1i(P.scene, 0);
  glUniform2f(P.res, (float)W, (float)H);
#ifndef __ANDROID__
  glUniform1f(P.time, time);
#endif
  glUniform1f(P.vignette, vignette);
  glUniform1f(P.grain, grain);
  glUniform1f(P.bloom, bloom);
#ifdef __ANDROID__
  /* kPostFSMobile has no stipple/aurora/time uniforms. */
#else
  glUniform1f(P.stipple, stipple);
  glUniform1f(P.aurora, auroraStrength);
#endif
  glUniform1f(P.godRay, godOn ? godRayStrength : 0.f);
  glUniform3f(P.godRayTint, godRayTint.x, godRayTint.y, godRayTint.z);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, godOn ? godBlurTex : postTex);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, postTex);
  glBindVertexArray(postVao);
  glDrawArrays(GL_TRIANGLES, 0, 3);
  glBindVertexArray(0);
  /* w14-wire: bloom + FXAA on the display-space graded frame (setInputIsDisplay
     true). Re-copy the graded scene into postTex, run the quarter/half-res
     PostFx chain, then blit its finalTexture back into the caller's FBO. */
  if(fx.ready() && (bloomStrength > 0.f || fxaaStrength > 0.f)){
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)savedFBO);
#ifdef __ANDROID__
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, postFbo);
    glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
#else
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, postTex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, W, H);
#endif
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)savedFBO);
    unsigned finalTex = fx.render(postTex, W, H, frameExposure,
                                  bloomStrength, fxaaStrength, time);
    if(finalTex){
      glBindFramebuffer(GL_READ_FRAMEBUFFER, fx.finalFbo());
      glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)savedFBO);
      glBlitFramebuffer(0, 0, W, H, 0, 0, W, H, GL_COLOR_BUFFER_BIT, GL_NEAREST);
      glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)savedFBO);
    }
  }
  /* Restore the pipeline's steady-state invariants (mirrors the restores
     in drawSolid/drawSprite/endShadowPass). Viewport untouched. */
  glUseProgram(0);
  glDepthMask(GL_TRUE);
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
  glCullFace(GL_BACK);
  glFrontFace(GL_CCW);
#ifdef __ANDROID__
  if(profile){
    glFinish();
    gTiming.postMs += Timing::ms(gTiming.postStart, Timing::Clock::now());
    if(++gTiming.frames >= 30){
      double n = (double)gTiming.frames;
      AA_LOGI("gpu moonShadowMs %.1f solidSubmitMs %.1f sceneMs %.1f solidDrawMs %.1f spriteDrawMs %.1f godRaysMs %.1f postMs %.1f",
              gTiming.moonShadowMs/n, gTiming.solidSubmitMs/n,
              gTiming.sceneMs/n, gTiming.solidDrawMs/n, gTiming.spriteDrawMs/n,
              gTiming.godRaysMs/n, gTiming.postMs/n);
      gTiming.frames = 0;
      gTiming.moonShadowMs = gTiming.solidSubmitMs = gTiming.sceneMs = 0.0;
      gTiming.solidDrawMs = gTiming.spriteDrawMs = 0.0;
      gTiming.godRaysMs = gTiming.postMs = 0.0;
    }
  }
#endif
}

void Renderer::drawSprite(const GpuMesh& quad, const Vec3& center, float sizeX, float sizeY,
                          const Vec3& tint, float opacity, unsigned tex){
  drawSpriteRoll(quad, center, sizeX, sizeY, tint, opacity, tex, 0.0f);
}

void Renderer::drawSpriteRoll(const GpuMesh& quad, const Vec3& center, float sizeX, float sizeY,
                              const Vec3& tint, float opacity, unsigned tex, float rollRad){
  if(!quad.valid() || !progSprite) return;
#ifdef __ANDROID__
  /* First sprite of the frame: when profiling is enabled, drain GPU so
     solidDrawMs = moon shadow + all solid geometry before sprites. */
  if(debugProfileEnabled() && !gTiming.solidTimed){
    glFinish();
    gTiming.frameSolidMs = Timing::ms(gTiming.sceneStart, Timing::Clock::now());
    gTiming.solidTimed = true;
  }
#endif
  const SpriteLocs& X = gSpriteLocs;
  glUseProgram(progSprite);
  glUniform3f(X.center, center.x, center.y, center.z);
  glUniform2f(X.size, sizeX, sizeY);
  glUniform1f(X.roll, rollRad);
  glUniform3f(X.tint, tint.x, tint.y, tint.z);
  glUniform1f(X.opacity, opacity);
#ifdef __ANDROID__
  bindTexCached(0, tex ? (unsigned)tex : gWhiteTex);
  glActiveTexture(GL_TEXTURE0);
#else
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, tex ? (GLuint)tex : gWhiteTex);
#endif

  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);

  drawMesh(quad);

  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
}

} // namespace aa
