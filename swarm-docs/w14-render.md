# w14-render — round 14 shader grade calibration

Worktree `/tmp/opencode/wt/w12-render`, branch `w12-render`, merged `master`
`502f499` (v13 checkpoint) before editing. Owned files only:
`native/src/render/renderer.cpp`, `native/src/render/renderer.hpp`.
Compile-check target `/tmp/opencode/w14_render.o` (**exit 0**, 75832 bytes;
only 2 pre-existing `-Wmisleading-indentation` warnings in `core/image.hpp`).
No `make`, no game run.

Reviewed refs/frames: `refs/ref1.jpg`, `ref2.jpg`, `ref3.jpg`, `v13_court.jpg`,
`v13_ridge_t2.jpg`, `ridge_lamp_walk13.jpg`, `ridge_lamp_walk12.jpg`,
`court_trail13.jpg`, plus `w13-render.md`, `w13-world.md`, `NUMERIC-TARGETS.md`.

## 1. Exact v13 → v14 changes

`native/src/render/renderer.cpp` — `kPostFS`, grade block (lines 496–534):

| Lines | v13 | v14 | Rationale |
|---|---|---|---|
| 508 | `float shadowMul = mix(0.74, 1.0, toe);` | `float shadowMul = mix(0.77, 1.0, toe);` | Lifts the near-black tail (less toe crush) so `%<12` drops. At `lum→0`, dark multiplier 0.74 → 0.77 (+4.05% on dark values). |
| 522–528 (new) | — | **Warm highlight boost** (code below) | R/B +0.11..+0.19 on bright warm-ish lamp/fire pixels only. |
| 496–505 | grade comment | updated | Documents the toe .77 and gated boost. |

`native/src/render/renderer.hpp` lines 142–145: `drawPost` comment updated for
the split-tone warm highlight boost; **signature and defaults unchanged**
(`vignette=0.30f, grain=0.045f, bloom=0.30f`). No ABI/interface change.

### Exact v14 code (kPostFS lines 506–534)

```glsl
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float toe = smoothstep(0.0, 0.34, lum);
  float shadowMul = mix(0.77, 1.0, toe);          // v13: 0.74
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
  /* NEW: targeted warm highlight boost */
  float warmHi = smoothstep(0.45, 0.85, lum)
               * smoothstep(0.95, 1.05, col.r / max(col.b, 1e-3));
  col.r *= 1.0 + 0.06*warmHi;                     // up to R x 1.06
  col.b *= 1.0 - 0.06*warmHi;                     // up to B x 0.94
  col = mix(col, col*vec3(0.96, 0.96, 1.02) + vec3(0.0, 0.0, 0.004),
            (1.0 - smoothstep(0.10, 0.45, lum))*0.45);
  col *= 1.0 - 0.10 * smoothstep(0.82, 1.0,
                                 dot(col, vec3(0.2126, 0.7152, 0.0722)));
  float sh = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col += vec3(0.024*(1.0 - smoothstep(0.0, 0.18, sh))
            + 0.006*(1.0 - smoothstep(0.0, 0.05, sh)));
```

Warm highlight boost math / guards:
- `warmHi ∈ [0,1]`, exactly **0** unless `lum > 0.45` **and** `R > 0.95*B`
  (`smoothstep(0.95,1.05,R/B)` is strictly zero at `R/B ≤ 0.95`).
- At full `warmHi = 1`, `R/B` multiplies by `1.06 / 0.94 = 1.1277`.
- Strict-cyan ice has `G > 1.25R && B > 1.4R` → `R/B ≤ 0.571` → `warmHi = 0`
  (and typically `lum < .45` on the ice wall); dark blue snow has `lum < .35`
  → `warmHi = 0`. Both are untouched.
- Placed after the split-tone warm mix and before navy shadows / shoulder /
  pedestal / vignette, so the existing `.10` shoulder still caps highlights
  (`%>250L = 0.000` on all simulated frames, `%>250any ≤ 0.285`).

### Why the pedestal constant was NOT reduced (numerical correction)

The brief suggested `0.024→0.018, 0.006→0.004` and/or toe `.74→.77` to bring
`%<12` down. The pedestal is **additive** (it lifts shadows), so lowering it
darkens the black tail and *increases* `%<12`; the toe floor `mix(0.74,1,...)`
is a **dark multiplier**, so raising it to `.77` lifts shadows and *decreases*
`%<12`. Exact inversion/forward simulation on the v13 JPEGs confirms the sign:

