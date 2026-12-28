# w21-env — Fuller cream banners, softer irregular torn hem

**Agent**: `w21-env` · branch `w12-geometry` @ `/tmp/opencode/wt/w12-geometry`, merged `master 36590f2` first (`73b4671 merge master 36590f2 into w12-geometry for w21`, no conflicts).
**Owned/changed only**: `native/src/scene/environment.cpp` (+123/−11). `environment.hpp` untouched; `geometry.cpp` untouched as required.
**Compile check**: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/scene/environment.cpp -o /tmp/opencode/w21_env.o` — OK (only the 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
**Harnesses**: `/tmp/opencode/w21env_{check,vis,occ,mesh,preview,diff,ulp,proj}` (no-GL CPU projection + z-buffer visibility + mesh validation; exact courtyard camera replica `hero=(.55,0,.5)`, `fire=(-.55,0,1.75)`, `tgt=(hero+0.83(fire-hero),1.30)`, `az=-.18`, `el=-.14`, `dist=3.6*(1+.012 sin .21t)`, `fovY=46°`, 768×432, `t=6`).

---

## 1. Problem measured in v20

`swarm-docs/v20-score.md`: warm cream cloth in `banner_roi = (0.36,0.10)-(0.80,0.48)` was **1.70%** vs `p2_fire_banners.jpg` **14.80%**; banner ROI L 41.3 vs p2 71.9, while cloth color was already right (144/112/80 L 116.3 R/B 1.81 vs p2 152/119/88 L 124.0 R/B 1.73). CPU z-buffer confirmation: only **9280 px** of the 3 new cloths visible, **961 px (1.73%)** in the ROI; cloth hem was alternating parity triangles (`makeTatteredBanner`: even columns `.02-.09h`, odd `.11-.27h`) reading as a sharp sawtooth, and the 3 narrow cloths (`.52/.50/.46 m`) sat behind/among palisade pickets and were pierced by their own poles/guy struts (**565 px** pole occlusion + ~1014 px strut/pole overlap).

## 2. Softer irregular torn hem (`makeSoftTatteredBanner`)

Added a local helper in `environment.cpp` that builds on `makeTatteredBanner`'s wind-waved drape (calls it with the existing local `clothRng`, resamples its 8×10 grid to 16×10) and replaces the hem with an **irregular, non-periodic tear profile**:

- 3 broad rounded tear bays (`hw .065-.145 u`, depth `.055-.145 h`, shoulder exponent `1.0-1.6`) + 2 narrow slits (`hw .022-.045 u`, depth `.085-.165 h`, exponent `1.1-1.8`) at independent local-Rng centers; low-frequency fray undulation and asymmetric corner lift (`.025-.060 h`); total lift capped at `.235 h`.
- Raised-cosine shoulders (continuous slope at bay edges) remove all alternating triangle teeth; `y = (v-.5)h + hem(u)*(1-v)^1.6` keeps `dy/dv = h - 1.6*hem > 0` so no row folds, and the top edge stays exactly `y=+h/2` (`topPos error 0.0000`).
- Recomputed smooth cloth normals, UV `u=ix/16, v=iy/10`, `mat8` cream cloth, `castShadow=true`. Cloth tris 160 → 320 per banner (+480 total). Mesh check: **0 NaN / 0 bad normals / 0 UV-out / 0 degenerate tris**, min `dy/drow` `.109-.121 m`.

## 3. Wider, taller, forward banners

Three poles/crossbars/guy struts kept (one `mat6` wood item 166); cloth widened **1.69–1.84×** and lengthened **1.15–1.21×**, moved forward so cloth hangs in front of / above palisade pickets, staggered center-highest (p2 grammar), clear of both misty arch openings and of hero/fire:

| Banner | v20 `(x,z,topY,w,h,yaw)` | v21 `(x,z,topY,w,h,yaw)` | v20 img bbox x / y | v21 img bbox x / y | v21 NDC bbox x / y |
|---|---|---|---|---|---|
| 2 (left) | `(-1.55,-1.10,2.28,.52,1.34,.22)` | `(-1.52,-0.85,2.62,.88,1.50,.20)` | `[.286,.352] / [.382,.642]` | `[.263,.377] / [.300,.613]` | `[-.474,-.245] / [-.227,.401]` |
| 3 (center) | `(-1.10,-1.70,2.18,.50,1.28,.14)` | `(-1.05,-1.20,2.82,.92,1.58,.13)` | `[.345,.398] / [.420,.642]` | `[.326,.430] / [.275,.580]` | `[-.347,-.140] / [-.159,.451]` |
| 4 (right) | `(-.62,-2.30,2.08,.46,1.20,.08)` | `(-.55,-1.65,2.66,.86,1.45,.07)` | `[.394,.437] / [.456,.647]` | `[.383,.472] / [.332,.588]` | `[-.234,-.056] / [-.177,.336]` |

Image coords = y from top; target band `x ~.26-.48, y ~.30-.62` met (union `[.263,.472] / [.275,.613]`, center banner crown slightly above .30 by 0.025 as in p2's tallest center banner). Guy strut foot azimuth flipped to `yaw-2.3` (behind the cloth) and cloth offset increased `.055 → .15 m` along the face normal so neither the shaft nor its wind wave pierces the fabric: pole occlusion **565 → 57 px**, overall cloth visibility **94.9% → 99.7%** of ideal.

### Coverage / area proof (no-GL)

| Metric | v20 | v21 | Ratio / target |
|---|---:|---:|---|
| 3 cloth projected triangle area | 0.06126 frame (20321 px) | **0.15945 frame (52903 px)** | **2.60×** |
| CPU z-buffer visible cloth | 9280 px | **19231 px** | 2.07× |
| Warm-cloth proxy in `banner_roi` `(0.36,.10)-(.80,.48)` | 961 px / **1.73%** (score 1.70%) | **6375 px / 11.50%** | **6.6×**; p2 14.80% |
| Occluding wood pixels on cloth | 565 px | **57 px** | −90% |
| `topPos` error (all 5 banners) | 0.0000 | **0.0000** | exact |

## 4. Overlap + invariant checks

- **No hero/fire overlap**: fire union = iron brazier item 94 + all 8 flame/gust quads, img `x[.389,.571] y[.616,1.015]`; hero approx img `x[.549,.657] y[.405,.883]`. Across 13 breathe frames (`t=0..12`), banner-vs-fire `0/39`, banner-vs-hero `0/39` (bbox overlap). v20 flanking timber check unchanged: `OVERLAP=no` on 13/13, left gap `+0.163` NDC, right gap `+0.083` NDC.
- **Items / colliders / determinism**: items **177** (≤185), colliders **32**, `colHash=f4b39ea7190d3532` (identical to v20), banners **5** all valid `mat8`, `mat4=2`, `mat24=24`, `mat8=5`, `castShadow=90`, totalTris 49302 → **49782** (+480 from 3 cloths), `firePos=(-.5500,0,1.7500)` exact. Double-build `env=1919bcf19f4d4baf env2=1919bcf19f4d4baf`, `ban=03a7b1e721611fa4` — **DET=PASS**.
- **Baseline invariance (diff vs `HEAD`/v20)**: only intended items **166–169** changed. Items 112/113 show the same pre-existing 1-ULP float codegen artifact (`≤5.960e-08 m`, 18/168 and 21/144 position components; normals/UVs/indices bit-identical, no source edit there). Bit-identical: 96×96 ground relief (item 0), both original banners (items 53/56), flanking X timber (170/171), 28 grass tufts + 18 pebbles + 6 flagstone slabs + 8 seam grooves (172–176), 2 edge snow trees (162–165), broken pier stacks / open mist gaps, exact firePos and all 32 colliders.

**Commit**: `w21 env fuller cream banners softer hem`.
