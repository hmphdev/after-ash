# w17 — Makefile optimization (per-TU objects + header deps)

Deliverable: `/root/After-Ash/swarm-docs/Makefile.opt` (ready to copy over `native/Makefile`).
No source files, `.gitignore`, or `/root/After-Ash/native/Makefile` were modified.
All measurements were done in a throwaway copy `/tmp/opencode/mk_test` of `/root/After-Ash/native`; no `make` was run in the main tree.

## Why

The original `native/Makefile` compiled all 11 `.cpp` files in a single `g++ ... -O2` invocation on every build, with no header dependency tracking and no object caching. On this box (g++ 14.2.0, GNU Make 4.4.1, 8 cores) that monolithic cold build measured **78.5s wall** (75.3s user). Any one-line edit paid the full ~78s, and touching `renderer.hpp` or `world.hpp` had no targeted rebuild semantics because there were no per-TU deps at all.

## Exact Makefile content (`/root/After-Ash/swarm-docs/Makefile.opt`)

```make
# After Ash native — plain g++ (no cmake on this box). C++20, GLES3.
# Per-TU object caching + -MMD -MP header deps; safe with make -j$(nproc).
CXX      ?= g++
CXXFLAGS ?= -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc
LDFLAGS  ?= -lEGL -lGLESv2 -lm -lpthread

SRCS := \
  src/platform/headless_gl.cpp \
  src/assets/procedural_textures.cpp \
  src/render/geometry.cpp \
  src/render/renderer.cpp \
  src/scene/environment.cpp \
  src/scene/ridge.cpp \
  src/scene/footprints.cpp \
  src/scene/snowmask.cpp \
  src/scene/figure.cpp \
  src/game/world.cpp \
  src/main.cpp

TARGET := afterash

OBJDIR := obj
OBJS   := $(patsubst src/%.cpp,$(OBJDIR)/%.o,$(SRCS))
DEPS   := $(OBJS:.o=.d)

.PHONY: all clean shot

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CXX) $(OBJS) -o $@ $(LDFLAGS)

$(OBJDIR)/%.o: src/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -MMD -MP -MF $(@:.o=.d) -c $< -o $@

shot: $(TARGET)
	mkdir -p ../shots-out
	./$(TARGET) shot ../shots-out/shot.png 6 768 432

clean:
	rm -f $(TARGET)
	rm -rf $(OBJDIR)

-include $(DEPS)
```

Design points:
- `CXX`, `CXXFLAGS` (including `-O2` untweaked), `LDFLAGS`, `SRCS` (same order), `TARGET`, `.PHONY: all clean shot` all preserved.
- 11 objects under `obj/<path>.o` mirroring `src/<path>.cpp`, plus 11 `.d` depfiles.
- `-MMD -MP -MF $(@:.o=.d)`: `-MMD` emits user-header deps only (no system headers), `-MP` emits phony targets for each header so deleting/renaming a header does not cause a "No rule to make target" error, `-MF` places each depfile beside its `.o`.
- `-include $(DEPS)` silently ignores absent `.d` files on the first cold build.
- `$(TARGET): $(OBJS)` links only; object rules have no cross-TU ordering so `-j$(nproc)` scales cleanly.
- `clean` removes `$(TARGET)` and `rm -rf obj` (no `.gitignore` edit needed).
- `shot` default dimensions updated from `6 360 720` to `6 768 432` to match landscape `main.cpp`.

## Measurements (`/tmp/opencode/mk_test`)

| Scenario | Command | Wall | User | Notes |
| --- | --- | --- | --- | --- |
| Monolithic baseline | `make clean && time make` (original Makefile) | **78.526s** | 75.295s | single g++ invocation, 1 core |
| Cold, optimized | `make clean && time make -j4` | **31.588s** | 103.098s | 11 `.o` + 11 `.d`, 2.49x vs baseline |
| Cold, optimized | `make clean && time make -j$(nproc)` (`-j8`) | **30.744s / 30.315s** | 136.150s / 133.796s | ~2.55x vs baseline; ~4.4x CPU parallelism |
| No-op | `time make -j4` | **0.018s** | 0.008s | `Nothing to be done for 'all'.` |
| Incremental small TU | `touch src/scene/snowmask.cpp && time make -j4` | **2.755s** | 2.569s | 1 `.o` + link |
| Incremental `figure.cpp` | `touch src/scene/figure.cpp && time make -j4` | **11.144s** | 10.769s | 1 `.o` + link; largest/slowest TU |
| Header `renderer.hpp` | `touch src/render/renderer.hpp && time make -j4` | **15.853s** | 44.670s | 5 `.o` + link (see below) |
| `shot` default | `make shot` | ~4s | — | wrote `../shots-out/shot.png` (768x432) |

