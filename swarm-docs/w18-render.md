# w18-render — Cheap god rays (half-res screen-space radial light shafts)

Branch `w12-render` @ `/tmp/opencode/wt/w12-render`, merged `master 50ed833`
(fast-forward, no conflicts). Owned/changed files: **only**
`native/src/render/renderer.cpp` and `native/src/render/renderer.hpp` (+258 / -1 lines).
No new geometry, no depth prepass, no other files touched. Coordinator wires
`world.cpp`.

## 1. Why it is cheap

The shafts are a **2-pass, half-resolution, screen-space post effect** built
from the display-space scene copy `drawPost` already makes (`postTex`):

| Pass | Target | Shader | Work per pixel |
|---|---|---|---|
| 1 — occlusion source | `384×216` RGBA8 | `kGodRayOccFS` (`progGodOcc`) | 1 `texture()` from `postTex` (early-out to 0 taps outside radial gate `dist>0.62`) |
| 2 — radial shaft blur | `384×216` RGBA8 | `kGodRayBlurFS` (`progGodBlur`) | 14 taps toward `godRayScreenPos`, decay `0.94^i` |
| 3 — composite | full-res `drawPost` | `kPostFS` (`progPost`) | 1 bilinear tap on the half-res blur, only for `lum<0.45` pixels |

Two lazily-sized half-res RGBA8 texture+FBO pairs, CLAMP_TO_EDGE + LINEAR,
allocated on first use / viewport resize, released in `shutdown()`. If either
program or FBO is incomplete, `godRaysDisabled` latches and the renderer falls
back cleanly (no shaft passes, `uGodRay=0`, no GL errors, no retry spam).
State (FBO binding, viewport, depth/blend/cull/masks, active texture) is saved
and restored around the ray passes.

## 2. Exact API contract (for `world.cpp` / coordinator)

In `aa::Renderer` (`native/src/render/renderer.hpp`), all no-GL-call setters:

```cpp
float godRayStrength = 0.f;                       // default OFF (bit-identical to v17)
float godRayScreenU = 0.5f, godRayScreenV = 0.7f; // GL UV, (0,0)=bottom-left
Vec3  godRayTint{1.0f, 0.62f, 0.30f};             // warm courtyard fire
void  setGodRays(float strength);                  // clamps negatives to 0
void  setGodRayScreenPos(float u, float v);        // screen UV of fire/lamp
void  setGodRayTint(const Vec3& tint);             // optional (neutral-warm ridge lamp)
```

`drawPost()` signature is unchanged:
`drawPost(float time, float vignette = 0.30f, float grain = 0.045f, float bloom = 0.30f, float stipple = 0.020f)`.
`drawGodRays(int W, int H)` is an internal helper called by `drawPost` after
`postTex` receives the framebuffer copy.

### Uniforms

| Uniform | Program | Cached location | Upload site | Value |
|---|---|---|---|---|
| `uScene` | `progGodOcc` | `gGodOccLocs.scene` | `drawGodRays` | `postTex` on unit 0 |
| `uOcc` | `progGodBlur` | `gGodBlurLocs.occ` | `drawGodRays` | `godOccTex` on unit 0 |
| `uLightPos` | `progGodOcc`, `progGodBlur` | `gGod*Locs.lightPos` | `drawGodRays` | `(godRayScreenU, godRayScreenV)` |
| `uAspect` | `progGodOcc`, `progGodBlur` | `gGod*Locs.aspect` | `drawGodRays` | `W / H` (isotropic UV metric) |
| `uGodRayTex` | `progPost` | `PostLocs::godRayTex` (init `=1`) | `drawPost` | `godBlurTex` on unit 1 (`postTex` when off) |
| `uGodRayTint` | `progPost` | `PostLocs::godRayTint` | `drawPost` | `godRayTint` |
| `uGodRay` | `progPost` | `PostLocs::godRay` | `drawPost` | `godRayStrength`, or `0.f` when FBOs/programs unavailable |

All v15/v16/v17 uniforms (`uFireShadow*`, `uShadow*`, `uSoftEdge`, `uColdMix`,
`uAurora`, etc.) are untouched. `uAurora` stays at `0.75f` from `World::init`.

### Projecting the fire / lamp to screen UV

`World::stepAndDraw` already computes `Mat4 vp = proj * view;` immediately
before `renderer.beginFrame(vp, lights)` (world.cpp:965). `Mat4::transformPoint`
divides by `clip.w`, so check `w > 0` first to avoid inverting points behind
the camera:

