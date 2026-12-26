# Zircon session history

This is the condensed chronological record of work requested and performed in
this session. It separates completed checkpoints from remaining work; it is not
a claim that an old validation log covers later edits. Current plans are in
[TASKS.md](TASKS.md), durable rules in [AGENTS.md](AGENTS.md), and dated build
proof in [doc/git/en/validation.md](doc/git/en/validation.md).

## Initial architecture and engineering contract

- Reviewed the `kotek -> zircon -> game` layering, replaceable module
  implementations, static/hybrid/dynamic container taxonomy, output-linkage
  matrix, backend replacement, and the C/C++-plus-CMake-only tool policy.
- Established zircon's stricter embedded contract: ETL/static containers only,
  bounded named capacities, small stored types, streaming over runtime caches,
  SoA/AoSoA/pools/ring buffers where they fit, no dynamic STL storage, no
  exception-driven code, and no mutable global state.
- Established namespace-macro, wrapper, asset-layout, JSON short-key, testing,
  UI-workflow, WSL, and build-tree-hygiene rules. Root-level generated assets and
  stray build/log artifacts were removed or redirected to their proper trees.
- Kept unsupported ideas honest: arbitrary interface-signature replacement and
  every full-DLL/mixed linkage combination are not automatically ABI-safe;
  remaining linkage and API/ABI work stays explicitly open.

## Runtime, editor, and resource foundations

- Repaired the boot chain and clean shutdown, including config parsing/
  serialization, module entry invocation, frame limits, resource-desc/view ID
  allocation, and headless automation with bounded frames.
- Diagnosed the static-CRT/ETL module-boundary failures instead of hiding them:
  module-local ETL terminators and independent CRT debug-block lists made
  cross-module inline/container operations unsafe. Ownership rules were added,
  and later K9 replaced the CRT debug-block policy itself.
- Reworked undo/redo into a full-retention journaled model with deltas,
  snapshots, branch nodes, replay, and bounded streaming. Covered create/delete/
  edit, reincarnated ECS entity IDs, journal reopen, exact undo/redo, and stress
  scenarios. Real component add/delete and sdk_camera/sdk_input regressions were
  subsequently added to the UI proof suite.
- Implemented virtual filesystem and packed-resource work: VFM, zlib-backed
  archives, packed/unpacked lookup, archive mutation and streaming, bounded IO,
  embedded fallback resources, and tests for missing resources without fatal
  editor exits. HDD-friendly sequential/streamed access remained the priority.
- Implemented editor/game localization with one active language per instance,
  bounded streaming rather than an all-language cache, language switching, and
  streaming/switching tests.

## Rendering, CSG, and editor interaction

- Split bgfx render passes into a replaceable pass library and validated real
  pass-DLL rebuild/hot reload with balanced pass destruction/creation. Added
  editor and game workflows, Play/ESC simulation, pass persistence, and
  framebuffer-oriented checks.
- Added and validated NRI editor/game rendering phases and Sokol as the legacy
  backend. Sokol parity work culminated in Z36: real grid, model, CSG, and gizmo
  passes for single/quad editor and compiled-game rendering rather than a no-op
  backend.
- Built ECS-based CSG components, primitive/edit/delete commands, bake/runtime
  support, precision variants, geometry proofs, and undo/redo coverage. Added
  Source-2-style editor workflows: selection modes, grid/workspace controls,
  mesh operations, clipping/bridge/hollowing coverage, and real ImGui input
  tests. General open-mesh/arbitrary-CSG claims remain intentionally limited.
- Added shared render-pool/range-allocation work and GPU/buffer statistics. The
  broader renderer wishlist (Nanite-class path, complete LOD/HZB/material/scene
  work) is not marked complete; it remains staged under Z21/Z24 and the kotek
  renderer tasks.

## Legacy toolchains, offline IDE generation, and validation

- Established that CMake generates VS2022+ solutions, while VS2013/2017/2019 use
  committed offline solutions produced by the bounded C++/ETL generator. Legacy
  ports use static containers and replacement backends; VS2013 is not expected
  to compile modern STL/Boost/bgfx code.
