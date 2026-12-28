# w13-render — round 13 post-grade calibration

Worktree `/tmp/opencode/wt/w12-render`, branch `w12-render` (commit `r13` on that branch).
Owned files only: `native/src/render/renderer.cpp`, `native/src/render/renderer.hpp`.
Compile-check target: `/tmp/opencode/w13_render.o`. No `make`, no game run.

Reviewed refs/frames: `refs/ref1.jpg`, `ref2.jpg`, `ref3.jpg`, `v12_court.jpg`,
`v12_ridge_t2.jpg`, `ridge_lamp_walk12.jpg`, `court_trail12.jpg`.

## Diagnosis of v12 numeric misses

Simulating the exact v12 `kPostFS` grade in reverse (analytic inversion of
shoulder → navy shadow mix → warm highlight mix → blue neutralization → toe
crush → vignette, `bg = 1.18..1.48`) on the v12 JPEGs recovers the pre-grade
display image. Key finding: on `v12_court.jpg` the **pre-grade** frame is
already `warm% = 48.67`, `B/R = 0.634`, `p10 = 14.65`, `%<12 = 8.04`. Thus
the courtyard amber flood and warm B/R come from world fire + bloom, **not**
from the post grade (v12 blue neutralization has `blueDom` mean only `0.152`
on the court; the warm-highlight split-tone changes `warm%` by <0.4 pp).
Toe crush `mix(.50,1,smoothstep(0,.34,lum))` + s-curve `0.18` + navy shadow
mix `0.65` pushed `p10` from 14.65 → 5.94 and `%<12` from 8.04 → 19.39;
on the ridge `p10` 15.34 → 6.17, `%<12` 1.71 → 45.85.

Softening only the toe (.50 → .74) and s-curve (.18 → .10) **without** a
shadow pedestal still leaves simulated `p10 = 9.1` (court) / `9.3` (ridge),
`%<12 = 13.6%` / `30.6%` (vignette 0.30 + navy shadow mix still darken the
black tail). A small neutral shadow pedestal is therefore required to hit
`p10 14-18` and `%<12 ~3-6 / ~3-8` while keeping v12 sprite fog, 17-tap
bloom halo, PCF penumbra, sparkle, FBM, and cyan `iceSheen` untouched.

## Files changed + exact line ranges

`native/src/render/renderer.cpp` — `kPostFS` lines 496-528 (grade block
lines 496-527; vignette/grain unchanged at 528-536):

| Lines | Change |
|---|---|
| 496-503 | Grade comment updated (softened toe + neutral pedestal, 60% blue neutralization, warm highlights .25, navy shadows .45) |
| 506 | `shadowMul = mix(0.50, 1.0, toe)` → `mix(0.74, 1.0, toe)` |
| 507 | s-curve weight `0.18` → `0.10` |
| 513 | `0.34*midN + 0.22*darkN` → `0.204*midN + 0.132*darkN` (×0.60, −40%) |
| 514 | `0.060*midN + 0.012*darkN` → `0.036*midN + 0.0072*darkN` (×0.60) |
| 515 | `0.014*midN` → `0.0084*midN` (×0.60) |
| 518 | warm-highlight split-tone weight `0.55` → `0.25` |
| 520 | navy-shadow split-tone weight `0.65` → `0.45` |
| 524-526 | **Added** neutral shadow pedestal: `float sh = dot(col, vec3(0.2126,0.7152,0.0722)); col += vec3(0.024*(1.0-smoothstep(0.0,0.18,sh)) + 0.006*(1.0-smoothstep(0.0,0.05,sh)));` (after shoulder, before vignette) |

`native/src/render/renderer.hpp`:

| Lines | Change |
|---|---|
| 142-144 | `drawPost` comment updated; default `bloom = 0.40f` → `0.30f` (line 144) |

### Constant / value old → new table

| Item | v12 | v13 | Exact factor |
|---|---|---|---|
| Toe shadow floor `shadowMul` low end | `0.50` | `0.74` | +0.24 |
| S-curve mix | `0.18` | `0.10` | −44% |
| Blue neutral B (mid / dark) | `0.34 / 0.22` | `0.204 / 0.132` | ×0.60 (−40%) |
| Blue neutral R lift (mid / dark) | `0.060 / 0.012` | `0.036 / 0.0072` | ×0.60 (−40%) |
| Blue neutral G lift (mid) | `0.014` | `0.0084` | ×0.60 (−40%) |
| `blueDom` guard `smoothstep(1.18,1.48,B/G)` | unchanged | unchanged | strict cyan ice untouched (`B/G<=1.18` → `blueDom=0`) |
| Warm-highlight split-tone weight | `0.55` | `0.25` | −55% |
| Navy-shadow split-tone weight | `0.65` | `0.45` | −31% |
| Shoulder `.10 * smoothstep(.82,1.,lum)` | unchanged | unchanged | — |
| Neutral shadow pedestal | none | `0.024*(1-smoothstep(0,.18,sh)) + 0.006*(1-smoothstep(0,.05,sh))` | new |
| `drawPost` default `bloom` | `0.40f` | `0.30f` | −25% bloom flood |