| Diagnostic (toe .74, ped `.018/.004`) | v13 measured | Simulated |
|---|---:|---:|
| `v13_court` p10 / `%<12` (601 L) | 12.93 / 6.97 | **11.55 / 11.44** (worse) |
| `v13_ridge_t2` p10 / `%<12` (601 L) | 13.87 / 3.61 | **12.65 / 7.32** (worse) |

With the pedestal kept at `0.024/0.006` and only the toe raised `.74→.77`,
`%<12` drops as requested (court 6.97 → 5.66, ridge t2 3.61 → 2.48). The
pedestal constants are therefore left at v13 values; only the toe changes.

## 2. Simulation method

`/tmp/opencode/w14_final_sim.py` (helpers `w14_sim.py`, `w14_sweep.py`):
- Exact analytic inversion of the v13 `kPostFS` grade (vignette `0.30`,
  shoulder `.10`, navy-shadow mix `.45`, warm split-tone `.25`, blue
  neutralization `×0.60` with `B/G 1.18..1.48` guard, toe/s-curve bisection,
  additive pedestal `0.024/0.006`) on the v13 JPEGs recovers the post-bloom
  pre-grade display image; forward roundtrip error on v13 frames is
  `ΔL < 0.15`, `Δp10 < 0.04`, `Δ%<12 < 0.16 pp`, `ΔB/R < 0.006`.
  (JPEG 8-bit quantization makes the tiny `L>170` fire set on court noisy;
  its `brightRB` roundtrip is not meaningful.)
- `ridge_lamp_walk12.jpg` (v12 grade) inverted with the exact v12 grade
  (`w13_sim2.invert_grade`), bloom swapped `0.40 → 0.30` via the 17-tap
  bright-pass (`w13_final_sim.blur17`), then forward-graded with v14 math.
- Metrics match `v13_score.py`: `warm = R>G*1.15 && G>B*1.2 && R>60`,
  `cold = B>R*1.15 && B>40`, strict cyan
  `G>R*1.25 && B>R*1.4 && G>B*0.85 && G>45`, `brightRB = mean(R)/mean(B)`
  over `L>170`; both Rec.601 (`PIL convert('L')`) and Rec.709 luminance
  reported. Zero-mean grain (`uGrain=0.045`) is baked into the JPEG pixels.

## 3. Simulated before (v13) → after (v14) metrics

Rec.601 L unless noted. `pct250` = `L>250` %, `pct250any` = `any(R,G,B)>250` %.

| Frame / metric | v13 measured | **v14 simulated** | Δ | Ref / target |
|---|---:|---:|---:|---|
| **v13_court** p10 (601 / 709) | 12.93 / 12.80 | **13.17 / 13.11** | +0.25 / +0.31 | ref1 15.1, ~14–16 |
| `v13_court` `%<12` (601 / 709) | 6.97 / 6.89 | **5.66 / 6.47** | −1.30 / −0.42 | ref1 5.45, ~5.0 |
| `v13_court` `B/R` | 0.829 | **0.834** | +0.005 | ref1 1.092 (world fire/tint) |
| `v13_court` `warm%` | 13.38 | **13.44** | +0.06 | ref1 10.56 (world fire cut) |
| `v13_court` `%>250L` / `any` | 0.041 / 0.382 | **0.000 / 0.285** | −0.041 / −0.097 | <0.2 / <0.3 |
| `v13_court` upper-half `L<25` | 68.72 | **67.51** | −1.21 | dark arch intact (ref1 41) |
| **v13_ridge_t2** p10 (601 / 709) | 13.87 / 13.65 | **14.13 / 13.89** | +0.26 / +0.25 | ~14–16 |
| `v13_ridge_t2` `%<12` (601 / 709) | 3.61 / 3.66 | **2.48 / 3.35** | −1.13 / −0.30 | target ~4.0 (601) / 2.30 (ref2 709) |
| `v13_ridge_t2` `B/R` | 1.514 | **1.510** | −0.004 | ref2 1.22 (global blue; see §4) |
| `v13_ridge_t2` strict-cyan BR | 7.03 | **7.92** | +0.89 | ref2 8.43 / ref3 10.66 |
| `v13_ridge_t2` `%>250L` / `any` | 0.000 / 0.000 | **0.000 / 0.000** | 0 | <0.2 |
| **ridge_lamp_walk13** `L>170 R/B` | 0.860 | **0.972** | **+0.112** | ref2 1.072 (≥1.05 with world) |
| `ridge_lamp_walk13` `%>250L` / `any` | 0.013 / 0.064 | **0.000 / 0.003** | −0.013 / −0.061 | <0.2 |
| `ridge_lamp_walk13` `B/R` | 1.455 | **1.426** | −0.029 | ref2 1.22 |
| `ridge_lamp_walk13` strict-cyan BR | 17.12 | **17.45** | +0.33 | cyan wall preserved |
| `ridge_lamp_walk13` p10 / `%<12` | 14.15 / 2.84 | **14.42 / 1.86** | +0.27 / −0.98 | 14–16 / 2–8 |
| **ridge_lamp_walk12** `L>170 R/B` | 0.909 | **1.102** | **+0.194** | ref2 1.072 (PASS in band +0.12..+0.20) |
| `ridge_lamp_walk12` `%>250L` / `any` | 0.016 / 0.027 | **0.000 / 0.000** | −0.016 / −0.027 | <0.2 |
| `ridge_lamp_walk12` p10 / `%<12` | 6.87 / 40.51 | **14.62 / 1.75** | +7.75 / −38.76 | 14–16 / 2–8 |
| **court_trail13** p10 / `%<12` / `warm%` | 16.87 / 1.73 / 8.64 | **17.20 / 1.33 / 8.82** | +0.33 / −0.40 / +0.18 | no added warmth |

