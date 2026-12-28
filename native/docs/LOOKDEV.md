# Lookdev targets (values move with screenshots — ranges, not gospel)

Reference: IG refs (Ref 1 ruins/campfire, Refs 2–3 Deathzone climb).
Verified against headless PNGs in `../shots-out/` history (web shots 1–8
in `/tmp/opencode/shots/` during development). For the frozen v11 numeric
constants see `LOOKDEV-v11.md`; this file stays the mood/gap summary.

## Camera
- Low frontal isometric, azimuth ≈ south (+Z) with slight offset,
  elevation ≈ 36°, FOV 44. No diagonal/diamond orbit.
- Hero ≈ ¼ of frame height at rest framing (360×720 portrait).
- Camera follows hero (player-centered), gentle breathing wobble.

## Light
- Cold blue night ambient (hemisphere sky/ground) + camera-side moon
  directional so stone faces we see are lit.
- Single warm campfire point light, flicker + gust dimming.
- ACES-ish tone mapping, exposure ≈1.3, exp² fog.

## Mood devices
- Fog density rises in wind gusts (whiteout peaks).
- Wind-blown snow + ground streaks, speed tied to gust value.
- View-dependent snow sparkle: a shader glint gated per material
  (`Material.snowSparkle`), strongest on the dedicated snow PBR set.
- Footprint trail in snow behind walking figures (alternating boot
  prints, world-space quads with a displaced-snow texture).
- Film grain + vignette overlays (web: CSS; native: renderer post
  pass in the FBO path).
- Stark monospace narration lines (web overlay; native: HUD later).

## Known gaps (honest list)
- Moon shadows are a single depth pass with PCF; softer or
  multi-light shadows are not yet in.
- Snow/embers drawn as capped billboard subsets (llvmpipe-friendly);
  full instancing later.
- Rope = 20 solid box segments (not yet a tube); tube rope after first PNG review.
- Banner cloth is static (no ripple) — banners exist as drawn items,
  but cloth animation has not landed.
- Snow sparkle and footprints read on the ridge/courtyard snow surfaces
  via the world snow mask (the footprint quad decal is no longer drawn);
  deeper snow deformation (real displaced terrain dents under prints)
  is still future work.
