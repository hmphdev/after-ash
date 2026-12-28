# w15-main — Landscape default (768x432) + script resolution override

Owner: `native/src/main.cpp` only. No other source files edited; no `make` / game run.

## Changes (exact diff summary)

1. **Default resolution** (`main()`): `int W=360, H=720;` → `int W=768, H=432;` (landscape 16:9, matches Ref1 768x432).
2. **New dimension helper** (after `parseVec`):
   - `static bool parsePosInt(const char* s, int& out)` — `std::strtol` base 10, rejects non-numeric / `<=0` / `>65536`.
   - `static bool applyDims(const char* ws, const char* hs, int& W, int& H)` — applies both dims only when both are valid positive ints, returns `true` on success; otherwise leaves `W,H` untouched (defaults).
3. **`shot` mode** (was `if(argc>=6){ W=std::atoi(argv[4]); H=std::atoi(argv[5]); }`):
   - now `if(argc>=6) applyDims(argv[4], argv[5], W, H);`
   - `[w] [h]` still at `argv[4]/argv[5]`, seed still at `argv[6]`; defaults now 768x432; invalid/non-positive dims fall back to defaults.
4. **`script` mode** (new optional `[w] [h]`):
   ```cpp
   bool dimsSet = false;
   if(argc>=7) dimsSet = applyDims(argv[5], argv[6], W, H);
   if(!dimsSet && argc>=6) applyDims(argv[4], argv[5], W, H);
   ```
   Supports both `afterash script [script.txt] [outdir] [w] [h]` (`argv[4]/argv[5]`) and the `argv[5]/argv[6]` slot convention; non-positive or unparseable values keep the 768x432 default. `world.init(W,H,...)`, `seed` reinit, and all script commands are unchanged.
5. **Help / header text**:
   - Top comment: `./afterash script <script.txt> <outdir> [w h]` and `Default: 768x432 landscape; script from stdin, shots to ./shots/.`
   - `--help`: `afterash script [script.txt] [outdir] [w] [h]` plus `default resolution: 768x432 (landscape 16:9); w/h must be >0`.

Preserved: shot pre-roll simulation (`remain` in 1/30s steps + `stepAndDraw(1/60)`), all script commands (`walk`, `wait`, `lamp`, `warm`, `seed`, `snap`), seed handling, `AA_SCENE=ridge`, and deterministic RNG flow.

## Compile-check result

Command (from `/root/After-Ash/native`, same flags as `Makefile`):
```
g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Isrc -c src/main.cpp -o /tmp/opencode/w15_main.o
```
`COMPILE_OK` — object written: `/tmp/opencode/w15_main.o` (41472 bytes, exit 0).

Warnings are all pre-existing and unrelated to the change:
- `src/core/image.hpp:23` and `:26` `-Wmisleading-indentation` (two warnings).
- `src/main.cpp:32` `parseVec` defined but not used (was already unused before this patch).

No `make` and no game/shot rendering was run.