- Unified each offline solution around Debug/Release FullStatic, GameKtk,
  FullDLL, mixed, and Custom presets with isolated outputs, kotek startup,
  kotek/zircon filters, and repository-root-relative debugger working dirs.
  FullStatic and GameKtk were validated; FullDLL/arbitrary mixed presets remain
  explicitly unsupported until K18.
- Added the supported static and GameKtk proof matrix across native legacy MSVC,
  modern MSVC, WSL GCC/Clang, and standalone kotek. Test registration and legacy
  section-descriptor alignment were fixed rather than relying on linker padding.
- Restored CI after configure-time generator-expression/codegen failures. Clean
  configure regeneration, nested-build error propagation, and missing-generated-
  header behavior were verified. Public CI status is evidence only for the
  corresponding pushed commit, not for uncommitted later work.

## Completed Z34/Z35/Z36 checkpoints (2026-12-12)

- **Z34:** restored typed component-field editing. Activation captures the
  before-state lazily, each completed interaction emits one journaled command,
  and every editable serialized field has exact ImGui edit/undo/redo coverage.
  OWN JSON arenas are bounded; transient deep-inspector layout does not alter
  the user's saved layout.
- **Z35:** validated offline FullStatic under VS2013/2017/2019 and GameKtk under
  VS2019, including co-located `kotek.exe`/`game.ktk`, tests, and all 51 UI
  workflows.
- **Z36:** completed the Sokol scene-pass/framebuffer parity checkpoint described
  above. Modern MSVC, legacy MSVC, and WSL proof logs are archived in the
  validation document.

## Current phase (2026-12-18)

- Windows `cmake ..` now builds the offline generator inside the active build
  tree and creates or refreshes `ide/vs/vs13`, `vs17`, and `vs19`. Generation is
  serialized across build trees, write-if-different publication is preserved,
  logs stay in the build tree, and `KOTEK_OFFLINE_SOLUTIONS_AUTO=OFF` opts out.
- K9 replaced the racy global allocation tracker with one ordinary CRT process-
  heap policy and disabled per-module CRT debug-block lists in every
  configuration. Assertion dialogs/breakpoints remain independently controlled.
  The intentional engine-config leak was removed.
- K9 validation is complete: 3 focused memory tests and 218 zircon + 273 kotek
  tests on modern MSVC, successful native assertion-enabled compilation, 220
  legacy tests twice on VS2013, 229 twice on VS2017, 229 framework + 204 game
  tests on VS2019 GameKtk, and 218 + 271 tests on both WSL compilers. Every
  runtime leg finished all 51 UI workflows and clean shutdown. Separate
  exhaustive leak detection remains K27/Z40; clean exit alone is not leak proof.
- Requested next documentation/toolchain increments: offline VS2017/2019
  `v141_xp` configuration variants, real output-preset selection for CMake-
  generated VS solutions, and the remaining K23/K19 work. VS2026 is not listed
  as a `v141_xp` validation target because its installer no longer offers that
  component on this machine.


## Sokol backend layout correction (2026-12-19)

- Moved the zircon Sokol renderer, shader wrappers/blobs and pass registry out
  of `src/render/bgfx` into `src/render/sokol`; the old bgfx renderer header is
  now compatibility forwarding only. CMake and all three committed offline
  solutions were regenerated with no legacy Sokol paths.
- Added the same-named-backend-directory rule to both AGENTS.md files so future
  renderer/executor/pass/shader implementations cannot be placed under another
  backend.
- Verified the modern default compile/link and a real VS2013/v120 Sokol
  FullStatic rebuild. The legacy runtime passed 220 tests twice and 30 frames;
  evidence: `build_cli/sokol-modern-build.log`,
  `build_cli/sokol-vs13-{rebuild,runtime-3}.log`. The temporary `build-vs13`
  output tree was removed after validation (1.1 GB reclaimed).


## K27/Z40 native leak checkpoint (2026-12-19)

- Added bounded process-wide Windows allocation accounting with PDB-symbolized
  allocation stacks, module-unload checks and exit 70 on leaks. Debug uses
  matching CRT debug allocation families; Release retains the base CRT family.
