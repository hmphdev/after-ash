# w23-ridge — connected snowy mountain wall + broadened snow ledge (v23)

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`, merged master `73d362c` first
(clean `--no-ff`), commit `w23 ridge connected mountain wall`.
Files changed ONLY: `native/src/scene/ridge.cpp`, `native/src/scene/ridge.hpp`.
`world.cpp`, `renderer.cpp`, `environment.cpp`, materials, lights, figures, colliders untouched.

## Problem diagnosed in v22 (`v22_ridge_t2.jpg`, `ridge_lamp_walk22.jpg`)

The precipice structure (narrow diagonal snow ledge, alternating dark mat-3 rock buttresses
and faceted teal mat-23 ice columns, dark abyss) was good, but the upper background had
4–6 **detached floating snow-capped dark rock polygons** hovering in the dark navy sky.
No-GL owner-buffer read showed the entire connected mat-3 wall was already present
(item 13, ~56% of screen) but its dark albedo matched the sky, so the 10 `makeRock` crags
at `s=1.15..1.90` with their 10 small mat-4 caps (item 14, 0.32% of screen) read as
floating islands with no snow continuity back to the ledge or up the mountain.

## v23 geometry (what changed)

| Area | v22 | v23 |
|---|---|---|
| Flat walkable snow ledge | `s[-0.50,+0.10]` flat (0.60 m) + shoulder to `s~0.58`, cornice `kInnerS=0.36` | `s[-0.50,+0.56]` flat (**1.06 m**) + shoulder to `sMaxAt ~= 0.72 +/- 0.10`, cornice `kInnerS=0.56`; shared `sMaxAt(along)` drives both the snow sheet and the wall rise so rock emerges immediately behind the snow edge (no dark trough or poke-through sliver). Figure XZ/Y unchanged (hero `1.882205`, companion `1.747630`, origin `1.818951`). |
| Mountain wall (item 13, mat 3) | coarse 37x11 smooth grid + 10 isolated `makeRock` crags + 4 buttresses | **connected 57x25 shared `(t,s)` grid** `t[-.10,1.15]`, `s[.50,5.60]` with `wallBaseY = surfaceHeight + wallRiseAt + terraceStep` (4 stepped angular rock faces, flat-shaded CCW facets, deterministic hash jitter `+/-0.05 m`) extending off the top/right frame; **4 watertight CCW angular rock ribs** (`appendShard`, bases buried 0.55 m into the wall); 4 cliff buttresses retained unchanged. |
| Snow shelves (item 14, mat 4) | 10 small detached crag caps | ONE connected set of mat-4 snow shelves on the **exact same `wallVertex()` grid** (+0.08 m so snow always sits above the +/-0.05 m rock jitter), emitted only for cells whose 4 corners pass `onSnow(it,is)` — clean angular shelf edges, zero buried off-mask snow peeking through steep faces. Lower boundary climbs smoothly at high `t` so abyss band `y>=0.72` stays dark; undulating upper snowline + 3 angular mat-3 rock windows break the snow into p5-style snowy slope + dark rock faces. |
| Junction / cliff | shared `lipYAt(along)` snow/ice seam (2 cm overlap), 4 buttresses + 5 ice columns, 26 lip icicles, 3 end fangs, 14 slabs/chunks | **all unchanged**: no black seam, strictTeal preserved, long lip icicles, dark abyss intact. |
| Determinism | 7 noise draws + 14 slab + 5 rock + 2 spire + 10 crag Rng slots | 10 v21 crag Rng slots (at the very end of the stream) removed; items 13/14 are `hash01`-only. All 5 colliders byte-identical to v12. |

## Verification

- **Compile**: `g++ -std=c++17 -O2 -Wall -Wextra -I native/src -c native/src/scene/ridge.cpp -o /tmp/opencode/w23_ridge.o` — rc 0, zero new warnings (only pre-existing `core/image.hpp` `-Wmisleading-indentation`). Full `native/make -j4` succeeded (only pre-existing `image.hpp` / unused `parseVec` warnings).
- **No-GL harness** (`/tmp/opencode/w21_ridge_check.cpp`, `/tmp/opencode/w21_btight.cpp`):
  - 15 items, exact mat order `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`, **7728 tris** (v22 6512; <=12k), `firePos=(0,0,0)`.
  - 5 colliders byte-identical to v12/v22: `(-5.4440,0.6373) r=.7875`, `(3.9445,4.9380) r=.9450`, `(-3.8187,-4.4083) r=.5775`, `(0.3988,4.1121) r=.6300`, `(-9.6754,-0.2263) r=.5250`.
  - Figure seating unchanged: hero `1.882205`, companion `1.747630`, origin `1.818951`; figure `s=-0.161/-0.273`.
  - CCW grids: item 0 `minNy +0.77152`, item 1 `+0.79441`, item 14 `+0.12002`, nonUp=0.
  - **Watertight CCW solids**: cliff(item 11) 560 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+60.892` PASS; 4 buttresses (tail of item 13) 336 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+47.268` PASS.
  - Path clearance `corridorAboveCrest verts=0`; determinism double-build **PASS** (exact mesh pos equality).
  - No-GL raster: lower-band snow `0.66%`, ice ROI strictTeal `32.61%` (harness shade).
- **Real GL shots** (768x432, `native/afterash` with `AA_SCENE=ridge`: `/tmp/opencode/w23_ridge_t2.jpg`, `/tmp/opencode/w23_ridge_lamp.jpg`; scored with `v22_score.py` formulas):

| Metric | v22_ridge | **w23_ridge** | p5 | v22_lamp | **w23_lamp** |
|---|---:|---:|---:|---:|---:|
| L mean / p90 | 34.4 / 60.3 | **50.8 / 125.7** | 59.5 / 127.1 | 45.7 / 90.9 | **76.0 / 153.1** |
| overall snow% | 0.10 | **0.26** | 4.44 | 1.95 | **6.35** |
| lower band snow% | 0.08 | **0.19** | 0.00 | 0.25 | **0.42** |
| ice5 strictTeal% | 21.15 | **22.58** | 13.58 (14–35 target) | 26.82 | **25.65** |
| ice5 snow% | 0.18 | **0.71** | 7.43 | 6.17 | **8.99** |

Visual read of `w23_ridge_t2` / `w23_ridge_lamp`: the 4–6 floating snow-capped crags are **gone**;
a connected mat-3 dark mountain wall with 4 stepped angular rock faces + 4 embedded rock ribs
and layered mat-4 snow shelves rises behind/upper-right of the broadened snow ledge and
continues off the top/right frame (p5's snowy mountain wall). The flat white path is now
1.06 m wide, ice/rock buttresses and long lip icicles are unchanged, and the lower band
remains a dark navy abyss with <0.5% snow. Aurora/God-ray compatibility preserved (item
count/roles, lights, materials and sky untouched).

## Remaining world-side gaps (NOT edited here)

Overall snow% (0.26% t2 / 6.35% lamp) still sits below p5's 4.44% on the t2 shot because
mat-4 snow albedo/exposure is dim at this lighting, and `w22-score.md`'s lamp-cone clipping
and courtyard arch-fog B/R gaps remain world/render knobs, not ridge geometry.
