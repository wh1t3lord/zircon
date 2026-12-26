# Zircon tasks and implementation plans

Only unfinished work belongs here. Completed session work is in
[HISTORY.md](HISTORY.md); short execution rules are in [AGENTS.md](AGENTS.md).
Kotek-side dependencies and their plans are in
[kotek/TASKS.md](kotek/TASKS.md).

Routine completion uses VS2022-first, then affected VS2013/VS2026 builds and
focused tests/UI workflows; VS2017/2019 and WSL are not per-task gates. After
every ten completed implementation tasks, run every supported configuration,
the complete tests/UI matrix, VS2017/2019 and BOTH WSL GCC/Clang before the
corresponding full-matrix push. Update validation evidence and remove temporary
build output. Exit code 0 without expected test counts is not proof.

## Z8 — resolve live TODOs deliberately

1. Re-inventory TODOs in scene serialization, malformed-input handling, dead
   code, and backend traps; remove stale entries instead of converting them to
   silent behavior.
2. Implement small bounded fixes with graceful diagnostics and no exception-
   driven validation.
3. Add a functional regression test for each changed contract and delete tests
   that no longer represent reality.

## Z14 — functional coverage for classes/public functions

1. Inventory public contracts by module and map existing tests to them.
2. Add behavior, edge/capacity, failure, serialization and undo/redo proofs;
   keep heavy stress behind `ZIRCON_TESTS_HEAVY`.
3. Run tests through the same boot flow as existing suites, including real
   ImGui input for UI behavior.

## Z18 — finish mutable static-storage purge

1. Finish logger/plugin/service ownership with kotek K24; prioritize actual
   cross-module mutable state over cosmetic `static` keyword changes.
2. Move remaining mutable state into owners/contexts and preserve immutable POD
   exemptions such as the early CRT initializer.
3. Validate repeated init/shutdown and DLL/plugin boundaries for stale pointers
   and leaked ownership.

## Z21 — bake per-scene feature manifests/POD

1. Define the compact serialized manifest and its legacy-read/default behavior.
2. Bake required pass/feature/component data during scene save or explicit bake.
3. Replace game-pass per-frame component probes with contiguous baked POD and
   bounded streaming; retain a dynamic editor path.
4. Compare baked and live states, test missing/stale manifests, and measure the
   removed per-frame work.

## Z24 — renderer corrections after owner feedback (paused)

1. Exercise editor and game with the owner and record concrete rendering/UX
   defects; do not resume from the old wishlist alone.
2. Implement confirmed gaps, including real LOD simplification, HZB occlusion,
   and scene camera/material data only after their acceptance criteria are
   demonstrated.
3. Verify real framebuffer output, GPU-driven batching/draw-call behavior,
   resource statistics, and editor/game parity on affected backends.

## Z38 — output presets in CMake-generated VS2022+ solutions

**Done (2026-12-26).** VS2022+ solutions expose real isolated output presets
under `p/<id>`; the ordinary `cmake ..` layout is unchanged. All six supported
ordinary presets passed 220 + 303 tests, and all six VS2022 `(v141_xp)` presets
passed 115 + 80 with 30 frames and PE 5.02. Final ordinary VS2022/VS2026 gates
pass 220 + 304 with `live=0`; VS2026 also passes all 51 UI workflows. XP SDK
paths are seeded inside nested trees and written idempotently, never applied to
ordinary outer configurations. VS2026 emits no XP presets. Actual XP execution
with a GL3.3-capable driver remains K19; FullDLL/mixed remain K18. Exact logs
are in `doc/git/en/validation.md`.

1. Expose canonical Debug/Release `FullStatic`, `GameKtk`, and
   `KotekStatic-ZirconDLL` configurations without changing the default
   `cmake ..` GameKtk behavior.
2. Use isolated per-configuration CMake orchestration where target type must
   change: CMake fixes a target's STATIC/SHARED type at configure time, so a
   solution-configuration label alone is not a valid implementation.
3. Keep one module implementation and prevent outer default targets from
   building an unintended linkage variant. Propagate generator, architecture,
   toolset, `KOTEK_WINDOWS_XP`, output dirs, and debugger working directory to
   each isolated build.
4. On VS2022 without XP selected, also expose `(v141_xp)` variants that drive
   isolated builds with `-T v141_xp -DKOTEK_WINDOWS_XP=ON`. When the outer
   configure already uses `-T v141_xp`, do not add a redundant suffix. Do not
   emit XP presets on VS2026 without a verified installed toolset.
5. Build and run every supported preset and inspect actual binaries. Keep
   FullDLL/arbitrary mixed presets experimental until kotek K18 is green.

## K23 integration — apply runtime flags in zircon

**Done (2026-12-26).** Zircon consumes kotek's single bounded parser for ordered
`--exec`, display/headless, logging and debug groups. `--fixed_step` drives the
owner-scoped frame clock and `--seed` drives an owner-scoped xorshift32
generator; Play resets both. Help and plugin-codegen startup actions use normal
core shutdown instead of `exit(0)`, including the native leak tracker.

VS2022 passes 220 zircon + 304 framework tests, 51/51 UI workflows and `live=0`.
VS2013 passes 252 tests twice; VS2017/2019 pass 261 twice. WSL GCC/Clang pass
220 + 302 with one expected NRI skip. Exact boot evidence covers 640x480 and
320x240 windows, ordered exec, invalid values, and three fixed 0.5-second steps
producing exactly 1500 ms. See `doc/git/en/validation.md` and `HISTORY.md`.
The Boost.Log runtime leg remains unvalidated because its dependency is absent
from the current minimal package set; that backend coverage stays under K4.

