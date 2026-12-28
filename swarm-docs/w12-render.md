# w12-render — round 12 renderer note

Worktree `/tmp/opencode/wt/w12-render`, branch `w12-render`.
Owned files only: `native/src/render/renderer.cpp`, `native/src/render/renderer.hpp`.
Read: `swarm-docs/README.md`, `NUMERIC-TARGETS.md`, `w12-docs.md`, all 7 ref/native
frames. No `make`/game runs; compile-check only to `/tmp/opencode/w12_render.o`.

## Files changed + exact line ranges

`native/src/render/renderer.cpp`:
| Lines | Region | Change |
|---|---|---|
| 168 | `snowFBM` comment | lacunarity doc 2.0 -> 2.03 (matches code; w12-docs item 6) |
| 381-387 | `iceSheen` (progSolid FS) | cyan-teal sheen `(.018,.085,.125)*(.45+.55*fres)` -> `(.018,.115,.125)*(.50+.70*fres)` (line 386) |
| 208-231 | `shadowVisibility` (progSolid FS) | PCF radius 1.5 -> 1.875 texels (1.25x penumbra); bias/receiver offset unchanged |
| 286 | fake AO comment | "no shadow maps in v1" -> "supplements moon PCF shadow map" |
| 317-321 | point-light loop (progSolid FS) | warm fire in-scatter haze on point slot 0, coefficient 0.025 |
| 368-373 | sparkle block (progSolid FS) | glint intensity ~25% lower (2.5, 0.15, cap 1.2 -> 1.9, 0.11, cap 0.95) |
| 457-462 | `brightOf` (kPostFS) | bloom bright-pass `smoothstep(.55,.95)` -> `smoothstep(.42,.85)` |
| 468-491 | `kPostFS` bloom taps | 9 taps -> 17 taps (+outer halo ring), weights renormalized to 1.000 |
| 493-519 | `kPostFS`, inserted after bloom (line 492) and before vignette (line 520) | painterly grade: shadow-floor crush + S-curve + blue-cast neutralization + split-tone + highlight shoulder |
| 595-602 | `kSpriteFS` | removed `vFogFade` from `colDisp`; additive sprites fade once via alpha |

`native/src/render/renderer.hpp`:
| Lines | Change |
|---|---|
| 87 | `progPost` comment mentions split-tone grade |
| 134-144 | `drawPost` doc comment updated (17-tap bloom + grade). **Signature and defaults unchanged** (line 144). |

## Constant / value old -> new table

| Item | Old (v11) | New (v12) | Line |
|---|---|---|---|
| Moon PCF tap spacing `tx` | `uShadowTexel * 1.5` | `uShadowTexel * 1.875` (1.25x) | 224 |
| PCF bias / receiver offset | `clamp(.0012+.004*slope,0,.01)` / `nrm*(.02+.06*slope)` | unchanged | 216, 221 |
| Fire in-scatter (point 0) | none | `col += uPointColor[i]*att*0.025` | 321 |
| Snow sparkle glint | `(2.5*g + 0.15)`, clamp `1.2` | `(1.9*g + 0.11)`, clamp `0.95` (~-25%, threshold `.996..1.0` unchanged) | 372-373 |
| `uSnowSparkle` / `isSnowMaterial()` gate | `uSnowSparkle > 0.001` | unchanged (no `uSparkleAmt` added) | 124 |
| Bloom bright-pass | `smoothstep(.55,.95,lum)` | `smoothstep(.42,.85,lum)` | 461 |
| Bloom kernel | 9 taps: `.294 / .118 / .059` | 17 taps: center `.248`, ±2px axis `.099`, ±3px diag `.049`, ±6px axis `.025`, ±10px diag `.015`; sum `1.000` | 474-490 |
| Bloom default | `0.40f` | `0.40f` (unchanged) | hpp:144 |
| Additive sprite fog | `fragColor = vec4(colDisp*vFogFade, a)` | `fragColor = vec4(colDisp, a)` (`a = t.a*uOpacity*vFogFade`) | 598-602 |
| v11 snow FBM | scale `3.1`, `N-=grad*.13`, `albedo*=(.965+.07*hc)` | unchanged | 275-283 |
| `iceSheen` (final micro-fix) | `vec3(.018,.085,.125)*(.45+.55*fres)` (G/B .68, blue-dominant) | `vec3(.018,.115,.125)*(.50+.70*fres)` (G/B .92, cyan-teal, Fresnel-boosted) | 381-387, exact new shader line **386** |

