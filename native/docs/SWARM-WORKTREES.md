# Swarm worktrees & integration protocol (Round 12)

## Ground rules

- Main tree `/root/After-Ash/native` is reserved for **integration builds and shots**.
  Each agent works only in its own git worktree `/tmp/opencode/wt/w12-<name>` (branch `w12-<name>`)
  and owns only the paths in the matrix below. Never edit another agent's files or note.
- Reference images and notes live in `/root/After-Ash/swarm-docs/`; shared read-first
  contract is `swarm-docs/README.md`, numeric score gates are `swarm-docs/NUMERIC-TARGETS.md`.
- **Do not run `make` or the game binary in a worktree.** Compile-check only to `/tmp/opencode/`
  if needed. Lookdev v11 constants are frozen in `docs/LOOKDEV-v11.md`.
- Every agent writes its own note `/root/After-Ash/swarm-docs/<agent>.md` before finishing:
  files changed + exact line ranges, constants old → new, interface/contract changes,
  compile/harness results, risks/deferred items. Read README + existing notes before editing.

## File ownership matrix

| Worktree / branch | Owned paths (under `native/`) |
|---|---|
| `w12-world` | `src/game/world.hpp`, `src/game/world.cpp` |
| `w12-render` | `src/render/renderer.hpp`, `src/render/renderer.cpp` |
| `w12-env` | `src/scene/environment.hpp`, `src/scene/environment.cpp` |
| `w12-ridge` | `src/scene/ridge.hpp`, `src/scene/ridge.cpp` |
| `w12-figure` | `src/scene/figure.hpp`, `src/scene/figure.cpp` |
| `w12-assets` | `src/assets/procedural_textures.hpp`, `src/assets/procedural_textures.cpp` |
| `w12-geometry` | `src/render/geometry.hpp`, `src/render/geometry.cpp` |
| `w12-snowmask` | `src/scene/snowmask.hpp/.cpp`, `src/scene/footprints.hpp/.cpp` |
| `w12-docs` | `native/docs/*` (documentation only, no source edits) |

Shared, unowned by any agent: `Makefile`, `src/main.cpp`, `src/core/*`,
`src/platform/headless_gl.*`, `index.html`.

## Integration checklist

1. **Read all notes first** in `/root/After-Ash/swarm-docs/*.md`; resolve cross-agent
   contract changes (material indices, snow-mask encoding, facing convention, cone budget)
   before merging. Branch file sets are disjoint, so merges are conflict-free *if* branches
   are based on the same v11 baseline (`47deb48`); use `git merge --no-ff` or cherry-pick
   into `/root/After-Ash/native` on `master`, and verify `git status` + `git diff --stat`
   show only owned paths from each branch.
2. **Force a full rebuild.** The Makefile has one target depending on all `SRCS`; it does not
   track files that land mid-build. If any source (especially `scene/figure.cpp` or a header)
   arrives while `make` is running, or after a prior build, run `make clean && make -B`
   in `/root/After-Ash/native` (cold `make -B` ≈38 s on this box). Never reuse a binary from
   a partial merge.
3. **Determinism md5 check.** Run the same shot twice with the same seed (and same `AA_SCENE`),
   plus the same script twice into two outdirs, and compare PNG checksums:
   ```
   md5sum shots-out/a.png shots-out/a_repeat.png
   ./afterash script script10court.txt /tmp/opencode/det_a
   ./afterash script script10court.txt /tmp/opencode/det_b
   diff -r /tmp/opencode/det_a /tmp/opencode/det_b
   ```
   Same seed + same script must produce bit-identical PNGs (fixed `1/120` s substeps,
   seeded `aa::Rng`, no time/rand seeds). Re-check for both `AA_SCENE` values; `snap`
   advances `1/60` s per capture and script chunks at `.016` s, so keep script files identical.
4. **Score gates (round 12).** From `swarm-docs/NUMERIC-TARGETS.md` (Rec.709 sRGB luminance):
   - courtyard: `warm% >= 6`, `p10 <= 20`, `%<12` in `2..6`, `%>250 < 0.3`
   - ridge: `p10 <= 22`, `cold% < 70`, `B/R <= 1.6`, strict-cyan BR quadrant `>= 5`, `%>250 < 0.3`
   - blizzard: elongated bright features `/100px >= 0.9`, headlamp beam `R/B >= 1.02`
   - qualitative: no smooth white ellipses, no clipped white cone blob, footprints readable
   Check both `shot` (`t=6` courtyard, `t=2` ridge at `360x720`) and `script` frames
   (`script10court`, `script10ridge`) against `swarm-docs/refs/` (ref1 courtyard; ref2/ref3 ridge).
5. **Lock the result.** Copy approved frames to `/root/After-Ash/shots-out/` with versioned
   names, update `docs/LOOKDEV-v11.md` only if constants intentionally changed, and record
   any new numeric targets in `swarm-docs/NUMERIC-TARGETS.md` (not another agent's note).