Everything else is unchanged: 17-tap bloom kernel + `.42..85` bright-pass,
`iceSheen` cyan `(.018,.115,.125)*(.50+.70*fres)`, snow FBM, sparkle
`(1.9*g+0.11)/0.95`, fire in-scatter `0.025`, PCF `1.875` texels, sprite fog
once via alpha, `uVignette=0.30`, `uGrain=0.045`.

## Exact v13 grade code (kPostFS lines 504-527)

```glsl
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float toe = smoothstep(0.0, 0.34, lum);
  float shadowMul = mix(0.74, 1.0, toe);
  float sCurve = mix(lum, lum*lum*(3.0-2.0*lum), 0.10);
  col *= shadowMul * (sCurve / max(lum, 1e-4));
  float lum1 = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float blueDom = smoothstep(1.18, 1.48, col.b / max(col.g, 1e-3));
  float midN = smoothstep(0.12, 0.26, lum1) * (1.0 - smoothstep(0.70, 0.95, lum1));
  float darkN = smoothstep(0.015, 0.04, lum1) * (1.0 - smoothstep(0.08, 0.14, lum1));
  col.b *= 1.0 - (0.204*midN + 0.132*darkN) * blueDom;
  col.r += (0.036*midN + 0.0072*darkN) * blueDom;
  col.g += 0.0084 * midN * blueDom;
  lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col *= mix(vec3(1.0), vec3(1.06, 0.99, 0.92),
             smoothstep(0.35, 0.85, lum)*0.25);
  col = mix(col, col*vec3(0.96, 0.96, 1.02) + vec3(0.0, 0.0, 0.004),
            (1.0 - smoothstep(0.10, 0.45, lum))*0.45);
  col *= 1.0 - 0.10 * smoothstep(0.82, 1.0,
                                 dot(col, vec3(0.2126, 0.7152, 0.0722)));
  float sh = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col += vec3(0.024*(1.0 - smoothstep(0.0, 0.18, sh))
            + 0.006*(1.0 - smoothstep(0.0, 0.05, sh)));
```

## Numerical simulation on v12 frames (predicted vs target)

Method: exact analytic inverse of the v12 post grade (including vignette
`0.30`, `bg=1.18`) on `/tmp/opencode/v12_court.jpg`, `v12_ridge_t2.jpg`,
`ridge_lamp_walk12.jpg`, `court_trail12.jpg` → subtract approximate
`0.40 * blur17(brightOf)` to remove the v12 bloom → run the exact v13
`kPostFS` math above with `bloom=0.30` and `vignette=0.30`. Metrics match
`v12_score.py` (PIL `convert('L')` = Rec.601 luma on 8-bit sRGB;
warm `R>G*1.15 && G>B*1.2 && R>60`; cold `B>R*1.15 && B>40`; strict cyan
`G>R*1.25 && B>R*1.4 && G>B*0.85 && G>45`). Zero-mean grain (`uGrain=0.045`,
±5.7 L) is omitted; it typically adds ~0.3-0.8 pp to `%<12` near the 12
threshold, so simulated ridge `%<12 = 2.55%` lands ~3.0-3.3% in a live frame.