- Fixed real ownership defects: logger backends are destroyed in final core
  shutdown order, and renderer-name logging uses an ABI-safe free helper that
  copies into caller-owned storage instead of passing a heap-owning string
  across a module boundary. No virtual/vtable change was introduced.
- Native GameKtk with `KOTEK_TESTS=OFF` and `KOTEK_TESTS_RUNTIME=OFF` completed
  30 frames and full shutdown with `live=0`, `errors=0`, 268 allocations and 268
  frees (`build_cli/k27-no-tests-{build,runtime}.log`). A test-enabled run before
  the no-test leg left only four intentional KotekTesting static allocations, which
  remain K26/Z39 work and are not hidden with suppressions.


## K27 resource-manager ownership fix (2026-12-19)

- `zircon_resource_manager::shutdown` now destroys all owned non-cache text
  resources after joining its worker; destruction without an explicit shutdown
  uses the same path. This removed seven 8,344-byte LSan reports from real file,
  embedded-default, pack-hosted and worker-stream loads.
- The full post-fix ASan/LSan run has 219 + 271 tests and 51/51 UI workflows,
  with no engine-owned entries left. Its remaining seven allocations (3,304
  bytes) are individually identified Mesa/EGL/Vulkan-loader process state;
  LSan exit 42 is retained as evidence, not suppressed or called green.


## Z39 migration to kotek.core.testing (2026-12-20)

- Migrated zircon test registration and both runners to the bounded kotek
  framework without third-party test/mocking dependencies. Existing zircon tests,
  descriptors and `KTK_TEST_FILTER` behavior remain intact; parameterized, typed,
  mock and death-test coverage was added at framework level.
- Native GameKtk and modern FullStatic both pass 219 zircon + 297 framework
  tests, 30 frames and clean shutdown with `live=0`. VS2013 passes 244/244 in
  both runners, VS2017/2019 pass 253/253, and WSL GCC/Clang each pass 219 + 295
  with one expected NRI skip. Independent positive and negative behavioral
  validation is green.
- The legacy offline include order was corrected so all offline solutions use
  the framework's own headers. POSIX death output uses
  bounded streaming, preserving the framework's small-cache requirement while
  allowing verbose engine boot logs. Evidence: `build_cli/k26-final-runtime-2.log`,
  `build-static-leg/k26-runtime.log`, `build_cli/k26-vs{13,17,19}-fullstatic-runtime.log`,
  and `build-wsl-{gcc,clang}/k26-final-runtime.log` (Clang uses `-2` suffix).


## Independent native testing API cleanup (2026-12-20)

- Audited `kotek.core.testing`: immutable linker-section descriptors and a bounded
  runner, fixed-storage matcher/action type erasure, and a custom streaming
  subprocess death-test runner. No upstream implementation files are vendored.
  Removed compatibility-named headers, API flags and the external reference
  oracle; native testing and mocking headers are explicit and self-contained.
- Verified standalone 23/23 tests; GameKtk and FullStatic each pass 219 zircon +
  297 framework tests with `live=0`, VS2013 passes 244/244 in both runners, and
  WSL GCC/Clang each pass 219 + 295 with one expected NRI skip. Evidence:
  `build_cli/native-testing-{probe-runtime-2,boot,vs13-build,vs13-runtime}.log`,
  `build-static-leg/native-testing-runtime.log`, and
  `build-wsl-{gcc,clang}/native-testing-runtime.log`.
- Removed the temporary `build-vs13` output tree (about 1.1 GB) after preserving
  its logs in `build_cli`.


## K27/Z40 final leak matrix and VS2022-first workflow (2026-12-21)

- Added the owner-requested VS2022-first rule to both AGENTS.md files: finish and
  validate each implementation on VS2022 before launching the compatibility
  matrix; later functional changes restart that gate.
- Resource-manager worker queues now pop under their owning mutexes, unload uses
  the actual no-cache owner vector with typed deletion and a correct capacity
  check, and `is_loaded` publishes unload completion. The worker-stream test now
  covers async load, unload and shutdown without a double free.
- All-zircon-DLL UI runs report their completed count from `game.ktk`, so missing
  editor.ui.dll log forwarding cannot hide the 51/51 result.
