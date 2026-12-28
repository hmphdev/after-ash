# w23-env — Draped banner cloth + snow-in-crevice flagstone ground detail

**Agent**: `w23-env` · branch `w12-geometry` @ `/tmp/opencode/wt/w12-geometry`, merged `master 73d362c` first (`merge master 73d362c into w12-geometry for w23`, no conflicts).
**Owned/changed only**: `native/src/scene/environment.cpp` (+142/−50). `environment.hpp` untouched; no other source files touched.
**Compile check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w23_env.o` — OK (only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`). Full `cd native && make -j4` linked `afterash` cleanly; `/tmp/opencode/w23_court4.png` (768×432, t=6) rendered as visual verification.
**Harnesses**: `/tmp/opencode/w23env_{check,vis,mesh,occ,diff}` (based on the w21 no-GL CPU projection + z-buffer + mesh + baseline-diff harnesses, exact courtyard camera replica `hero=(.55,0,.5)`, `fire=(-.55,0,1.75)`, `tgt=(hero+0.83(fire-hero),1.30)`, `az=-.18`, `el=-.14`, `dist=3.6*(1+.012 sin .21t)`, `fovY=46°`, 768×432, `t=6`).

---

## 1. Banner cloth reshape (`makeSoftTatteredBanner`)

- **Grid 16×10 → 24×16** (320 → 768 tris per banner; 3 cloths = +1344 tris, totalTris 49782 → 53494).
- **Deep vertical drape folds**: ~2.65–3.35 pleats across the width with `z = foldAmp*(.30+.70*hang)*(sin(ang) + .28*sin(2*ang+...) + .40*smoothed per-column noise)`, `ang = u*folds*2pi + phase + .35*sin(v*3.2+phase2)`, `foldAmp = w * .095-.120`. X also breathes with `1-.055*cos(ang)` and wind sway; smooth area-weighted normals recomputed. In the court render, per-column cream-band L std rose **25.5 → 32.8** (v22 → w23), reading as vertical light/shadow bands instead of a flat sheet.
- **No dark circular emblem rings / no sawtooth texture tears**: UVs now wrap clean outer strips of `tex.banner` (`u=.98→.76` for `u≤.5`, `.01→.23` for `u>.5`; `v=.25→.97`), avoiding the baked central sigil circle and the zero-alpha bottom triangle tears while retaining woven fold shading, water drips and weathered stains. Thin vertical dark water-drip streaks from the texture act as subtle seam/crease weathering; no big dark circles remain on the 3 banners.
- **Irregular rounded hem**: 3 broad rounded bays (`hw .075-.155 u`, depth `.065-.150 h`, exponent `1.25-1.9`) + 2 shallow fray bays (`hw .032-.058`, depth `.055-.105`, exponent `1.40-2.0`) with raised-cosine shoulders, low-frequency fray undulation and asymmetric corner lift, capped `.225 h`. No repeated triangle teeth; `y=(v-.5)h + hem(u)*(1-v)^1.6` keeps dy/dv>0. Top-row centroid is re-centred to local `(0, +h/2, 0)` so `topPos error = 0.0000` on all 5 banners.

### Pole layout (3 poles + poles item 166, mat8 cloth items 167–169)

| Banner | v22 `(x,z,topY,w,h,yaw)` | w23 `(x,z,topY,w,h,yaw)` | w23 img bbox x / y |
|---|---|---|---|
| 2 (left) | `(-1.52,-0.85,2.62,.88,1.50,.20)` | `(-1.36,-0.85,2.54,.70,1.48,.20)` | `[.294,.388] / [.315,.623]` |
| 3 (center) | `(-1.05,-1.20,2.82,.92,1.58,.13)` | `(-0.91,-1.20,2.74,.73,1.56,.13)` | `[.353,.432] / [.290,.592]` |
| 4 (right) | `(-0.55,-1.65,2.66,.86,1.45,.07)` | `(-0.45,-1.65,2.58,.69,1.44,.07)` | `[.403,.472] / [.348,.603]` |