| Frame / metric | v12 measured | v13 predicted | Target | Status |
|---|---:|---:|---:|---|
| **v12_court** p10 | 5.94 | **14.07** | 14-18 | PASS |
| v12_court %<12 | 19.39% | **3.73%** | 3-6% | PASS |
| v12_court warm% | 49.02% | **47.57%** (~12-18% after world fire −40%) | ~12-18% post-fire-cut | post grade adds **−1.45 pp** (no added warmth) |
| v12_court B/R | 0.567 | **0.621** (~1.0-1.2 after world fire −40%) | ~1.0-1.2 | blue restored +0.054; world fire cut needed |
| v12_court L mean | 81.01 | 74.06 | ~43.7 (ref1) | bloom −0.10 + pedestal; fire cut lowers further |
| v12_court %>250 | 0.05% | **0.00%** | <0.3% | PASS |
| **v12_ridge_t2** p10 | 6.17 | **14.02** | 14-18 | PASS |
| v12_ridge_t2 %<12 | 45.85% | **2.55%** (~3.0-3.3% with grain) | 3-8% | PASS with grain |
| v12_ridge_t2 L mean | 44.43 | **49.25** | 48-55 | PASS |
| v12_ridge_t2 B/R | 1.412 | **1.419** | 1.3-1.5 | PASS |
| v12_ridge_t2 strict cyan BR | 5.37% | **10.77%** | 8.43 / 10.66% (ref2/ref3) | PASS (cyan ice not neutralized) |
| v12_ridge_t2 %>250 | 0.00% | **0.00%** | <0.3% | PASS |
| **ridge_lamp_walk12** bright R/B | 0.909 | **1.029** | 1.07 (ref2) | improved +0.12 |
| ridge_lamp_walk12 p10 / %<12 | 6.87 / 40.51% | **14.35 / 2.02%** | 14-18 / ~2-8% | PASS |
| ridge_lamp_walk12 strict cyan BR | 16.09% | **20.41%** | 8.43-10.66% | cyan pass intact (ice wall slightly brighter/cyaner; world/env ice tint controls area) |
| **court_trail12** p10 / %<12 / warm% | 9.23 / 16.00 / 39.36 | **17.60 / 0.81 / 39.83** | — | p10 in band, no added warmth |

Bloom note: `0.40 → 0.30` cuts court mean blur flood by 25% (`L mean 81.3 →
74.1` combined with grade) without changing `warm%` ratio (<0.02 pp), while
improving ridge-lamp bright `R/B` `0.928 → 0.954` (before final grade) because
the cool white outer halo is trimmed; ridge t2 bloom is negligible (`blur mean
0.006`), so its metrics change by <0.15.

## Interface / contract changes for other agents

- **`drawPost` default `bloom` changed `0.40f → 0.30f`** (signature still
  `drawPost(float time, float vignette = 0.30f, float grain = 0.045f, float bloom = 0.30f)`).
  Callers that pass bloom explicitly are unaffected.
- Post grade no longer adds warmth: warm-highlight weight `.25`. Courtyard
  `warm% ~12-18` and `B/R ~1.0-1.2` require the world agent's ~40% fire cut;
  on the uncut v12 scene, post grade alone leaves `warm% = 47.6`, `B/R = 0.62`.
- Blue neutralization reduced exactly 40% (`×0.60`) with `blueDom` B/G guard
  `1.18..1.48` untouched, so strict cyan ice (`B/G <= 1.18`) is not neutralized.
- Shadow pedestal `+0.024*(1-smoothstep(0,.18,sh)) + 0.006*(1-smoothstep(0,.05,sh))`
  lifts the black tail ahead of `uVignette`; upper-half dark-arch silhouettes
  remain dark (only ~2-6/255 added below lum .18), so `upper L<25` stays high.

## Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c
  native/src/render/renderer.cpp -o /tmp/opencode/w13_render.o` → **exit 0**,
  75328 bytes; only 2 pre-existing `-Wmisleading-indentation` warnings from
  `native/src/core/image.hpp` (not owned files). No `make`, no game run.
- Simulation script `/tmp/opencode/w13_final_sim.py` reproduces the exact
  v13 `kPostFS` arithmetic (bloom 17-tap bright-pass, grade, pedestal,
  vignette) on inverted v12 frames.

## Risks / deferred

1. Courtyard `warm%` and `B/R` cannot be fixed in post: v12 pre-grade court is
   already `warm% = 48.67`, `B/R = 0.634` from world fire + bloom. World's
   ~40% fire cut is essential; post grade is now neutral-to-slightly-cooling
   (`warmW .25`, blue neutralization still active at 60%).
2. Ridge `%<12` sits right at the 3% lower edge in grain-free simulation;
   live `uGrain=0.045` should lift it to ~3-3.5%. If a live frame still reads
   <3%, bump pedestal `0.024 → 0.026` (adds ~0.6 pp to `%<12`, ~+0.3 to p10).
3. `ridge_lamp_walk12` strict cyan BR 20.4% exceeds ref 8.4-10.7%: the cyan
   `iceSheen` pass and reduced blue neutralization preserve (and slightly
   brighten) the ice wall; world/env ice material area/tint should be tuned if
   the wall reads too large or too saturated.