- Mocking sequences detach from expectations in both destruction orders. ASan had
  exposed the original dangling `InSequence` pointer; both lifetime cases are now
  covered in the existing test.
- Splash creation/update runs on the main thread. Windows splash polling is a
  single non-blocking step instead of an infinite message loop. This fixes both
  the GLFW title double-free and the Windows initialization deadlock.
- POSIX death-test children alone disable ASan/LSan leak detection, preserving
  intentional exit statuses without suppressing parent-side leak reporting.
- Final Windows results: GameKtk, FullStatic and all-zircon-DLL each pass 219
  zircon + 297 framework tests and 51/51 UI workflows with `live=0`, `errors=0`.
  Explicit-plugin shuts down with `live=0`. Release passes 219 + 297 with `live=0`
  and seven individually classified CRT residuals (682 bytes).
- Final WSL results: GCC and Clang each pass 219 + 295 with one expected NRI
  skip and clean shutdown. ASan passes the same tests and 51/51 UI; its only
  remainder is seven external Mesa/EGL/Vulkan-loader allocations (3,304 bytes),
  not engine/framework ownership. Death predicates, including exit code 7, pass.
- Preserved final evidence in `build_cli/k27-evidence` and removed temporary
  `build-k27-*` and `build-wsl-asan-gcc` trees after checking that no validation
  process used them. The drive has 133 GB free after cleanup.


## K2/Z35 offline v141_xp integration completed (2026-12-21)

- Offline VS2017/2019 solutions now contain `(v141_xp)` variants for every
  output preset; VS2013 contains none. FullStatic and GameKtk were built and
  run on both toolsets. GameKtk solution mappings produce the intended static
  `kotek.exe` plus `game.ktk`, and explicit subsystems give both PE files
  version 5.02.
- The framework-side fixes cover SDK path restoration after user `.props`,
  coherent SDK 8.1 headers with SDK 7.1A OS import libraries, XP target macros,
  dynamic DPI/VFM API resolution, and the unsupported WRL guard. VS2022 gates
  remain green: 219 zircon + 297 framework tests, 30 frames and `live=0`.
- VS2017 and VS2019 FullStatic pass 253 tests in both runners; GameKtk passes
  253 + 227. Every XP runtime exits 0 after 30 frames. Evidence and exact log
  paths are recorded in `doc/git/en/validation.md`.
- This proves the offline toolset presets on the modern Windows host, not an
  actual Windows XP boot. D3D11 renderer replacement and modern CMake XP
  validation remain K19/Z38. Offline runners do not enable the process-wide
  memory tracker.
- Temporary `build-vs17` and `build-vs19` trees (3.8 GB total) and stale
  generated external-test include directories were removed after process
  checks; logs remain in `build_cli`. The drive has 124 GB free.


## K23 runtime flags and zircon determinism completed (2026-12-26)

- Zircon now consumes kotek's single bounded runtime parser for ordered exec,
  display/headless, logging and debug groups instead of adding another parser.
  The game manager owns its frame clock and xorshift32 state; Play resets both,
  so fixed-step runs and seeded simulations are independent of editor time.
- VS2022 passes 220 zircon + 304 framework tests, 51/51 UI workflows and
  `live=0`, `errors=0`. Focused boots prove 640x480 and 320x240 sizes, ordered
  `App_Hide`/`App_Show`, strict invalid-input recovery, custom log-file output,
  and three fixed 0.5-second frames producing exactly 1500 ms.
- Help and plugin-codegen startup actions no longer call `exit(0)`. Core-only
  initialization is followed by the ordinary core shutdown, which removed the
  real config/main-manager/splash leaks found by the native tracker instead of
  suppressing them. Both terminal paths now exit 0 with `live=0`.
- VS2013 passes 252 tests in both runners; VS2017/2019 pass 261 twice. WSL GCC
  and Clang each pass 220 zircon + 302 framework tests with one expected NRI
  skip. OWN logging and Sokol fixed-step boots are green. Offline runners do
  not enable the process-wide tracker, so no `live=0` claim is made for them.