```cpp
static bool projectToUv(const Mat4& vp, const Vec3& p, float& u, float& v){
  float cw = vp.m[3]*p.x + vp.m[7]*p.y + vp.m[11]*p.z + vp.m[15];
  if(cw <= 0.01f) return false;
  Vec3 ndc = vp.transformPoint(p);            // [-1,1] clip NDC
  u = ndc.x * 0.5f + 0.5f;                    // GL UV: (0,0) bottom-left
  v = ndc.y * 0.5f + 0.5f;
  return true;
}
```

Call this once per frame **after** `Mat4 vp = proj * view;` and **before**
`renderer.drawPost(...)` (the UV is pure CPU math, no GL calls). For the
courtyard the source is the fire core; for the ridge it is the hero headlamp
lamp head. If projection fails (light behind camera), set strength `0.f` for
that frame rather than passing a wild UV.

### Recommended per-scene wiring

```cpp
/* In World::init (mirrors renderer.setAurora(0.75f)): */
renderer.setGodRayTint({1.0f, 0.62f, 0.30f});  /* courtyard fire default */

/* In World::stepAndDraw, after `Mat4 vp = proj * view;`:
   Courtyard fire (warm amber shafts through the arch): */
if(!ridgeMode){
  Vec3 fireLight = lights.points[0].pos;       // {env.firePos.x + flick jitter, ~0.75, env.firePos.z}
  float u, v;
  if(projectToUv(vp, fireLight, u, v)){
    renderer.setGodRayScreenPos(u, v);
    renderer.setGodRayTint({1.0f, 0.62f, 0.30f});
    renderer.setGodRays(0.80f);                // 0.7..0.9 range
  } else renderer.setGodRays(0.f);
}
/* Ridge lamp (neutral-warm, subtle): */
else if(lampOn){
  Vec3 lampPos = heroPos + facing * 0.18f + Vec3{0, 1.58f, 0}; // same as drawLampCones/drawParticles
  float u, v;
  if(projectToUv(vp, lampPos, u, v)){
    renderer.setGodRayScreenPos(u, v);
    renderer.setGodRayTint({1.0f, 0.82f, 0.55f});
    renderer.setGodRays(0.45f);                // 0.4..0.55 range
  } else renderer.setGodRays(0.f);
}
else renderer.setGodRays(0.f);
```

Note `lights.points[0].intensity` is zeroed in ridge mode (world.cpp:809), so
gating courtyard shafts on `!ridgeMode` avoids stray rays from an off fire.
The default `(0.5, 0.7)` UV is a safe fallback even if the coordinator does
not project yet — it sits near the fire in the locked courtyard framing.
Optional fade with `lights.points[0].intensity` (`0.8f * clamp(intensity/7.2f, 0.5f, 1.15f)`)
is cheap if flicker-linked shafts are desired; the effect is deterministic
when driven by the existing deterministic `t`/`flick` values.

## 3. Shader implementation

**Pass 1 — `kGodRayOccFS`** (half-res, height-normalised distance
`d = (vUv - uLightPos) * vec2(uAspect, 1.0)`):

- `if(dist > 0.62) return black;` — no texture tap outside the light's halo.
- `bright = smoothstep(0.42, 0.72, lum)` (threshold ~0.45 on display luminance).
- `warm = mix(0.45, 1.0, smoothstep(0.95, 1.18, c.r/max(c.b,1e-3)))` — firelit
  warm pixels weigh full, cold blue snow only 45%.
- `gate = 1.0 - smoothstep(0.16, 0.62, dist)` — radial gate around the source.
- `core = exp(-dist*dist*85.0) * 0.85` — soft radial glow at the source itself.
- `occ = clamp(bright*warm*gate + core, 0, 1)` written to RGB (monochrome
  occlusion scalar, so tint is applied once in the composite). Dark sky and
  arch silhouettes stay exactly 0, which is what cuts the shafts in pass 2.

**Pass 2 — `kGodRayBlurFS`** (half-res, 14 taps):

- Height-normalised coordinates `p = (vUv.x*uAspect, vUv.y)`, `L = (uLightPos.x*uAspect, uLightPos.y)`,
  `delta = (L - p) * (0.75/14.0)` so steps are isotropic on any aspect ratio.
- March `s += delta` 14 times with `decay = 0.94^i`; break if `s` leaves
  `[0,uAspect] × [0,1]` (no CLAMP_TO_EDGE smear). `shaft = sum / wsum` — the
  normalised visible-light fraction along the ray, so an occluder between
  pixel and source zeroes taps behind it and cuts a clean shaft.
