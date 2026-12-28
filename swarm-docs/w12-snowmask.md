# w12-snowmask — Readable boot prints in snow (Round 12)

Worktree: `/tmp/opencode/wt/w12-snowmask` (branch `w12-snowmask`).
Owned files only: `native/src/scene/snowmask.hpp/.cpp`, `native/src/scene/footprints.hpp/.cpp`.
No API changes to `World` calls; `make` / game not run.

## 1. Encoding (unchanged contract)

`SnowMask::image()` is RGBA8 `(dep*255, rim*255, 0, 255)`, 256×256 over 14 m (texel 0.0546875 m), row 0 = south edge (`v=0`), flip warning unchanged (`renderer.cpp` samples `vec2(muv.x, 1.0-muv.y)`). `renderer.cpp:244-253` composites:

```
albedo *= mix(vec3(1), vec3(0.30,0.42,0.66), dep);   // relative darken + blue-shift
albedo  = mix(albedo, vec3(0.50,0.60,0.75), rim*0.22); // restrained absolute mix
```

Rim is an absolute mix toward `(0.50,0.60,0.75)`: it lifts dark ground and forms a brighter surround around the hollow on snow, rather than a true emissive highlight (shader not owned). Depreciation is multiplicative, so `R` must carry the primary print/scrape contrast. Max-merge on both channels preserved; dirty semantics (`>1e-6` cell change, `kDecayEps = 0.004` decay accumulator, `image()` clears `dirty()`) preserved.

**Root cause of the old smudge:** `world.cpp:336` calls `stampScrape(prevX, prevZ, heroPos.x, heroPos.z, 0.24f)` *every frame* while moving. Old scrape had plateau `dep=1` out to `0.95*0.12=0.114 m` — a continuous full-strength dark bar ~0.24 m wide that overlapped the boot pair (±0.11 m lateral) and merged the 0.55 m-spaced prints into one ribbon (`ridge_lamp_walk10.jpg`). Fixed entirely inside `SnowMask` by rebalancing the two profiles, no World/renderer edits.

## 2. Old → new parameters

### `snowmask.hpp` / `snowmask.cpp`
| Item | Old | New |
|---|---|---|
| `SnowMask::kTau` | 45 s | **60 s** (`snowmask.hpp:56`); trail persists across a full shot |
| Boot shape | 2 overlapping ellipses in *normalized* distance `d=min(dFore,dHeel)`: fore `(+0.07, rs 0.055, ra 0.10)`, heel `(-0.09, rs 0.045, ra 0.07)` | 3-ellipse signed-distance union `soleSD` in **metres** (`snowmask.cpp:14-46, 62-79`): fore `(+0.080, rs 0.070, ra 0.110)`, arch `(-0.040, rs 0.042, ra 0.045)`, heel `(-0.120, rs 0.052, ra 0.068)`; `sd=(d_norm-1)*rEff`, harmonic-mean radius; ~0.37 m × 0.14 m with pinched arch |
| Print depression profile | `d<=0.6 → 1`, smoothstep to 0 at `d=1.15` (soft, ~1.3 texel edge) | `sd<=-0.014 m → 1.0`, smoothstep to 0 at `sd>=+0.016 m` (sharp ~0.03 m sole edge ≈ 0.55 texel) |
| Print rim ridge | `d in (1.15,1.6]`, `sin²` peak **G=0.45** | `sd in (0.016,0.082] m` (~0.066 m band ≈ 1.2 texels), `sin²` peak **G=0.98**; written only where `dep[i] < 0.5` so a rim never paints inside a neighbouring hollow |
| Print bounding radius | 0.24 m | 0.32 m (`kPrintBound`; covers full rotated rim: `hypot(0.152,0.272)=0.312`) |
| Scrape depression | plateau **1.0** to `dn=0.95`, smoothstep to 0 at `1.05`, full `width*0.5=0.12 m` | half-width `0.5*width*0.72 = 0.0864 m` for `width=0.24`; soft peaked profile `1` at `dn<=0.35` → 0 at `dn=1.15`, **capped at R=0.18** |
| Scrape rim | `dn in (1.05,1.3]`, peak G=0.15 (old v7 fix) | `dn in (1.15,1.45]`, peak **G=0.05**, also gated by `dep[i]<0.5` |
| Decay epsilon / recentering / `worldToUV` | unchanged | unchanged (whole-texel snap, zero-fill shift, half-open UV) |

Result in shader: boot core `dep≈0.99` → multiplier `(0.30,0.42,0.66)`; between-print scrape `dep=0.176` → `(0.877,0.898,0.940)`; rim `G≈0.97` → extra mix `0.213` toward `(0.50,0.60,0.75)`. Boot prints are ~5.6× darker than the ground scuff in R, with a distinct lighter raised rim around each sole.

### `footprints.hpp` / `footprints.cpp` (inactive fallback)
- `FootprintTrail::kLifetime`: 40 s → **60 s** (`footprints.hpp:25`, matches `kTau`).
- `makeTexture()` (`footprints.cpp:152-207`): replaced the 3 normalized ellipses + bright rim `(218,230,242)` alpha 115 with the same 3-ellipse metre-space SDF as the mask (along axis scaled 0.924 to fit the 0.14×0.34 m quad), sharp core `sd∈[-0.006,0.006] m`, muted rim `sd∈(0.006,0.030] m`. Core RGB `(48,66,100)` (was `(62,84,118)`), rim RGB `(138,156,182)` (was near-white), alpha 232/84. Still deterministic 128×192, row 0 = toe, left-right symmetric.
- **Active? NO.** `world.cpp:752-756` explicitly no longer draws `footprintGpu`; `FootprintTrail::spawn/seedBehind/update` are still called for cadence/side alternation, and `footprints.texture()` is uploaded once at `world.cpp:129` but unused. Fallback was aligned anyway so a future re-enable matches mask boot shape and stays dark blue-slate, not bright.

