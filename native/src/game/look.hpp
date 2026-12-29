#pragma once

// Instagram framing presets. Angles in radians, distances in world metres.
namespace aa::look {
struct Shot { float azimuth, elevation, distance, fovDegrees; };
inline constexpr Shot court{-.15f, .32f, 8.7f, 30.f};
inline constexpr Shot ridge{-1.18f, .75f, 14.f, 39.f};
inline constexpr float courtFog = .082f;
inline constexpr float courtMoon = .23f;
inline constexpr float beamHaze = 1.12f;
inline constexpr float firePower = 1.02f;
inline constexpr float ropeSpacing = 2.05f;
inline constexpr float ridgeLampSlope = .38f; // metres down per metre forward
inline constexpr float lampPower = 2.20f;
inline constexpr float ridgeLip = -1.12f;
}
