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
};
ProceduralTextures generateProceduralTextures(uint64_t seed);

/* Height (grayscale Image.red) -> tangent-space normal Image. Sobel, wraps. */
Image heightToNormal(const Image& height, float strength);

} // namespace aa
