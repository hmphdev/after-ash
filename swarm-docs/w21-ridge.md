# w21-ridge — seamless snow/ice lip + dark rock buttresses (v21)

Worktree `/tmp/opencode/wt/w12-ridge`, branch `w12-ridge`, merged master `36590f2` first (clean `--no-ff`), commit `w21 ridge seamless ledge rock buttresses`.
Files changed ONLY: `native/src/scene/ridge.cpp`, `native/src/scene/ridge.hpp`.
`world.cpp`, `renderer.cpp`, `environment.cpp`, materials and lights untouched (mat23's locked tint preserved).

## Problems diagnosed in v20 (`v20_ridge_t2.jpg`, `ridge_lamp_walk20.jpg`)

1. **Black stripe / two disconnected white ribbons**: owner-buffer read of the no-GL raster showed the dark stripe was mat-3 wall (`item 13`, starting at `s=0.12`) poking ABOVE the flat snow ledge between `item 0/1` (`s<=0.10`) and a detached floating snow band (`item 14`, `s=0.12..0.42` at `+0.58`), while the cornice lip's negative undulation (`-0.36..+0.22`) crossed under the snow sheet.
2. **Giant smooth vertical white slab upper-left**: `item 0`'s world-grid snow sheet was never cut at the far `t` end, so `s>0.10, t<0` rose 6.5 m into a tall white wall facing the camera.
3. **Single saturated teal slab**: `ice5` strictTeal was **46.71%** (p5 13.58%), with no dark rock faces interrupting the continuous mat-23 apron + 9 overlapping ice columns.
4. Narrow/spiky snow ribbon; lower-band snow target <1–3%.

## v21 geometry (what changed)

| Area | v20 | v21 |
|---|---|---|
| Snow sheet `item 0` | world-grid, cut only at `t>0.76` and `s<-0.52` (far-end white slab) | ridge-frame `(t,s)` sheet, cut at `t in [-0.035, 0.73]`, `s in [-0.50, ~0.58 +/- 0.10]`: continuous natural drift edge (no staircase), no far-end white slab, lower band dark abyss |
| Walkable ledge | flat `s[-0.50,+0.10]` (0.60 m) | flat `s[-0.50,+0.36]` (0.86 m) + smooth snowy shoulder to `s~0.58`; figure XZ/Y unchanged |
| Lip ↔ ice seam | cornice dipped up to -0.36 m below snow; apron top at `s=-0.48` | one shared `lipYAt(along)` function used by cornice lip, ice apron, ice columns, icicles, chunks and rock buttresses; `corniceLipDelta >= -0.02` so cornice never dips below the snow; apron top tucks 4 cm under the lip at `lipYAt - 0.02` (2 cm overlap, zero dark gap) |
| Upper slope rock `item 13` | wall from `s=0.12` at `surface+0.10..0.32` (black stripe) | faceted layered wall from `s=0.40` (0.18 m under snow shoulder max) with `wallRiseAt` stepping up from `-0.32` to `+0.50` right behind the snow edge — guaranteed overlap, no gap or poke-through slivers; 10 crags moved to visible `s=1.15..1.90`, seated on the wall |
| Ice cliff / rock split | continuous apron + 9 overlapping columns | **4 watertight CCW mat-3 rock buttresses** (`kButtresses`, t=0.145/0.320/0.495/0.670) sharing the exact snow-lip edge and replacing apron quads + alternating with **5 faceted mat-23 ice columns** (t=0.040/0.230/0.410/0.585/0.752); buttress front at `s=-1.72` (slightly proud of ice columns) with 26 lip icicles, 3 end fangs, 14 slabs and chunks retained |
| Snow caps `item 14` | 3 broad floating bands (including a detached ribbon at `s=0.12..0.42`) | 10 compact snow caps seated on the 10 dark crag tops, rim dipping below the rock so crags clip them into organic caps — no floating white panels or vertical white slab |

## Verification

- **Compile**: `g++ -std=c++17 -O2 -Wall -Wextra -I native/src -c native/src/scene/ridge.cpp -o /tmp/opencode/w21_ridge.o` — rc 0, zero new warnings (only pre-existing `core/image.hpp` -Wmisleading-indentation). Full `native/make -j4` succeeded (only pre-existing `image.hpp` / unused `parseVec` warnings).
- **No-GL harness** (`/tmp/opencode/w21_ridge_check.cpp`, `/tmp/opencode/w21_btight.cpp`):
  - 15 items, exact mat order `4 4 23 23 3 3 3 3 3 2 2 23 2 3 4`, **6512 tris** (v20 8576; ≤12k), `firePos=(0,0,0)`.
  - 5 colliders byte-identical to v12/v20: `(-5.4440,0.6373) r=.7875`, `(3.9445,4.9380) r=.9450`, `(-3.8187,-4.4083) r=.5775`, `(0.3988,4.1121) r=.6300`, `(-9.6754,-0.2263) r=.5250`.
  - Figure seating unchanged: hero `1.882205`, companion `1.747630`, origin `1.818951`; figure `s=-0.161/-0.273`.
  - CCW grid: item 0 `minNy +0.43706`, item 1 `+0.77272`, item 14 `+0.66356`, nonUp=0.
  - **Watertight CCW solids**: cliff(item 11) 560 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+60.892` PASS; 4 buttresses (tail of item 13) 336 tris deg=0 open=0 nonMan=0 sameDir=0 vol `+47.268` PASS.
  - Path clearance `corridorAboveCrest verts=0`; determinism double-build **PASS** (exact mesh pos equality).
  - Zero Rng draws added before items 9/10 (all new geometry uses deterministic `hash01`).
- **Real GL shots** (768×432, `native/afterash` with `AA_SCENE=ridge`, `/tmp/opencode/w21_ridge_t2.png` and `/tmp/opencode/w21_ridge_shots/ridge_lamp_walk.png`; scored with `/tmp/opencode/w21_score.py`):

| Metric | v20_ridge | **v21_ridge** | v20_lamp | **v21_lamp** | p5 / target |
|---|---:|---:|---:|---:|---:|
| ice5 strictTeal% | 46.71 | **23.38** | 56.89 | **29.48** | p5 13.64 / 14–35% |
| ice5 snow% | 9.13 | **3.20** | 19.74 | **15.78** | p5 7.73 / <10% |
| lower band snow% (y≥.72) | 1.06 | **0.25** | 11.67 | **6.93** | <1–3% at t=2 |
| overall snow% | 1.32 | **0.69** | 6.35 | **4.28** | p5 4.42 |
| overall strictTeal% | 9.55 | **5.48** | 13.30 | **7.28** | p5 4.72 |

Visual read of `w21_ridge_t2` / `w21_ridge_lamp`: continuous bright broad diagonal snow ledge meeting the faceted teal ice directly along the shared lip (no black stripe), 4 dark angular mat-3 rock buttresses splitting the teal cliff into p5/p7 ice faces, dark navy abyss below with <0.3% lower-band snow at t=2, and a dark rocky upper-right slope with 10 snow-capped crags; the v20 giant upper-left white slab is gone. Aurora/God-ray compatibility preserved (no lighting/sky/material changes, item count and roles unchanged).

## Remaining world-side gaps (NOT edited here)

Exposure is still low (`v21_ridge` L 24.3 vs v20 27.1, p5 59.5) and overall snow coverage is lower than p5 (0.69% vs 4.44%) because dark mat-3 rock buttresses replaced part of the teal ice; `w20-ridge.md`'s recommended world.cpp fogColor/ice-tint/lamp/blizzard knobs remain the lever for overall L, ice B/R and streak density. On the scripted lamp walk the "\" diagonal still exits bottom-right so lower-band snow stays ~7% (camera-knob issue documented in `w20-ridge.md`, not geometry).