- Fully deterministic: no time jitter, no frame-counter noise, no dither.

**Composite — `kPostFS`**, inserted after the bloom block and before the
painterly grade (so shafts get the same grade/vignette/grain as the sky):

```glsl
if(uGodRay > 0.001){
  float grLum  = dot(col, vec3(0.2126, 0.7152, 0.0722));
  float grGate = 1.0 - smoothstep(0.36, 0.45, grLum);
  if(grGate > 0.001){
    float shaft = texture(uGodRayTex, vUv).r;
    col += uGodRayTint * (shaft * (uGodRay * 0.18 * grGate));
  }
}
```

`grGate == 0` for `lum >= 0.45`, so snow, fire core, headlamp pool and lit
hero never clip from shafts; the bilinear upsample of the half-res target is
the only extra full-res texture tap (and it is skipped entirely for bright
pixels and whenever `uGodRay == 0`).

## 4. Measured cost estimate & probe (768×432)

Half-res target = `384×216 = 82,944` pixels.

| Item | Taps | Formula @ 768×432 |
|---|---|---|
| Pass 1 occlusion | `≤ 82,944` (1/px, early-out on `dist>0.62` typically ~35–45% of half-res) | `82,944 × 1` |
| Pass 2 radial blur | `14 × 82,944 = 1,161,216` (fewer near screen edges via bounds break) | `82,944 × 14` |
| **Half-res shaft generation total** | **≤ 1,244,160 taps** | **well under the 1.3M budget** |
| Pass 3 composite (full-res) | 1 bilinear tap/px only where `uGodRay>0 && lum<0.45` (probe: ~45% of frame = ~149k; absolute worst case `331,776`) | `331,776 × gate` |

No extra 3D geometry, no depth prepass, no full-res blur, no mip chain;
2 extra fullscreen triangles + 1 post-pass branch. `glFinish` timing on Mesa
llvmpipe (CPU rasteriser, GLES 3.2, `/tmp/opencode/w18_godray_probe.py`):
`godOff = 537.9 ms / 10 frames`, `godOn = 659.9 ms / 10 frames` →
**+12.2 ms/frame on CPU software rasterisation** (+22.7% of post cost). On a
hardware GPU this is a sub-millisecond additive cost; the default `0.f` adds
zero passes and zero taps.

### Functional probe results (synthetic 768×432 scene: sky, fire at `(0.5,0.7)`, dark arch pillar, cold snow swatch)

- Both half-res FBOs `384×216` report `GL_FRAMEBUFFER_COMPLETE` (`0x8CD5`).
- `uGodRay = 0` output is **bit-identical** (`0` differing bytes out of
  `768×432×4`) to the pre-w18 `kPostFS` run through the same pipeline.
- At `godRayStrength = 0.8`, warm tint `{1.0,0.62,0.30}`, `uAurora = 0.75`:
  peak `ΔLum = +0.1276`, mean `ΔLum = +0.00453`, `44.82%` of pixels receive
  shafts; `snowChanged = 0`, `fireChanged = 0` (bright-pixel gate holds).
- Unoccluded corridor up-right of the fire: `ΔLum = +0.0700` near source,
  falling to `+0.0288`, `+0.0157`, `+0.0078` with distance.
- Arch-shadowed corridor left of the pillar: only `+0.0039..+0.0008`
  (stipple/grain noise floor) — geometry cleanly cuts the shafts.
- Full-scene courtyard shot (`afterash shot ... 6 768 432`, default rays off)
  is **byte-identical** to the `HEAD` baseline shot.

## 5. Preserved features

Every existing stage is unchanged and gated when `godRayStrength == 0`:
v15 fire point-shadow map (1024/512 fallback), 5×5 moon PCF, height parallax
+ crevice AO, `softEdge`/`coldMix` ground snow patches, snow micro-relief /
wrap scatter / sparkle, `iceSheen`, world snow mask, v17 aurora, FBM, stipple,
17-tap bright-pass bloom, split-tone grade, vignette, film grain, and all
`drawPost` defaults. `init()` remains non-fatal if optional programs fail.

## 6. Verification

- `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/renderer.cpp -o /tmp/opencode/w18_render.o`
  → exit 0, `103408` bytes; only the 2 pre-existing `-Wmisleading-indentation`
  warnings in `native/src/core/image.hpp`.