## Exact grade code (kPostFS lines 493-519, insertion after bloom line 492)

Display-referred, before vignette/grain, after bloom:

```glsl
  float lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float toe = smoothstep(0.0, 0.34, lum);
  float shadowMul = mix(0.50, 1.0, toe);
  float sCurve = mix(lum, lum*lum*(3.0-2.0*lum), 0.18);
  col *= shadowMul * (sCurve / max(lum, 1e-4));             // (1) hue-preserving toe crush
  float lum1 = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float blueDom = smoothstep(1.18, 1.48, col.b / max(col.g, 1e-3));
  float midN = smoothstep(0.12, 0.26, lum1) * (1.0 - smoothstep(0.70, 0.95, lum1));
  float darkN = smoothstep(0.015, 0.04, lum1) * (1.0 - smoothstep(0.08, 0.14, lum1));
  col.b *= 1.0 - (0.34*midN + 0.22*darkN) * blueDom;        // (2) blue-cast neutralization
  col.r += (0.060*midN + 0.012*darkN) * blueDom;
  col.g += 0.014 * midN * blueDom;
  lum = dot(col, vec3(0.2126, 0.7152, 0.0722));
  col *= mix(vec3(1.0), vec3(1.06, 0.99, 0.92),
             smoothstep(0.35, 0.85, lum)*0.55);              // (3a) warm amber highlights
  col = mix(col, col*vec3(0.96, 0.96, 1.02) + vec3(0.0, 0.0, 0.004),
            (1.0 - smoothstep(0.10, 0.45, lum))*0.65);       // (3b) deep navy shadows
  col *= 1.0 - 0.10 * smoothstep(0.82, 1.0,
                                 dot(col, vec3(0.2126, 0.7152, 0.0722))); // (4) soft shoulder
```

Design notes:
- (1) scales all channels by a luma ratio, so hue is preserved; `shadowMul`
  reaches 1.0 at `lum >= .34`, so fire/lamp highlights above .34 are untouched
  (S-curve only adds ~+2% at .8 and <+1% above .95).
- (2) `blueDom` uses `B/G` so true teal ice (`B/G <= 1.18`) is untouched and
  stays cyan; mid-band blue snow (`lum1 .12-.70`) loses 34% of excess blue
  with small R/G lift; dark navy sky (`lum1 ~.05-.08`) loses only 22% B,
  keeping its navy hue at ~B/R 1.75 instead of 2.76.
- (3) split-tone follows the original brief's shape, with shadow B multiplier
  softened from 1.10 to 1.02 (and R/G 0.86/0.94 -> 0.96/0.96) so the shadow
  grade stops amplifying the ridge blue cast while still cooling shadows.
- (4) prevents hard clipping of headlamp cores (no flat white blob).

### Predicted numeric effect (exact math simulated on v10 frames)

Simulation applies the exact GLSL grade above to the already-post-processed v10
JPEGs (double vignette/grain slightly biases p10 up by ~0.5–1.0 in a real frame):

| Frame | p10 | %<12 | %>250 | B/R | cold% | upper L<25 |
|---|---:|---:|---:|---:|---:|---:|
| v10_court base -> grade | 27.6 -> **14.9** | 0.08 -> **3.20%** | 0.04 -> **0.00%** | 1.58 -> **1.28** | 76.85 -> **34.36%** | 9.4 -> 68.3% |
| v10_ridge_t2 base -> grade | 30.6 -> **17.2** | 0.00 -> **0.37%** | 0.00 -> **0.00%** | 2.37 -> **1.43** | 99.56 -> **43.86%** | 0.4 -> 65.4% |
| ridge_lamp_walk10 base -> grade | 31.8 -> **18.1** | 0.00 -> **0.44%** | 3.55 -> **0.00%** | 1.90 -> **1.36** | 95.02 -> **54.19%** | 0.2 -> 52.4% |
| court_trail10 base -> grade | 28.6 -> **15.6** | 0.00 -> **1.69%** | 0.08 -> **0.00%** | 1.78 -> **1.43** | 88.52 -> **37.48%** | 4.1 -> 70.0% |