Warm-highlight gain summary (bright `L>170` R/B, pure shader grade):
`ridge_lamp_walk13` +0.112, `ridge_lamp_walk12` +0.194 — both in/near the
requested `+0.12..+0.20` band, with `%>250` well below 0.2 on every frame.
The v13 frame is the harder case because 98.5% of its `L>170` pixels have
post-grade `R ≤ 0.95B` (median R/B 0.863, 10–90% 0.79–0.924), so the strict
`R>0.95B` guard only passes 42.4% of bright pixels in pre-grade space.

### Combined with the world agent's spot/cone warming (proxy)

The world agent is warming spot+cone for v14. A proxy warm tint on the v13
lamp-lit pre-grade pixels (`R *= 1+amp*ss(.40,.75,lum)`,
`B *= 1-amp*ss(.40,.75,lum)`) before the exact v14 grade gives:

| World warm amp | v14 `L>170 R/B` | Gain vs v13 measured 0.860 | `%>250L / any` |
|---:|---:|---:|---:|
| 0.03 | 1.019 | +0.158 | 0.000 / 0.001 |
| 0.05 | **1.051** | **+0.190** | 0.000 / 0.001 |
| 0.07 | **1.088** | +0.228 | 0.000 / 0.001 |

So the shader boost + modest world spot/cone warming lands bright R/B at
≥1.05 (ref2 1.072) with essentially zero 250-clipping, while the shader alone
adds ~+0.08..+0.12 to that result.

## 4. Preserved contracts / handoff

- Unchanged in `kPostFS`: 17-tap weighted bloom kernel and `.42..85`
  `brightOf`, `uBloom` default `0.30`, cyan `iceSheen`
  `(.018,.115,.125)*(.50+.70*fres)`, snow FBM, sparkle `(1.9*g+0.11)/0.95`,
  fire in-scatter `0.025`, PCF `1.875` texels, sprite fog once via alpha,
  blue neutralization `×0.60` with `B/G 1.18..1.48` guard, warm split-tone
  `.25`, navy shadows `.45`, shoulder `.10`, pedestal `0.024/0.006`,
  `uVignette=0.30`, `uGrain=0.045`.
- `drawPost` signature/defaults unchanged; no caller changes required.
- **Global ridge blue (`B/R` 1.510 vs ref2 1.22) is intentionally untouched**:
  the warm boost's `lum>.45 && R>.95*B` guard exempts the blue snow and dark
  navy sky, so closing that remaining gap is a world/env (moon/ambient/snow
  tint) task or a separate blue-neutralization round. A naive blueW increase
  also pushes court `B/R` the wrong way (0.834 → 0.820 at blueW 1.0) for only
  −0.09 ridge B/R, so it was left at 0.60.
- Court `warm% 13.44` / `B/R 0.834` still require the world agent's fire
  tightening to reach ref1 `10.56 / 1.092`; post grade adds only +0.06 pp
  warmth.

## 5. Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c
  native/src/render/renderer.cpp -o /tmp/opencode/w14_render.o` → **exit 0**,
  75832 bytes, only 2 pre-existing `-Wmisleading-indentation` warnings in
  `native/src/core/image.hpp`.
- Simulation scripts: `/tmp/opencode/w14_sim.py`, `w14_sweep.py`,
  `w14_boost_sweep.py`, `w14_final_sim.py`.