## K19 integration — Windows XP zircon leg

**Renderer and desktop compiler matrix done (2026-12-27).** Sokol AUTO selects
GLCORE33 for XP and D3D11 otherwise. The GL path has WGL context/present/vsync,
GLSL 330 grid/model/CSG/gizmo shaders, native dynamic CSG buffers with partial
updates, and the correct homogeneous depth range. Backend payload/name/depth
unit proofs cover both selections.

VS2022 `v141_xp` GLCORE33 passes 118 zircon + 81 framework tests and 51/51 UI;
VS2013 passes 255 tests in both runners, VS2017/2019 pass 265 twice, and each
legacy runner passes 51/51 UI. Modern D3D11 passes 118 + 298 with `live=0`;
the ordinary VS2022 BGFX gate passes 221 + 305 with `live=0`. Full WSL GCC and
Clang each pass 221 + 303 with one expected NRI skip and 30 frames. Exact logs
are in `doc/git/en/validation.md`.

Remaining work is only an actual Windows XP boot/import/framebuffer check with
a GL3.3-capable driver. Modern-host PE 5.02 metadata and tests are not real-XP
proof. VS2026 remains excluded until the owner completes the pending reboot;
it has no installed XP toolset.

1. Build the new offline VS2017/2019 `v141_xp` presets and modern VS2022 CMake
   generation with `-T v141_xp -DKOTEK_WINDOWS_XP=ON`.
2. Replace unsupported OS/API/backend usage behind narrow feature guards; keep
   static containers and Sokol/OWN replacements where required.
3. Run tests, editor/game boots, and UI workflows on supported configurations.
   Do not claim VS2026 XP support without an installed, working `v141_xp`
   toolset; the current machine does not provide it there.

## Z37 — long-term API/ABI audit (last)

1. Complete the platform/linkage/backend matrix first, especially K18/K19/K25.
2. Curate `game.ktk` exports down to deliberate public entry points and POD/
   handle-based contracts; address the observed export-count overflow rather
   than suppressing warnings.
3. Audit interface extension, ABI layout, CRT/container ownership, plugin
   replacement, namespace renaming, and old-binary compatibility.
4. Document the stability guarantee and run old/new module interoperability
   tests before declaring the contract frozen.

## Z39 — migrate all zircon tests to kotek.core.testing

**Done (2026-12-20).** Existing tests run through `kotek.core.testing` with no
third-party test/mocking wiring. Native GameKtk and FullStatic pass 219 zircon + 297
framework tests with `live=0`; VS2013 passes 244 tests twice, VS2017/2019 pass
253 twice, and both WSL runners pass 219 + 295 with one expected NRI skip.
Behavioral evidence and exact logs are recorded in `doc/git/en/validation.md`.

## Z40 — prove leak-free zircon shutdown in every output mode

**Done (2026-12-21).** FullStatic, GameKtk and all-zircon-DLL pass 219 zircon +
297 framework tests and 51/51 UI workflows with `live=0`, `errors=0` and complete
shutdown. Explicit-plugin also reports `live=0`. Release passes the same tests
with seven individually classified CRT residuals (682 bytes). WSL GCC/Clang pass
219 + 295 with one expected NRI skip. ASan adds 51/51 UI with only seven external
Mesa/EGL/Vulkan-loader allocations (3,304 bytes); no engine/framework allocation
remains. Exact logs are in `doc/git/en/validation.md` and `build_cli/k27-evidence`.

## Z41 — minimize compiler-compatibility preprocessor branches

**Done (2026-12-26).** The focused compatibility-macro inventory fell from 20
to 18 in zircon and from 326 to 315 in kotek. Common C++11-compatible code now
covers console translation, enum trailing-zero counting, UTF conversion and
native-test text formatting. The two remaining zircon/kotek guards are required
for VS2013 alignment and the C++17 string-view type-alias assertion. VS2022,
VS2013/2017/2019, WSL GCC/Clang and 51/51 UI checks pass. The VS2026 rerun is
blocked by an incomplete IDE update that requires a reboot, not by a project
build failure. Exact evidence is in `doc/git/en/validation.md` and `HISTORY.md`.

1. Inventory `#if/#ifdef/#ifndef/#elif` in zircon and separate real OS/backend/
   feature guards from C++-version compatibility forks. Keep behavior-changing
   refactors out of this mechanical audit.
2. Replace avoidable version branches with one common implementation using the
   oldest syntax that preserves semantics, API and performance. Centralize
   remaining keyword/type-trait differences in kotek's existing macros/wrappers
   instead of repeating conditions at call sites.
3. Remove duplicate legacy/C++17/C++20 implementations where a common template,
   macro, small type or algorithm works for every compiler. Preserve justified
   OS, backend, unavailable-library and architecture guards with a short reason.
4. Compile each touched module under modern C++20, VS2013/2017/2019 and WSL
   GCC/Clang; run affected tests and review the final branch inventory again.



## Z42 — WSL build-throughput investigation

1. Run a same-revision, no-other-build comparison with both source and build on
   NTFS, then both on native ext4; do not mix a new ext4 build tree with sources
   and dependencies on `/mnt/d` and call it a filesystem benchmark.
2. Measure clean `-j4` and `-j8` runs separately, including configure, compile,
   link and memory pressure. Reject averages over mixed/repeated Ninja records.
3. Keep the faster settings only if wall time improves repeatably without new
   dependencies; document exact logs and remove temporary source/build copies.