Binary size: **495312 bytes** in every build (cold optimized, incremental, header-touch, monolithic baseline) — byte-identical to `/root/After-Ash/native/afterash`.

### Header dependency behavior

- `touch src/render/renderer.hpp` rebuilt exactly 5 TUs:
  `renderer.cpp`, `environment.cpp`, `ridge.cpp`, `world.cpp`, `main.cpp` (+ link).
  This is correct and transitive: `environment.hpp` includes `render/renderer.hpp`; `ridge.hpp` includes `scene/environment.hpp`; `world.hpp` includes both `render/renderer.hpp` and `scene/environment.hpp`; `world.hpp` is included by `world.cpp` and `main.cpp`.
  Untouched: `headless_gl.cpp`, `procedural_textures.cpp`, `geometry.cpp`, `footprints.cpp`, `snowmask.cpp`, `figure.cpp`.
- `touch src/game/world.hpp` rebuilt exactly 2 TUs: `world.cpp`, `main.cpp` (+ link).
- Sample generated `obj/render/renderer.d`:
  ```make
  obj/render/renderer.o: src/render/renderer.cpp src/render/renderer.hpp \
   src/core/math.hpp src/core/image.hpp src/render/geometry.hpp \
   src/core/rng.hpp
  src/render/renderer.hpp:
  src/core/math.hpp:
  src/core/image.hpp:
  src/render/geometry.hpp:
  src/core/rng.hpp:
  ```
  The bare `header:` rules are `-MP`'s phony targets.

### Determinism (md5sum `afterash`)

Every build produced the same md5:

```
c374a911ce6cbd29c7b709142dc3ea34  afterash   # cold -j4 optimized
c374a911ce6cbd29c7b709142dc3ea34  afterash   # after touch figure.cpp
c374a911ce6cbd29c7b709142dc3ea34  afterash   # after touch renderer.hpp
c374a911ce6cbd29c7b709142dc3ea34  afterash   # after touch world.hpp
c374a911ce6cbd29c7b709142dc3ea34  afterash   # cold -j8 optimized
c374a911ce6cbd29c7b709142dc3ea34  afterash   # monolithic baseline
c374a911ce6cbd29c7b709142dc3ea34  /root/After-Ash/native/afterash
```

No `-O2` changes, no LTO, no flags altered; link order is unchanged from `SRCS`, so the output binary is bit-for-bit identical.

### Render check

`./afterash shot /tmp/opencode/mk_test_shot.png 6 768 432` → `wrote /tmp/opencode/mk_test_shot.png (768x432)`, 1327704-byte PNG (768x432 8-bit RGBA). `make shot` default also wrote a 768x432 PNG. (Harmless `libEGL warning: ... failed to create dri2 screen` lines from headless EGL, same as baseline.)

## Caveats

- `obj/` is generated and is **not** in `.gitignore` (`.gitignore` was deliberately not edited). When adopting this Makefile into a git checkout, either add `obj/` to `.gitignore` or run `make clean` before committing/status checks. In `/root/After-Ash` (not a git repo) this is cosmetic; `make clean` removes `obj/`.
- `src/scene/figure.cpp` is a very large TU (~11s alone at `-O2`), so a figure-only edit lands above the 2–6s band; typical small-TU increments are ~2–3s, and no-op rebuilds are ~0.02s. Still ~7x faster than the 78s monolithic rebuild for figure iterations, and ~25x faster for small TUs.
- A core-header edit (e.g. `core/math.hpp`, `core/image.hpp`, `game/world.hpp`) legitimately rebuilds many/all TUs; no Makefile can avoid that without changing code structure.
- Header deps are populated on the first build; `-include $(DEPS)` handles their absence on a cold build. If a source file is deleted/added, `SRCS` must be updated as before.
- To adopt: `cp /root/After-Ash/swarm-docs/Makefile.opt /root/After-Ash/native/Makefile` then `cd /root/After-Ash/native && make clean && make -j$(nproc)`.
