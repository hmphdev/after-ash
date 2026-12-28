# Port notes — what carried over from the Three.js prototype, what didn't

Stable decisions only. Version-specific tuning lives in git history /
LOOKDEV.md and the frozen constants in LOOKDEV-v11.md.

## Carried over (the actual look)
- Camera rig values (azimuth/elevation/distance/FOV) and hero-follows rule.
- Light rig ratios: cold hemisphere + moon directional + warm fire point,
  exp² fog, ACES exposure baseline.
- Material model: matched albedo/normal/roughness sets, tint multipliers.
- Figure proportions/conventions (front −Z – see ARCHITECTURE.md).
- Fire recipe: layered teardrop sprites + ember pool glow + rising embers,
  flicker = sum of sines, gust dimming.
- Gust system: slow target jumps + fast sine ripple, modulates fog,
  snow speed, fire intensity.
- Ridge scene reuses the courtyard builder contract: `buildRidge`
  returns the shared `Environment` (items keyed by World-owned
  material ids, colliders, banners), so scene switching needs no
  second scene type. The ridge's exposed-ice material is a new
  World-owned entry (material id 23) appended after the shared set;
  builders only reference ids.
- Snow look: a dedicated procedural snow PBR set (matched
  albedo/normal/roughness from one height field, like
  stone/ground/rock) plus a view-dependent shader sparkle gated
  per material by `Material.snowSparkle` — off unless a material
  opts in.
- Footprints: alternating boot prints on a `0.55 m` cadence generated
  CPU-side by `FootprintTrail` (still owns cadence/seed/cull), but v11
  shades prints through the `SnowMask` RGBA8 density grid on materials
  0/4 rather than drawing the quad decal mesh (see `LOOKDEV-v11.md`).

## Deliberately not ported 1:1
- JS/canvas texture *code* — generators rewritten in C++, values may drift
  slightly; judged by PNG, not by pixel-diffing canvases.
- CSS grain/vignette/title/narration/HUD — presentation-layer concerns.
  Grain/vignette now run as a renderer post pass in headless too;
  title/narration/HUD still land with the windowed build.
- Touch joystick DOM — replaced by scripted stdin (SCRIPT.md).
- Per-frame geometry rebuilds (rope tube, banner ripple via CPU normals)
  — replaced with cheaper equivalents (20 solid box rope segments,
  static cloth) until the windowed build justifies the cost.

## When to revisit
- Softer/multi-light shadows, instanced particles, tube rope, cloth
  ripple: after the first native PNG is approved, in that order.
  (Moon shadow pass and grain/vignette post have landed; see
  LOOKDEV.md's known-gaps list for what remains.)
