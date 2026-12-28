# Blender evaluation (stable decision)

## Verdict

**Adopt Blender-in-CI for static world content only (option A), gated on a
small glTF loader landing first; keep figures 100% code-procedural.** Blender
never runs on the dev box or on device: committed Python build scripts run
headless in GitHub Actions and emit `.glb` artifacts that are committed back,
so the on-device build stays reproducible with zero local Blender. Figures
stay pivot-rigged C++ (`scene/figure.cpp`) — a Blender-skinned figure would
force a skinning path this engine does not have, for no artistic need the
current stylized rig cannot meet. If no sculpted hero asset ever demands
hand authoring, option C (stay fully procedural) remains acceptable; the
loader is the only prerequisite either way.

## Evidence

Box state is now irrelevant to the proposal and is recorded only to close
the earlier framing: `which blender` finds nothing on this box, and per the
corrected proposal Blender is **not** installed here. (For the record, the
Debian trixie arm64 candidate `blender 4.3.2+dfsg-2` would pull 69 packages,
~98 MiB download / ~426 MiB installed by `apt` dry-run [measured]; snap and
flatpak are absent. None of that is needed under the CI proposal.)

What was verified for the CI proposal [documented, fetched 2026-12-28]:

- **Runners.** GitHub-hosted `ubuntu-latest`: private repos 2 vCPU / 8 GB RAM /
  14 GB SSD; public repos 4 vCPU / 16 GB / 14 GB. Default job timeout 360 min
  (`ubuntu-slim` is 15 min and unsuitable). A headless mesh-build + glTF
  export fits comfortably in 8 GB [estimate: low-poly scenes are seconds-scale
  and well under 1 GB; heavy sculpt/texture bakes would need measurement].
- **Install path.** The supported route is the official blender.org tarball,
  not apt/snap. Snap in GitHub Actions is unreliable (snapd hangs, installed
  binaries not root-owned). Existing actions do exactly the tarball route:
  `BradyAJohnston/setup-blender` (composite action: `actions/cache`-restored
  `blender-download.tar.xz`, `wget` with retries from
  `download.blender.org/release/Blender<base>/`, extract, add to `PATH`,
  `version` input defaulting to floating `latest`) and `Moguri/setup-blender`
  (prebuilt node action, pinned `blender-version` required). Pin an exact
  patch version (e.g. `4.3.2`) — never `latest` — or exports drift silently
  when the default moves. Cache the tarball with `actions/cache` keyed by
  version + `runner.os/arch`: the cache is 10 GB/repo with 7-day inactivity
  eviction [documented], and one tarball is ~355–369 MB (4.2.8:
  354,817,952 B; 4.3.2: 368,852,356 B; 4.4.3: 363,316,148 B [measured via
  HEAD]), so it fits easily; a cold run pays one ~350 MB download
  [estimate: ~1–3 min] plus extract.
- **Headless export.** `blender --background --factory-startup --python
  build_models.py --python-exit-code 1` is the standard CI batch shape, with
  `bpy.ops.export_scene.gltf(filepath=..., export_format='GLB')` [documented
  pattern]. `--python-exit-code` matters: without it a Python exception can
  exit 0. Exact wall time/memory for *this* project's scenes are
  [estimate] until the first real CI run measures them; do not quote numbers
  from other projects as ours.
- **Loader priors.** Header-only glTF parsers exist and are small enough to
  vendor: `cgltf.h` is 205,754 B [measured]; `tiny_gltf.h` is the ~1 MB-class
  C++ alternative with JSON dependency. Both stop at parsing — buffer/image
  upload into this engine's `Material`/`GpuMesh` is still our code (below).
  An image decoder is also required (no PNG/JPEG *decoder* exists today;
  `core/image.hpp` only *encodes* PNG): `stb_image.h` is 278,442 B [measured].
- **Current baseline** [measured]: binary 221,064 B; cold `make -B` ~38 s
  (single-translation-unit link model in `Makefile`); headless shot
  1.2–1.35 s. The procedural world is the thing any Blender path must beat
  or complement, not a strawman.

## Cost analysis

### CI pipeline shape

Committed input → CI → committed output. Two input choices:

