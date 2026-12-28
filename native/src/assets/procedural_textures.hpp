#pragma once
#include "core/image.hpp"
#include "core/rng.hpp"
#include <cstdint>

namespace aa {

/* Matched PBR set: albedo (sRGB) + tangent-space normal + roughness (linear). */
struct PBRSet {
  Image albedo;
  Image normal;
  Image roughness; /* grayscale: value = roughness */
};

/* Everything generated in-memory, seeded. No asset files, no JS artifacts —
   same generators a real engine-lite would ship, and the height->normal
   step is shared with future authored textures. */
struct ProceduralTextures {
  PBRSet stone;   /* 256, repeat 2 */
  PBRSet ground;  /* 512, repeat 7 — snow-dusted earth */
  PBRSet rock;    /* 256 */
  PBRSet snow;    /* 256, repeat — wind-blown slope snow */
  Image wood;     /* albedo grain */
  Image banner;   /* albedo, tattered sigil cloth */
  Image flame;    /* RGBA sprite, teardrop, baked RGB gradient + alpha silhouette */
  Image glow;     /* RGBA radial falloff sprite */
  Image streak;   /* RGBA elongated soft streak sprite, white, analytic alpha */
  Image clothNormal; /* tangent normal, weave */
  Image iceAlbedo; /* 256, deep teal fractured ice (mat23) */
  Image iceNormal; /* 256, tangent normal, faceted crack/strata ridges */
  Image iceRough;  /* 256, grayscale roughness .12-.38 */
  /* Grayscale relief/depth maps (dark = recessed, bright = raised; linear
     upload, same UV tiling as the matching albedo/normal/roughness set).
     Use for cheap AO/mortar depth or 1-2 tap parallax in the fragment shader. */
  Image stoneHeight;  /* 256, deep mortar + chipped ashlar bevels */
  Image groundHeight; /* 512, cracked flagstone seams + pebble micro-relief */
  Image snowHeight;   /* 256, wind ripples + granular powder, no cloudy blobs */
  Image woodHeight;   /* 256, rough-hewn grain, knots, splinters */
  Image dither;       /* 64, monochrome 8x8 ordered Bayer + subtle grain */
  /* Wood PBR completion (mat5/mat6) derived from woodHeight; linear upload. */
  Image woodNormal;   /* 256, tangent normal (heightToNormal strength 2.5) */
  Image woodRough;    /* 256, grayscale roughness .78-.95, smoother on hewn ridges */
};
ProceduralTextures generateProceduralTextures(uint64_t seed);

/* Height (grayscale Image.red) -> tangent-space normal Image. Sobel, wraps. */
Image heightToNormal(const Image& height, float strength);

} // namespace aa