- `python3 /tmp/opencode/w18_glsl_check.py` (Mesa GLES 3.2 surfaceless EGL):
  all **7** programs compile and link OK (`progSolid`, `progFlat`, `progSprite`,
  `progDepth`, `progPost`, `progGodOcc`, `progGodBlur`); all new uniforms live
  in their linked programs (`uGodRayTex`, `uGodRayTint`, `uGodRay`, `uLightPos`,
  `uAspect`, `uScene`, `uOcc`).
- Full native build/link with `Makefile.opt` → `/tmp/opencode/w18_afterash` OK;
  courtyard shot byte-identical to baseline.
- `python3 /tmp/opencode/w18_godray_probe.py` → results in §4.

## 7. Post-merge bug fix — first-frame shaft composite (`f69c6ae` → working tree)

**Reported bug**: `drawPost` gated `drawGodRays()` on `godRaysReady`, which was
only set to `true` *inside* `drawGodRays()` after the gate; on frame 1 (single
`shot` run, or first frame of `script` mode) `godOn` was always `false`, so
shafts only appeared from frame 2 onward. A second latent bug surfaced during
the fix verification: lazy half-res FBO creation called `makeColorTarget`,
which bound `GL_FRAMEBUFFER, 0` and clobbered the caller's READ/DRAW FBO on
the first frame (`GL_INVALID_OPERATION 0x0506`, post triangle drawn to default
FBO instead of the caller's FBO).

**Exact fix lines** (`native/src/render/renderer.cpp`, `renderer.hpp` comment):

| Lines | Change |
|---|---|
| `renderer.cpp:1235-1267` | `makeColorTarget()` now saves/restores `GL_FRAMEBUFFER_BINDING` and `GL_TEXTURE_BINDING_2D` instead of binding FBO 0 / texture 0; prevents clobbering `drawPost`'s READ/DRAW FBO during lazy creation on frame 1 or resize. |
| `renderer.cpp:1467, 1626-1634` | `init()` sets `godRaysReady = (progGodOcc != 0 && progGodBlur != 0 && postVao != 0)` and `godRaysDisabled = !godRaysReady` once both ray programs and the fullscreen VAO are valid. Half-res FBOs remain lazily allocated by `drawGodRays` (tracked by `godW`/`godH`). Missing program/VAO ⇒ `godRaysReady=false`, `godRaysDisabled=true`. |
| `renderer.cpp:1652-1653` | `shutdown()` resets `godRaysReady=false`, `godRaysDisabled=false` (unchanged). |
| `renderer.cpp:2020-2043` | `drawGodRays()` saves `savedFBO`/`savedVP` **before** lazy FBO creation; on incomplete FBO sets `godRaysReady=false`, `godRaysDisabled=true`, restores `savedFBO` and returns; on success sets `godW=gw`, `godH=gh`, `godRaysReady=true`. |
| `renderer.cpp:2109-2119` | `drawPost()` computes `godOn` from `godRayStrength > 0 && !godRaysDisabled && progGodOcc && progGodBlur && postVao && postTex` (**no `godRaysReady` precondition**), calls `drawGodRays(W, H)` to create FBOs and render shafts, then sets `godOn = godRaysReady` so an incomplete FBO disables the composite. |
| `renderer.hpp:140` | Clarified `godRaysReady` comment (programs+VAO valid in `init`, half-res FBOs lazily allocated). |

**Verification of the fix**:

- Compile: `g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Inative/src -c native/src/render/renderer.cpp -o /tmp/opencode/w18_render_fix.o` → exit 0, `103504` bytes (only the 2 pre-existing `image.hpp` warnings).
- GLSL link check: `python3 /tmp/opencode/w18_glsl_check.py` → all 7 programs compile/link OK, all uniforms live.
- First-frame harness (`/tmp/opencode/w18_firstframe_test.cpp`, real `HeadlessGL` + `Renderer`, single `drawPost` call, 768×432):
  - `after init: godRaysReady=1, godRaysDisabled=0, progGodOcc=18, progGodBlur=21, godW=0`.
  - `strength=0.8`: `glError=0x0000`, `godW=384, godH=216` on frame 1; shaft probe `(420,110)` `(14,29,44)` → `(33,43,57)` (`ΔLum +0.0588`); fire probe `(390,130)` unchanged `(255,175,88)`; frame FNV1a `6c090716`.
  - `strength=0.0`: `godW=0`, no FBOs allocated, frame FNV1a `69c05be7` (unchanged from pre-fix baseline → bit-identity preserved).
- Full-scene default-off courtyard shot with fix object linked: `cmp` byte-identical to `HEAD` baseline.