Acceptance-gate check against `NUMERIC-TARGETS.md` (baseline simulation):
p10 <= 20 PASS, courtyard %<12 2-6 PASS, %>250 < 0.3 PASS, ridge B/R <= 1.6
PASS, ridge cold% < 70 PASS. Sky mean sRGB goes from `(16.5,29,46)` to
`(11.7,15.7,20.6)` (deep navy, B/R 1.75). Court fire top-1% warm highlight
goes `(199,160,108)` -> `(203,160,105)` (preserved, slightly warmer); ridge
lamp top-1% stays at same luminance (121.3 -> 121.8).

## Interface / contract changes for other agents

- **None.** `drawPost(float, float=0.30f, float=0.045f, float=0.40f)` signature,
  bloom default `0.40`, `Material` fields (`snowSparkle`, `useSnowMask`,
  `iceSheen`), shadow FBO, RH `lookAt`/`GL_CCW`, frustum planes and snow-mask
  unit-4 `vec2(u,1-v)` sampling are all unchanged. 3-arg callers work as before.
- World agent: additive sprite fog double-fade is fixed, so blizzard streaks and
  flame/ember sprites will be notably brighter at distance (`vFogFade` applied
  once instead of `vFogFade²`). Re-tune sprite opacity if blizzard becomes too dense.
- World agent: HDR flame/ember tints (~2.4-3.6) will now bloom via `.42..85`
  bright-pass and the outer halo ring; fire in-scatter (`0.025 * uPointColor[0]*att`)
  adds a small warm ground fill near fire slot 0 without any new uniform.

## Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c
  native/src/render/renderer.cpp -o /tmp/opencode/w12_render.o` -> **exit 0**,
  74792 bytes; only 2 pre-existing `-Wmisleading-indentation` warnings from
  `native/src/core/image.hpp` (not our files). No `make`, no game run.
- Final cyan micro-fix compile-check: same command to
  `/tmp/opencode/w12_render_cyan.o` -> **exit 0**, 74992 bytes, same 2
  pre-existing warnings. Simulated sheen-only ACES + post grade G/B goes
  from 0.746–0.859 (strict-cyan fails at fres=0 and fres=1) to 0.915–0.966
  (strict-cyan `G>0.85B` passes for all fres in 0..1, G>45).
- `git status` in worktree: only the two owned files modified.

## Risks / deferred

1. **Courtyard warm% >= 6 not achievable in post alone**: v10_court warm% is
   1.76 and our grade keeps it ~1.73; enlarging the warm fire pool requires
   the world/lighting agent's fire range/intensity and ground bounce work.
2. **Ridge %<12 ~0.4% on v10 baseline** (ref2 2.3%, ref3 11.08%): p10 lands in
   target, but deep-black tail is thin because v10 has almost no sub-18 pixels;
   env/world scene contrast (dark arch silhouettes, shadowed slopes) needed for
   the full %<12 and `upper-half L<25 ~41%` target. Our grade drives uniform
   v10 sky below 25 across ~65-70% of the upper half (overshoot of 41%) — that
   is a uniform-sky artifact, not a post-pass defect; a sky gradient from the
   environment agent will let both metrics land together.
3. **3x3 PCF with 1.875 spacing and NEAREST depth**: slightly sparser tap
   coverage than 1.5 spacing; on a 2048 shadow map the gap is ~1–2 cm world,
   not expected to alias visibly, but if banding appears on close-up rock
   shadows, either restore 1.5 or switch the depth texture to GL_LINEAR.
4. **Blue-cast neutralization guard**: the new cyan sheen has `B/G = 1.087`
   (< 1.18), so `blueDom = 0` and cyan ice is untouched by neutralization;
   only ice tints with `B/G > 1.18` would be partly desaturated. Strict-cyan
   predicate (`G > B*0.85`) benefits on v10 frames (0.03% -> 7.48% on lamp
   frame); check the new teal ice wall once integrated and raise `bg0` if it
   looks grey.
5. **No `uSparkleAmt` uniform added**: sparkle intensity reduced at the glint
   expression while keeping `uSnowSparkle` as the snow-model gate. Ground
   `mat0` (`useSnowMask`) still uses non-snow shading, matching v11.