## 3. Exact line ranges (final files)
- `snowmask.hpp` 1–134: header doc / encoding / flip warning 7–54; `kTau` 56; `init/clear/worldToUV` 58–71; `stampPrint` doc 73–85, decl 85; `stampScrape` doc 86–94, decl 94; `update/recenter/dirty/image` 96–118; private state 120–131.
- `snowmask.cpp` 1–326: constants & profiles 7–85; `init/clear/worldToUV/texelRange/touchChanged` 87–149; `stampPrint` 151–198; `stampScrape` 200–242; `update` 244–269; `recenter` 271–298; `image/rebuildImage` 300–324.
- `footprints.hpp` 1–74: `kLifetime` 25; API unchanged otherwise.
- `footprints.cpp` 1–208: `rimRingForTexture` 25–30; `makeTexture` 152–207; rest unchanged.

## 4. Contract changes for other agents
- **None.** Public signatures, RGBA channel meanings, `kTau` name, `worldToUV` UV convention, flip warning, dirty semantics and `World` call sites are all unchanged. Renderer/world agents need no edits; the 14 m/256 resolution and texel-snapped recentering are unchanged.
- Note for integration: `kTau=60` means decay dirties more slowly (`kDecayEps=0.004` reached in ~0.25 s per frame at dt=1/120 for a fresh print) — mask uploads stay throttled at 0.15 s by `world.cpp:653`.
- `FootprintTrail::kLifetime` now 60 s (no visual effect since quads are not drawn).

## 5. Compile / harness results
Compile check (`-std=c++17 -Wall -Wextra`), no `make`, no game:
- `/tmp/opencode/w12_mask.o` (`snowmask.cpp`), `/tmp/opencode/w12_footprints.o` (`footprints.cpp`): **0 warnings/errors from owned files** (only pre-existing `-Wmisleading-indentation` in unowned `core/image.hpp:23,26`).
- Harness `/tmp/opencode/w12_mask_harness.cpp` + objects → `/tmp/opencode/w12_mask_harness`.
- Outputs: `/tmp/opencode/w12_mask_raw.png`, `/tmp/opencode/w12_mask_raw.ppm`, `/tmp/opencode/w12_mask_composite.png` (shader composite on snow albedo `(0.65,0.72,0.83)`), zoomed crops `*_zoom.png`, `/tmp/opencode/w12_footprint_fallback.png` + `_world.png`.

4-step walk (`yaw=1.06`, stride 0.55 m, alternating sides ±0.11, continuous 20-substep scrape per step, width 0.24 m):
- **Depression around prints:** core min/max **0.988 / 0.996** (byte 252–254); between-print centreline scrape **0.176** (first 3 gaps), 0.000 past the last scrape end → **core/gap contrast 5.60×**; composite snow luminance at core ≈ `(0.21,0.31,0.56)` vs untouched `(0.65,0.72,0.83)`.
- **Rim contrast:** outline rim peak G **0.957–0.973** (byte 244–248) → shader extra brightening mix `0.21`; **rim/gap G contrast 5.51×**; rim forms a continuous 1-texel raised ridge around each sole, gated off inside neighbouring hollows.
- **Footprint separation:** 4-connected components at `dep>0.5` = **4** (one per boot print); `dep>0.15` = 1 (the faint continuous ground scuff, visually distinct). 8 sub-texel phase offsets of the same walk all gave **4** components (no phase-induced heel/toe splitting; arch radius 0.042 chosen to keep the sole connected at 0.0547 m/texel).
- **Determinism:** two identical walks produced byte-identical 262,144-byte images (`YES`).
- **Recenter:** whole-texel snap moved origin to `(-2.6250,-0.3828)`; all **240** surviving nonzero texels matched exactly in both R and G at identical world centres, **0 mismatches**, no seams or wrap artifacts.
- **Decay:** `kTau=60`: a print core `0.918 → 0.776` after 10 s (expected `0.777`); `dt<=0` no-op.
- **Bounds:** `worldToUV(7,0)=false`, `worldToUV(-7,0)=true` (half-open), absurd coords `(1e30,-1e30)` and zero-width/NaN-safe scrapes produced no crash or out-of-range writes.

## 6. Risks / deferred
- At 0.0547 m/texel each boot is ~7×3 texels; heel-vs-ball arch pinch is subtle (intentionally kept connected so prints never split into two disconnected dots at some texel phases). Very oblique camera distances may still show prints as elongated dashes rather than anatomically detailed soles — inherent to the locked 14 m/256 mask resolution.
- The rim channel's absolute shader target `(0.50,0.60,0.75)` can only slightly darken bright snow (~3–5%) while strongly lifting dark ground; the perceived "raised ridge" is relative contrast against the deep hollow. Changing the shader's rim target/brightness is outside this agent's ownership.
- `FootprintTrail::texture()` is still uploaded by `world.cpp:129` though unused (harmless GPU memory); removing that upload requires a world-agent change.