- **Deterministic scripts (recommended):** `build_models.py` (seeded from
  `aa::Rng`-equivalent constants in Python) that builds meshes with `bpy`
  operators/modifiers and exports `.glb`. Scripts are diffable, reviewable,
  and re-runnable anywhere Blender exists; a pinned Blender version makes
  the output reproducible [estimate: glTF export is deterministic for a
  fixed script + version + scene traversal order; verify byte-stability on
  first adoption and then pin].
- **Hand-authored `.blend`:** opaque binary diffs, unreviewable, and the
  author's GUI state (undo history, viewport, addons) leaks into exports.
  Acceptable only if a human sculpts in the GUI on a real workstation —
  which contradicts a phone-class, headless-first workflow. If GUI authoring
  ever happens, the script-export step still runs in CI from the committed
  `.blend`, and the `.blend` is treated as a source asset with the same
  review cost as a binary asset anywhere.

The CI job checks out scripts/`.blend` sources, restores the cached pinned
tarball (~350 MB), runs the headless export, and commits (or attaches to the
release) the resulting `.glb` + any baked PBR PNGs. On-device and local
builds then consume only the committed artifacts — no Blender, no network,
same bytes every build. CI minutes: [estimate] single-digit minutes per run
(cache hit: extract + export; cache miss: + download), i.e. noise next to the
360-min job limit; the real budget question is the repo's included Actions
minutes on private repos [documented pricing is per-minute, rounded up].

### Loader (the decisive engine-side cost)

Static-props-only (option A) needs a **bounded** loader, but bounded does
not mean free. Today `aa::Mesh` is just `pos/nrm/uv/idx` (`render/geometry.hpp`)
and `aa::Material` holds GL ids + scalars (`render/renderer.hpp`); there is
no file consumer at all. A static glTF subset must provide:

1. GLB container + JSON parse (vendored `cgltf.h` or `tiny_gltf.h`), accessor/
   bufferView decoding into `Mesh` vectors. Coordinate fix-ups are mandatory
   and easy to get wrong silently: Blender is Z-up, glTF is Y-up (+Z forward),
   this engine is Y-up with figure front = −Z and `glFrontFace(GL_CW)`
   compensation in `renderer.cpp`. Export with `export_yup=True` and verify
   bbox/winding in a round-trip shot before trusting any asset.
2. Materials → `Material`: `pbrMetallicRoughness` baseColor factor/texture,
   metallic/roughness (glTF packs metalness in B, roughness in G of one
   texture; this engine mints separate albedo/normal/roughness `PBRSet`s
   from one height field in `assets/procedural_textures.cpp` — the mapping
   must be written, including sRGB-vs-linear flags via `uploadTexture`).
   Normal maps need no tangents: the shader derives TBN from derivatives
   (`dFdx/dFdy` in `renderer.cpp`), which glTF's tangent option must match.
3. Embedded/external images → decode (new `stb_image`-class dependency) →
   `Image` → `uploadTexture`. External `.bin`/PNG URIs should be rejected or
   resolved deterministically; embedded GLB buffers are the reproducible
   choice.
4. Scene/material mapping to the existing integer material ids in
   `scene/environment.cpp` (`kMatGround…kMatBanner`) or a new asset registry
   owned by `game/world` (the only GL-lifetime owner, per
   `docs/ARCHITECTURE.md`).

Rough size of the work [estimate]: a static-only loader + material/image
plumbing is a few hundred lines plus one vendored header and its license
file — days, not weeks, and it is testable headlessly like everything else
here (load → shot PNG). It is *not* a weekend throwaway: it is a permanent
maintenance surface (spec edge cases, version pinning, winding/sRGB bugs).

### Figures: why option B is rejected

`scene/figure.cpp` poses ~24 named pivot parts with hierarchical X-rotations
(`poseFigure`: arm→elbow, leg→knee, scarf tail sway), one material per part,
geometry already pivot-relative. A Blender figure would need either:

- **Skinning:** `JOINTS_0/WEIGHTS_0` attributes, a joint hierarchy, inverse
  bind matrices, and a new skinning VS path — replacing the working pivot
  poser, re-expressing walk-cycle/scarf-sway, and shadow/depth passes must
  skin identically. This is a second animation system to maintain forever.