Width −20.5/−20.7/−19.8%, shift right +0.16/+0.14/+0.10 m and down −0.08 m topY; left arch blue-grey mist now reads above/behind the left banner (left arch void RGB 30.5/41.2/52.6 vs v22 45.2/48.8/57.2, B/R 1.72 vs 1.27). Cloth visibility **99.9% of ideal** (24 px wood occlusion vs 57 px in v21).

### Coverage / area proof (no-GL)

| Metric | v22 | w23 | Target |
|---|---:|---:|---|
| 3 cloth projected triangle area | 0.15945 frame (52903 px) | **0.12291 frame (40780 px)** | narrower draped cloth |
| CPU z-buffer visible cloth | 19231 px | **16004 px** | — |
| Warm-cloth proxy in `banner_roi` `(0.36,.10)-(.80,.48)` | 11.04% (score) / 11.50% (z-buf) | **9.96% (render) / 10.80% (z-buf)** | **10–14%** (p2 14.80%) |
| Render `banner_roi` L / cloth RGB | 49.1 / 160/122/85 | **57.0 / 167/123/82** | p2 71.9 / 152/119/88 |
| `topPos` error (all 5 banners) | 0.0000 | **0.0000** | exact |

## 2. Ground craft (append 3 merged items 177–179)

All local Rng seeds (`0xACED1401`, `0xACED1501`, `0xACED1601`), world-baked `pos=0`, `castShadow=false`, zero colliders:
- **16 cold snow-in-crevice slivers** (feathered mat24, flattened faceted `makeRock`, `.018 m` proud of `groundHeight`, `len .26-.46 m`, `wid .052-.072 m`, `yScale .048`) along flagstone seams around the fire pool and the arch-base approach — oriented across the view so bright cold flecks catch in cracks.
- **10 additional small dark pebble chips** (merged mat3, `r .032-.046 m`) in the cool shadowed flagstones.
- **8 additional dry grass tufts** (merged mat6, `h .24-.27 m`, 6 blades each) along the cool blue shadow edges.

Render lower-half snow pixels rose **0.97% → 1.21%**, cold% **23.27% → 23.32%**, lower-half mean RGB **67.4/55.1/51.3 → 68.3/55.6/51.4**; 3502 cool-blue changed ground pixels confirm visible snow-in-crevice detail without disturbing the warm fire pool.

## 3. Invariants

- **Items / colliders / determinism**: items **180** (≤185), colliders **32**, `colHash=f4b39ea7190d3532` (identical to v20–v22), banners **5** all valid `mat8`, `mat4=2`, `mat24=25` (+1), `castShadow=90` unchanged, totalTris 53494, `firePos=(-.5500,0,1.7500)` exact. Double-build `env=ae7711f81ee46fbb env2=ae7711f81ee46fbb col=f4b39ea7190d3532 ban=c222a5d45a95dde6` — **DET=PASS**.
- **Mesh check (items 167–169)**: 425 verts / 768 tris each, **0 NaN / 0 bad normals / 0 UV-out / 0 degenerate tris**, normal length 1.00000.
- **Clearance**: fire union img `x[.389,.571] y[.616,1.015]`, hero approx `x[.549,.657] y[.405,.883]`; across 13 breathe frames (`t=0..12`), banner-vs-fire `0/39`, banner-vs-hero `0/39`.
- **Fire shadow fan & warm pool**: `castShadow=90` (radial fire shadow fan untouched); largest warm CC **7.97% / radEq 91.8 / centroid (0.474,0.880) / core RGB 153.5/108.6/63.4** vs v22 **8.03% / 92.1 / (0.474,0.880) / 153.5/108.6/63.5**.
- **Baseline diff vs `HEAD`/v22**: main RNG stream bit-identical (`rng match=1`); only intended items **166–169** changed (pole/banner geometry) plus 3 appended items **177–179**. All other 173 items — ground relief (item 0), arches, palisades, fire brazier/flames, original banners 53/56, 28 grass tufts + 18 pebbles + 6 slabs + 8 seams (172–176), edge snow trees, exact firePos and all 32 colliders — are bit-identical.

**Commit**: `w23 env draped banners crevice snow`