- Boost.Log has its K23 implementation, but its runtime is not claimed green:
  the current minimal dependency set has no Boost.Log headers (K4 coverage).
  Exact evidence is in `doc/git/en/validation.md` and `build_cli/k23-*.log`.


## Z38 CMake Visual Studio output presets completed (2026-12-26)

- VS2022+ solutions now expose real Debug/Release FullStatic, GameKtk and
  KotekStatic-ZirconDLL layouts, plus experimental FullDLL/mixed layouts for K18.
  A single driver configures and builds the selected layout under `p/<id>`;
  ordinary `cmake ..` output is unchanged and debugger paths follow the preset.
- VS2022 additionally emits `(v141_xp)` variants with C++17, static containers,
  Sokol and OWN backends. VS2026 emits ordinary presets only. SDK 8.1/7.1A paths
  are seeded in nested XP trees before compiler checks and written through one
  idempotent marked block; ordinary outer configurations no longer inherit them.
- Fixed mixed-DLL Sokol shutdown/startup by co-locating `sg_setup`/`sg_shutdown`
  and dependent pass resources in the renderer module. Removed all temporary
  render-stage diagnostics after validation.
- Ordinary supported presets pass 220 + 303 tests; all six final XP presets pass
  115 + 80 with 30 frames and PE 5.02. Final ordinary VS2022 and VS2026 gates
  pass 220 + 304 with `live=0`, `errors=0`; VS2026 passes all 51 UI workflows.
- This is modern-host validation, not an actual Windows XP boot. FullDLL/mixed
  remain K18; actual XP OS and renderer work remain K19. Exact logs are in
  `doc/git/en/validation.md`. Temporary validated trees were removed after
  process checks, reclaiming about 107 GB; logs remain in `build_cli`.


## K19 modern-host C++17/v141_xp matrix completed (2026-12-26)

- Offline VS2017/2019 FullStatic XP builds pass 261 tests in both runners,
  51/51 UI workflows and PE 5.02 checks. Their generator no longer enables
  unused GL/Vulkan macros while omitting the corresponding ImGui sources.
- All six VS2022 CMake XP presets pass 115 zircon + 80 framework tests. Debug
  FullStatic, GameKtk and KotekStatic-ZirconDLL each pass all 51 UI workflows;
  the final ZirconDLL run confirms the count from game.ktk and exits 0.
- Fixed a mixed-DLL abort in Sokol GPU statistics: the device caches exact font
  atlas memory during `Setup_Imgui` in its owning module and `Get_GpuStats` no
  longer dereferences another module's ImGui current-context pointer. Focused
  GPU-stats tests were rerun on every affected toolset/layout after the fix.
- Ordinary VS2022 and VS2026 gates pass 220 + 304 with `live=0`, `errors=0`.
  Exact logs and failed-diagnostic evidence are in `doc/git/en/validation.md`.
- Actual Windows XP boot and an XP-capable renderer remain open: current Sokol
  is D3D11-only and VS2026 has no installed `v141_xp` toolset.

## K28/Z41 compiler-compatibility preprocessor audit completed (2026-12-26)

- The focused compatibility-macro inventory decreased from 20 to 18 in zircon
  and from 326 to 315 in kotek. Vendored ImGui/VMA/pico/ImGuizmo/BC7 code was
  not rewritten. Remaining branches cover real OS/backend/library/ABI and
  unavailable-language-feature differences.
- Zircon now uses one `extern "C"` module declaration, one exact-name console
  translation lookup and the common kotek enum/string/testing implementations.
  Kotek replaced duplicate trailing-zero, UTF16/UTF32 and native-test formatting
  branches with common C++11-compatible code. Tests cover exact console names,
  non-ASCII UTF conversion and empty strings without VS2013-incompatible
  literals.
- Two guards were deliberately retained: VS2013 requires `__declspec(align(16))`
  instead of `alignas`, and the C++20-only string-view static assertion is
  invalid in C++17 where the two aliases denote the same type.
- VS2022 passes 221 zircon + 305 framework tests, 30 frames and `live=0`,
  `errors=0`; the serial editor run passes 51/51 UI workflows with `live=0`.
  VS2013 passes 253 tests in both runners, VS2017/2019 pass 263 twice. WSL GCC
  and Clang each pass 221 + 303 tests with one expected NRI skip and 30 frames.