- **Joint-hierarchy-without-skinning:** export each body part as a separate
  primitive under named nodes and drive node matrices from code — i.e.
  re-implementing `poseFigure` over glTF nodes. Possible, but then Blender
  bought nothing over `makeBox/makeCylinder` composition except GUI sculpting
  of the parts themselves.

Either way, option B's cost is dominated by the rig, not the parser. Given
the stylized low-poly brief (coats, cylinders, spheres — all shapes the
current generators already produce readably), there is no present artistic
requirement that code primitives cannot meet. Revisit only if figures need
sculpted anatomy, facial features, or cloth folds code cannot express.

### Artifact size on device

`.glb` bytes ship in the app bundle; `.blend` sources and the ~350 MB CI
tarball do not. Raw vertex cost is 32 B/vertex (pos+nrm+uv) + 4 B/index in
GPU buffers regardless of source [measured from `uploadMesh` buffer sizes];
a 5k-vertex arch is ~250 KiB raw, a 20k-vertex terrain chunk ~1 MB [derived].
The risk is uncontrolled tessellation/subdivision exports ballooning the
bundle — mitigate with tri-count budgets in the build script (assert in CI).
Optional Draco/meshopt compression would shrink artifacts but adds a decoder
to the tiny-footprint build; rejected unless budgets are blown.

### Determinism and iteration

- **Seeded world:** the world rebuilds from `aa::Rng` seeds (`docs/`
  `ARCHITECTURE.md`: all randomness seeded, shots reproducible). A committed
  `.blend` cannot be regenerated from a seed — new seeds produce *different
  code worlds* but *identical* Blender props. That asymmetry is fine for
  fixed hero props (arches, palisades) and wrong for terrain/scatter that
  must vary by seed: keep seeded generation in C++ (or mirror the seed
  algorithm exactly in the Python builder and commit the seed).
- **Iteration loop:** C++ edit → `make` (~seconds incremental; ~38 s cold)
  → 1.3 s headless shot, all on this box, no network. Blender path: edit
  script → push → CI (minutes, cache-dependent) → pull artifacts → shot.
  The CI loop is slower and asynchronous; it wins only when the edit is
  something the GUI/script does materially better (sculpting, bevels,
  principled-node authoring), not for parametric tweaks code already does.

### Middle options, honestly

- **(a) Static hero props in Blender, code figures (recommended A):** arches,
  broken columns, palisades, banners, rocks — anything rigid and fixed-seed.
  Procedural fallbacks stay in `environment.cpp` for variants/seeds the
  authored set doesn't cover. Pays the static loader once; figures untouched.
- **(b) Blender Python-scripted generation committed as `.py`:** this *is*
  option A's input form above. The genuinely distinct variant — scripts that
  regenerate the *seeded* world in Blender — duplicates `aa::Rng` semantics
  in Python and couples worldgen to a 350 MB CI tool for no gain over C++;
  not recommended.
- **(c) Stay 100% procedural:** zero new dependencies, world fully
  seed-regenerable, binary stays 221 KB-class. Legitimate default if the
  look stops asking for hand-authored silhouettes. The current
  `environment.cpp`/`figure.cpp` prove code primitives reach the brief.

## What would have to be true to switch

Recommendation: **A** (Blender-in-CI, static props only, scripted inputs,
committed `.glb` artifacts, code figures). Flip conditions:

- **A → C** if, after the static loader lands, authored props are not
  measurably better than the `environment.cpp` compositions (shot-diff
  review), or CI cache/export proves flaky/slow in practice. C is the
  fallback at every step — the loader is additive, never load-bearing for
  seeded content.
- **A → B** only if figures demonstrably need sculpted/organic forms code
  primitives cannot express *and* the project accepts funding a skinning
  path (loader + joint hierarchy + VS skinning + shadow correctness) as a
  permanent subsystem. "Blender is nicer to pose in" alone does not meet
  this bar; the walk cycle is already code-driven and shot-verified.
- **Prerequisites before any Blender asset merges (A):** pinned Blender
  version in CI (exact patch, cached tarball, `--python-exit-code 1`),
  Y-up/winding round-trip shot verified, tri/byte budgets asserted in the
  build script, material mapping (incl. metal/rough packing and sRGB flags)
  covered by a headless load-and-shoot test, and artifacts committed so
  on-device builds need no Blender and no network.