- VS2026 could not be rerun: its installation became incomplete during an IDE
  update and is marked `isComplete=false`, `isRebootRequired=true`, so CMake
  rejects the generator before compiling project code. The previous VS2026
  220 + 304 result remains historical evidence, not a K28 validation claim.
- Exact logs are in `doc/git/en/validation.md`; tracked C/C++ LOC remains
  165,989 for zircon and 208,944 for kotek.


## K19 selectable Sokol GLCORE33 backend (2026-12-26)

- Added `KOTEK_SOKOL_BACKEND=AUTO|D3D11|GLCORE33`; AUTO chooses GLCORE33 for XP
  and D3D11 otherwise. Added WGL present/vsync, GLSL 330 grid/model/CSG/gizmo
  shaders, homogeneous-depth handling, and native GL CSG streaming buffers.
  Backend-neutral shader payloads keep D3D11 DXBC intact.
- VS2022 XP GL passes 118 zircon + 81 framework tests and 51/51 UI. VS2013
  passes 255 tests twice; VS2017/2019 pass 265 twice and all legacy runners
  pass 51/51 UI. Modern D3D11 passes 118 + 298 with `live=0`; the ordinary
  VS2022 BGFX gate passes 221 + 305 with `live=0`.
- The actual GL framebuffer was inspected and shows grid plus ImGui. Import
  inspection finds OPENGL32 and no D3D11/DXGI in the XP GL game module.
- WSL Clang passes 221 + 303 with one expected NRI skip and 30 frames. Exact
  logs and the remaining WSL/build-throughput measurements are in
  `doc/git/en/validation.md`.
- Actual Windows XP with a GL3.3-capable driver is still unverified. VS2026 is
  deferred until the owner's reboot. Temporary VS trees were removed after
  validation, reclaiming about 40 GB while preserving logs in `build_cli`.


## Z42 build-throughput experiment: no proven speedup (2026-12-26)

- A clean GCC build with only the build tree on native ext4 completed 523/523
  steps, but same-output Ninja-log comparison was about 1.9–2.0x slower in
  command time with `-j8`. Sources and dependencies remained on `/mnt/d`, and
  the logs were not a controlled same-revision benchmark. No optimization is
  claimed; Z42 remains open for controlled source+build and `-j4`/`-j8` runs.
- Recounted current tracked C/C++ LOC with every present source file included:
  171,154 zircon and 215,566 kotek. README badges are now 171k and 216k. The
  earlier lower counts came from a working tree with missing tracked files and
  are not comparable to this complete-file count.


## K19 final compiler gates completed (2026-12-27)

- Full GCC with NRI enabled completed 140/140 remaining steps and passed
  221 zircon + 303 framework tests with one expected NRI skip and 30 frames.
  Clang passed the same counts after the final test-wrapper cleanup. The
  reduced NRI=OFF ext4 run passed 207 + 298 but is documented separately and
  is not used as the full GCC matrix.
- A fresh VS2022 gate passed 221 + 304 with the process tracker off and 30
  frames. The earlier tracker-enabled BGFX gate remains 221 + 305 with
  `live=0`, `errors=0`; the count difference is the tracker configuration.
- Removed the verified temporary `build-vs22-final` tree, reclaiming 18 GB.
  Exact logs are in `doc/git/en/validation.md`. Actual XP and the controlled
  Z42 performance benchmark remain open; VS2026 remains deferred.


## Validation cadence changed; VS2026 remains blocked (2026-12-27)

- Routine work now requires VS2022-first plus affected VS2013/VS2026 builds and
  focused tests. VS2017/2019 and BOTH WSL compilers are reserved for the full
  configuration/test/UI matrix after every ten completed implementation tasks.
  Portability between gates remains mandatory and unrun legs are not claimed.
- The requested VS2026-only check stopped at configure: the installer still
  marks the instance incomplete, not launchable and reboot-required. CMake
  reports that the instance is unknown to the Visual Studio Installer
  (`build_cli/vs26-check-configure.log`). No build or tests were run; this is
  an environment blocker, not a source failure.
