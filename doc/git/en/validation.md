# Validation archive

This file preserves dated evidence and local log paths. It is not a claim that
later source changes are automatically covered. Logs stay in ignored build trees;
rerun the affected configuration when code changes.

## 2026-12-11 integrated checkpoint

### Offline output coverage

| Offline configuration | Output model | State |
|---|---|---|
| `ide/vs/vsXX` `FullStatic` | all modules static; `kotek.exe` | VS2013 passes 217 tests twice, VS2017/2019 pass 226 tests twice; all pass 51 UI workflows |
| `ide/vs/vsXX` `GameKtk` | static framework/zircon closure + explicitly loaded `game.ktk` | VS2019 Debug builds `kotek.exe` beside `game.ktk`, passes 226 + 201 tests and all 51 UI workflows |
| `ide/vs/vsXX` `FullDLL` and mixed presets | framework/zircon DLL combinations | **emitted for K18 validation, not supported yet: dependency/export/invocation cycles remain** |
| `ide/vs/vsXX` `Custom` | defaults to full static; arbitrary per-project edits | user responsibility; no CI guarantee |
| standalone `kotek/ide/vs/vsXX` | standalone static framework plus applicable presets | generated; v120 static evidence remains below |

The committed `.sln`/`.vcxproj` files are maintained source artifacts. Generated
configuration headers, IDE state, build directories, user settings and logs are
not committed. Unified VS2019 logs: `build_cli/offline-vs19/{static-build,
static-game,static-ui,game-build,game-runtime,game-ui}.log`. The generator also
compiles natively with VS2013/v120.

### Native legacy MSVC

- Native static v120 Debug: 216 legacy tests twice and all 30 UI workflows;
  Release: all 30 workflows. Both configurations pass Play bake/start/stop and
  clean 30-frame game boots. Logs:
  `build_cli/vs13-static-{build,editor,game}-{debug,release}-final.log` and
  `build_cli/vs13-static-{editor,game}-{debug,release}-recheck.log`.
- Fresh standalone-v120 Debug: 216 game + 192 framework tests; Release and Debug:
  all 30 UI workflows and clean 30-frame game boots. Fresh builds completed with
  zero errors. Logs:
  `build_cli/standalone-vs13-{build,editor,game}-{debug,release}-current.log`.
- Static VS2017/2019: zero-error builds, 225 Debug tests, all 30 UI workflows,
  Play and clean game boots. Logs: `build_cli/vs{17,19}-static-*-final.log`.
  This evidence predates the final graphics-only CMake edit; rerun for strict
  current-source coverage.

### Modern MSVC and backends

- Final pre-push MSVC build (`kotek` target) exited 0; the bounded default boot
  passed 218 zircon + 270 kotek tests and 30 frames with no failure/assert
  markers. Logs: `build_cli/pre-push-modern-build.log` and
  `build_cli/pre-push-modern-game.log`.
- Default CLI Debug and Release, full-static Debug, Math OWN and Math DXM:
  218 zircon + 270 kotek tests, all 30 UI workflows and clean game boots where
  tests are enabled. Logs:
  - `build_cli/modern-{debug,release}-{editor,game}-final.log`
  - `build-static-leg/{validate-current-final9,editor-current-final10,game-current-final}.log`
  - `build-math-own/{validate,editor,game}-current-final2.log`
  - `build-math/{validate-current,editor-current-final,game-current-final}.log`
- Static kotek + all-zircon-DLL Debug: 218 + 270 tests, all 30 workflows and a
  clean game boot. Logs:
  `build-shared/{validate-current,editor-current-final,game-current-final}.log`.
  UI-DLL `KOTEK_MESSAGE` forwarding remains a K24 logger-ownership limitation.
- Tests-disabled Debug: clean 30-frame editor/game boots; absence of test output
  is intentional. Logs: `build-test-off/{validate-current2,editor-current-final,game-current-final}.log`.
- Explicit-plugin/static-game: all 30 UI workflows and clean shutdown. Zero ktk_test
  cases is intentional in PLUGIN mode. Logs:
  `build-plugin/module-runtime-clean-{build,boot}.log`.
- NRI/D3D12 editor and game: 218 + 270 tests, clean 30-frame boots and matching
  GPU/CPU meshlet/light-cluster A/B checks. Logs:
  `build_cli/nri-{editor,game}-current-final.log`. The subsequent bgfx editor run
  restored the bgfx scene pass set: `build_cli/modern-debug-editor-post-nri.log`.

### Hot reload

A real source-CMake build and a forced live pass-DLL rebuild passed. The reload
swapped five editor + two game passes and ended balanced at 14 created/14
destroyed. The fresh runtime then passed 218 + 270 tests, all 30 workflows and a
clean game boot. Logs:

- `build-gfxdev/{hot-reload-current2,pass-rebuild-current2}.log`
- `build-gfxdev/{validate-source-final,editor-source-final,game-source-final}.log`

The final `game.ktk` export exclusion in `cmake/zircon_game_ktk_exports.cmake`
keeps unused Sokol/NRI library symbols out of the game module.

### WSL

- Final pre-push GCC and Clang builds both exited 0. Each compiler's bounded
  default boot passed 218 zircon + 268 kotek tests and 30 frames with no
  failure/assert markers. Logs: `build_cli/wsl-{gcc,clang}-pre-push-build.log`
  and `build_cli/wsl-{gcc,clang}-pre-push-game.log`.
- Earlier full GCC and Clang runs passed all 30 UI workflows and clean
  game/default boots. GCC also passed 109/109 focused container tests. Logs:
  `build_cli/wsl-gcc-{editor,game,default}-final.log`,
  `build_cli/wsl-clang-{editor,game,default}-final.log`, and
  `build_cli/wsl-gcc-containers-final2.log`.
- The focused glTF external-buffer test and 21-case POSIX path/stem/iterator
  parity probe passed under both compilers.

### CI configure regression and follow-up (2026-12-11)

The initial zircon push failed every configure leg because a `$<CONFIG>` generator
expression was used in `execute_process` at configure time. Clean checkouts had no
ignored `zircon_component_fields.h`, and the unchecked codegen command left the
library source missing. Public CI logs:
[build run 48734827259](https://github.com/wh1t3lord/zircon/actions/runs/48734827259)
and [tests run 48734827221](https://github.com/wh1t3lord/zircon/actions/runs/48734827221).

The fix uses an explicit `${current_config}` path only for multi-config
configure-time execution, preserves `$<CONFIG>` for build-time custom commands,
and makes nested build/codegen failures fatal. With the generated header removed,
a fresh configure regenerated it byte-identically and completed successfully
(`build_cli/ci-clean-configure.log`). Post-fix MSVC, GCC and Clang builds exited
0; their bounded boots passed 218 + 270 (MSVC) or 218 + 268 (WSL) tests and 30
frames with no failure/assert markers (`build_cli/ci-fix-{modern,gcc,clang}-{build,game}.log`).
Kotek commit `803f8d5b` passed its build, tests and module-matrix workflows.

### Remaining limitations at this checkpoint

- Full-DLL and arbitrary mixed linkage are unsupported because of real CMake
  dependency cycles; do not report those configurations as passing.
- `v141_xp` validation remains pending under K19. The toolset is installed for
  VS2017/2019/2022; the VS2026 installer on this machine does not offer it.
- Z36 completed (2026-12-12): Sokol has real grid, model, CSG and gizmo scene
  passes with single/quad editor and compiled-game rendering. VS2013 passed 31 UI
  workflows and 217 legacy tests twice; modern bgfx passed 218 + 270 tests and
  all 31 workflows. WSL GCC and Clang each passed 218 + 268 tests and a bounded
  30-frame boot. Evidence: `build_cli/sokol-all-ui.log`,
  `build_cli/bgfx-all-ui.log`, `build-wsl-{gcc,clang}/runtime-z36.log`, and
  `data_user/sdk/tests/sokol-{model,csg}.png`.
- The generated graphics-development `game.ktk` export definition contained
  81,587 functions + 30,311 data exports (111,898 total), above the documented
  65,535 export-limit warning. The export surface requires deliberate curation
  under zircon Z37 / kotek K25, not warning suppression.

## 2026-12-12 Z34 component-field editing

The inspector now edits user-facing serialized fields through typed getters/
setters. Activation captures one before-state lazily; a completed interaction
creates one `zircon_command_edit_component_state`, never per-frame JSON. Input
preferences serialize additively with legacy-read defaults. OWN JSON light and
static-terrain arenas are bounded at 8 KiB after the VS2013 2 KiB exhaustion was
reproduced. Test-only deep-inspector layouts use `NoSavedSettings`, restore the
user rectangle and remove their shared entity fixture before unrelated suites.

- Modern MSVC: 218 zircon + 270 kotek tests and all 51 UI workflows;
  `build_cli/z34-final2-{build,all-ui}.log`.
- VS2013/v120: 217 legacy tests twice and all 51 workflows;
  `build_cli/vs13-z34-final2-{build,all-ui}.log`.
- VS2017 and VS2019: 226 legacy tests twice and all 51 workflows each;
  `build_cli/vs{17,19}-z34-final2-{build,all-ui}.log`.
- WSL GCC and Clang: 218 zircon + 268 kotek tests and all 51 workflows each,
  followed by a no-work build verification; `build-wsl-{gcc,clang}/z34-{build-final,
  build-verify,all-ui}.log` (GCC's final build log is `z34-build-final.log`).
- Every editable serialized field is exercised through real ImGui input with
  exact edit/undo/redo checks. sdk_camera and sdk_input also pass real
  delete/undo/redo/undo restoration without losing their runtime bindings.

## 2026-12-12 Z35 offline output presets

The unified offline solutions validate both supported output models with the
current component-field sources: FullStatic under VS2013/2017/2019 (Z34 evidence
above), and `Debug-GameKtk` under VS2019. The latter places `kotek.exe` and
`game.ktk` in `build-vs19/Debug-GameKtk`, passes 226 framework tests + 201 game
tests and all 51 UI workflows. Evidence:
`build_cli/vs19-z35-gamektk-{build,all-ui}.log`. FullDLL and arbitrary mixed
presets remain emitted for K2/K18 validation and are not claimed as supported.

## 2026-12-18 K9 and automatic offline generation

Windows `cmake ..` now incrementally builds the offline generator inside the
active build tree and creates/refreshes all three legacy solutions. A real
configure produced 124 projects and 700 source entries in each of
`ide/vs/vs13`, `vs17`, and `vs19`; logs are
`build_cli/k9-auto-offline-configure.log` and
`build_cli/offline_solution_generator/logs/`. The shared lock file is ignored.

K9's one ordinary CRT process-heap policy, early per-module debug-block-list
disabling, tracker removal and engine-config deletion passed:

| Configuration | Result | Evidence |
|---|---|---|
| Modern CLI MSVC | 3 focused memory tests; 218 zircon + 273 kotek tests; 51/51 UI | `build_cli/k9-{build-6,focused-6,all-ui}.log` |
| Native assertion-enabled `build` | full compile and link, no runtime automation | `build/k9-native-build.log` |
| VS2013 FullStatic | 220 legacy tests twice; 51/51 UI | `build_cli/k9-vs13-fullstatic-{build-3,ui}.log` |
| VS2017 FullStatic | 229 legacy tests twice; 51/51 UI | `build_cli/k9-vs17-fullstatic-{build,ui}.log` |
| VS2019 GameKtk | 229 framework + 204 game tests; 51/51 UI; clean cross-module shutdown | `build_cli/k9-vs19-gamektk-{build,ui}.log` |
| WSL GCC | 218 zircon + 271 kotek tests; 51/51 UI | `build-wsl-gcc/k9-{build-resume,all-ui-recheck}.log` |
| WSL Clang | 218 zircon + 271 kotek tests; 51/51 UI | `build-wsl-clang/k9-{build,all-ui-recheck}.log` |

The first WSL UI runs exposed existing timing-sensitive widget/undo failures
(one light case under GCC; four cases plus config drift under Clang). Isolated
and complete reruns passed without source changes. Those flakes are retained as
Z14 reliability work, not hidden or attributed to K9. The successful GCC run
followed a timed-out build resumed from object 384/491; the resumed build linked
`game.ktk` and `kotek` successfully.

K9 clean exits are not presented as exhaustive leak detection. That separate
matrix is K27/Z40. Temporary `build-vs13`, `build-vs17`, and `build-vs19` output
trees are removed after validation; evidence logs remain in `build_cli`.


## 2026-12-19 Sokol backend layout correction

The zircon Sokol implementation now lives under `src/render/sokol`; CMake and
offline VS2013/2017/2019 projects were regenerated without the old bgfx paths.
The modern default build linked successfully (`build_cli/sokol-modern-build.log`).
A real VS2013/v120 FullStatic rebuild compiled `zircon_renderer_sokol.cpp` and
passed 220 legacy tests twice plus a 30-frame boot with exit 0
(`build_cli/sokol-vs13-{rebuild,runtime-3}.log`). The temporary `build-vs13`
tree was deleted after the run; logs remain in `build_cli`.


## 2026-12-19 K27 native zero-leak engine checkpoint

Native GameKtk configured with `KOTEK_USE_MEMORY_TRACKER=ON`,
`KOTEK_TESTS=OFF`, and `KOTEK_TESTS_RUNTIME=OFF` built successfully and completed
30 frames plus full shutdown with `live=0`, `bytes=0`, `errors=0`,
`overflow=0`, `unloaded_module_leaks=0`, and 268/268 allocations/frees. Evidence:
`build_cli/k27-no-tests-{configure,build,runtime}.log`.

A focused test-enabled run after the logger and ABI-safe render-name fixes left
only four allocations owned by KotekTesting's intentional static mutex/thread-local
registry (144 bytes). Those are K26/Z39 migration debt, not suppressed leaks.
`KOTEK_TESTS_RUNTIME=OFF` must be paired with `KOTEK_TESTS=OFF` in the current
CMake wiring because runtime-only disable leaves unresolved test registrars.


The restored full native suite also passed: 219 zircon tests and 274 framework
tests, followed by 30 frames and shutdown. The tracker reported exactly the
same four intentional KotekTesting allocations (144 bytes), `errors=0`, and no
engine/framework-owned live allocation (`build_cli/k27-full-tests-runtime.log`;
exit 70 is the intentional leak-report result). The 219th zircon test is the
`GetRenderName`/caller-buffer roundtrip contract.


## 2026-12-19 K27 resource-manager and LSan follow-up

The first full ASan/LSan run found 14 allocations (61,712 bytes): seven
`zircon_resource_manager` text-data objects and seven graphics-driver/loader
allocations. `zircon_resource_manager::shutdown` now joins the worker and deletes
its owned non-cache `m_dynamic_resources`; the destructor also routes through
`shutdown` when needed. After deploying the rebuilt `game.ktk`, the complete
rerun passed 219 zircon + 271 framework tests and all 51 UI workflows with no
resource-manager allocation left (`build-wsl-asan-gcc/
all-ui-after-resource-fix.log`).

LSan still exits 42 and reports exactly seven external graphics allocations
(3,304 bytes): 2,680 + 128 bytes from EGL context setup, two 56-byte GL
capability allocations, and four 128-byte Vulkan loader/NRI adapter-enumeration
allocations. These originate in Mesa/EGL/Vulkan loader state, not in a
zircon/kotek owner. They are individually identified here rather than hidden by
a suppression or described as a green LSan run. The resource fix reduced the
report by 58,408 bytes and eliminated every engine-owned entry.


## 2026-12-19 FullStatic native tracker result

Modern FullStatic (`KOTEK_DEVELOPMENT_TYPE=STATIC`, no test framework) built and
completed 30 frames with `live=0`, `errors=0`, and 762/762 allocations/frees
(`build_cli/k27-fullstatic-{build,runtime}.log`). This run also exposed and
removed a detached 700 ms splash thread whose tuple could survive shutdown.

Two complete UI attempts did not produce leak evidence: the first failed the
timing-sensitive sdk_camera field steps, the rerun failed bounding_sphere and
light steps (`config drift: false`). These are Z14 reliability failures, not
accepted as green or as proof of a leak. Logs: `build_cli/k27-fullstatic-all-ui{,-rerun}.log`. FullStatic's ordinary 30-frame zero-leak result above is
valid; UI timing/tracker-overhead work remains separate.


## 2026-12-20 Z39 kotek.core.testing migration

Zircon and kotek no longer use external KotekTesting/KotekMocking. Native GameKtk and modern
FullStatic each pass 219 zircon + 297 framework tests, 30 frames and shutdown
with `live=0` (`build_cli/k26-final-runtime-2.log`,
`build-static-leg/k26-runtime.log`). VS2013 passes 244 tests in both runners;
VS2017/2019 pass 253; WSL GCC/Clang each pass 219 + 295 with one expected NRI
skip. All runtimes exit 0.

Death output uses bounded streaming so verbose engine boot logs cannot truncate
away the expected marker. Native positive and negative behavioral evidence and
legacy output cleanup are recorded in `kotek/doc/git/en/validation.md`.


## 2026-12-20 Independent native testing API cleanup

The testing implementation uses its own bounded linker-descriptor registry,
fixed-storage mocks and streaming death-test runner. Compatibility names and the
external reference oracle were removed. Current results:

| Configuration | Result | Evidence |
|---|---|---|
| Standalone native probe | 23/23 | `build_cli/native-testing-probe-runtime-2.log` |
| GameKtk Debug | 219 + 297, `live=0`, exit 0 | `build_cli/native-testing-boot.log` |
| FullStatic Debug | 219 + 297, `live=0`, exit 0 | `build-static-leg/native-testing-runtime.log` |
| VS2013 FullStatic | 244/244 in both runners, exit 0 | `build_cli/native-testing-vs13-{build,runtime}.log` |
| WSL GCC | 219 + 295, one expected NRI skip, exit 0 | `build-wsl-gcc/native-testing-{build,runtime}.log` |
| WSL Clang | 219 + 295, one expected NRI skip, exit 0 | `build-wsl-clang/native-testing-{build,runtime}.log` |

Source and generated names contain no external test/mocking framework names.
WSL object and binary timestamps are newer than their sources despite clock-skew
warnings. The temporary VS2013 output tree was removed after validation.


## 2026-12-21 K27/Z40 final zero-leak and UI matrix

| Configuration | Verified result | Evidence |
|---|---|---|
| GameKtk Debug, VS2022 | 219 zircon + 297 framework tests; 51/51 UI; `live=0`, `errors=0`, exit 0 | `build_cli/k27-splash-final-all-ui.log` |
| FullStatic Debug, VS2022 | 219 + 297; 51/51 UI; `live=0`, `errors=0`, exit 0 | `build-static-leg/k27-splash-final-all-ui.log` |
| All-zircon-DLL Debug | 219 + 297; engine-confirmed 51 completed UI tests; `live=0`, `errors=0`, exit 0 | `build-k27-zircon-dll/k27-splash-final-all-ui.log` |
| Explicit-plugin editor/static game | `live=0`, `errors=0`, exit 0 (tests intentionally absent in PLUGIN mode) | `build-k27-plugin/k27-splash-final-editor.log` |
| Release GameKtk | 219 + 297; `live=0`; seven classified CRT residuals, 682 bytes; exit 0 | `build-k27-release/k27-splash-final-runtime.log` |
| WSL GCC | 219 + 295 with one expected NRI skip; death predicates and clean shutdown, exit 0 | `build-wsl-gcc/k27-death-child-runtime.log` |
| WSL Clang | 219 + 295 with one expected NRI skip; death predicates and clean shutdown, exit 0 | `build-wsl-clang/k27-death-child-runtime.log` |
| WSL ASan/LSan | 219 + 295 with one expected NRI skip; 51/51 UI; only seven external graphics allocations, 3,304 bytes | `build-wsl-asan-gcc/k27-death-child-all-ui.log` |

The ASan remainder consists of Mesa/EGL context state, two 56-byte GL capability
allocations and four 128-byte Vulkan-loader allocations. These are external
process-lifetime allocations, not engine/framework-owned leaks, and are retained
in the report instead of being suppressed. The Release CRT residuals are
separately classified from engine-owned allocations.

Focused regression evidence covers resource load/unload/shutdown, both mocking
sequence destruction orders and death predicates (including exit code 7). POSIX
death-test children alone disable LSan so their intentional status is preserved;
the parent remains fully instrumented. The all-zircon-DLL 51-test completion is
confirmed from `game.ktk` because editor.ui.dll log forwarding is incomplete.

Final logs were copied into `build_cli/k27-evidence`. Temporary `build-k27-*` and
`build-wsl-asan-gcc` trees were deleted after verifying no active compiler or test
process used them. The VS2022-first implementation rule is now recorded in both
AGENTS.md files.


## 2026-12-21 K2/Z35 offline v141_xp matrix

| Configuration | Verified result | Evidence |
|---|---|---|
| VS2022 gate, splash | 219 zircon + 297 framework tests; 30 frames; `live=0`, `errors=0`, exit 0 | `build_cli/k2-vs2022-gate-{build,boot}.log` |
| VS2022 gate after VFM changes | 219 + 297; 30 frames; `live=0`, `errors=0`, exit 0 | `build_cli/k2-vs2022-gate-{build-2,boot-2}.log` |
| VS2017 `(v141_xp)` FullStatic | 253 tests in both runners; 30 frames; PE 5.02; exit 0 | `build_cli/k2-vs17-fullstatic-xp-{build,runtime}.log`, `build_cli/k2-vs17-xp-headers.log` |
| VS2019 `(v141_xp)` FullStatic | 253 tests in both runners; 30 frames; PE 5.02; exit 0 | `build_cli/k2-vs19-fullstatic-xp-build-9.log`, `build_cli/k2-vs19-fullstatic-xp-runtime-2.log`, `build_cli/k2-vs19-xp-headers-2.log` |
| VS2017 `Debug-GameKtk (v141_xp)` | Full solution build; 253 + 227 tests; 30 frames; `kotek.exe` and `game.ktk` PE 5.02; exit 0 | `build_cli/k2-vs17-gamektk-xp-{build,runtime}.log`, `build_cli/k2-vs17-gamektk-xp-headers-{exe,game}.log` |
| VS2019 `Debug-GameKtk (v141_xp)` | Full solution build; 253 + 227 tests; 30 frames; `kotek.exe` and `game.ktk` PE 5.02; exit 0 | `build_cli/k2-vs19-gamektk-xp-build-3.log`, `build_cli/k2-vs19-gamektk-xp-runtime.log`, `build_cli/k2-vs19-gamektk-xp-headers-{exe,game}.log` |

The generator restores SDK paths after user `.props`, uses coherent SDK 8.1
headers with SDK 7.1A OS import libraries, selects the v141 dependency triplet
and defines `_WIN32_WINNT/WINVER=0x0501`. Explicit Console/Windows subsystems
remove MSB8030 and preserve the 5.02 target in PE headers. VS2013 emits no XP
variants; root and standalone XML/configuration checks pass.

This is modern-host validation only. Actual Windows XP boot and the D3D11-only
Sokol renderer replacement remain K19; modern CMake XP presets remain Z38.
Offline runners do not enable the process-wide memory tracker, so no `live=0`
claim is made for these legacy legs.

Temporary `build-vs17` and `build-vs19` (3.8 GB total) were removed after
process checks; all cited logs remain in `build_cli`. Free space is 124 GB.


## 2026-12-26 K23 runtime flags and deterministic simulation

| Configuration | Verified result | Evidence |
|---|---|---|
| VS2022 build and focused tests | 1 zircon determinism + 7 framework tests; `live=0`, exit 0 | `build_cli/k23-build-final.log`, `build_cli/k23-focused-tests.log` |
| VS2022 full boot | 220 zircon + 304 framework tests; 30 frames; `live=0`, `errors=0` | `build_cli/k23-full-boot.log` |
| VS2022 all UI workflows | 51/51 passed; `live=0`, `errors=0` | `build_cli/k23-ui-all.log` |
| Runtime flag integration | 640x480, monitor 0, hidden window, no-vsync, log file, ordered `App_Hide`/`App_Show`, seed 42 | `build_cli/k23-runtime-flags.log` |
| Exact determinism boot | 320x240, seed 123, fixed step 0.5 s; three frames = exactly 1500 ms; `live=0` | `build_cli/k23-determinism-exact.log` |
| Invalid flags | malformed width/monitor/sinks/step/seed warn and boot exits 0 with `live=0` | `build_cli/k23-invalid-boot.log` |
| Help/plugin terminal actions | ordinary core shutdown, exit 0 and `live=0`; generated plugin file was removed after verification | `build_cli/k23-help.log`, `build_cli/k23-plugin-terminal.log` |
| VS2013 FullStatic | 252 tests in both runners; 30 frames; help exits 0 | `build_cli/k23-vs13-{build,runtime,help}.log` |
| VS2017 FullStatic | 261 tests in both runners; 30 frames | `build_cli/k23-vs17-{build,runtime}.log` |
| VS2017 Sokol/CUSTOM flags | 320x240, hidden/no-vsync, fixed 0.5 s; three frames = 1500 ms | `build_cli/k23-vs17-flags.log` |
| VS2019 FullStatic | 261 tests in both runners; 30 frames | `build_cli/k23-vs19-{build,runtime}.log` |
| WSL GCC | 220 zircon + 302 framework passed, one expected NRI skip; 30 frames | `build-wsl-gcc/k23-{build,runtime}.log` |
| WSL Clang | 220 zircon + 302 framework passed, one expected NRI skip; 30 frames | `build-wsl-clang/k23-{build,runtime}.log` |
| Standalone generation | all three offline solutions include the new test and capacity 32 | `build_cli/k23-standalone-configure.log` |

The initial 3000-frame UI cap was correctly rejected as too small; the final run
used 50000 as a safety cap and all 51 workflows completed. WSL binaries are
newer than their sources despite clock-skew warnings.
Offline runners do not enable the process-wide memory tracker, so `live=0` is
claimed only for VS2022/native-tracker runs.

Boost.Log has the K23 code path, but no build/runtime claim is made: the current
minimal dependency package set has no Boost.Log headers. Its backend coverage
remains under K4; no dependency was installed for this task.

Temporary `build-vs13`, `build-vs17`, `build-vs19` and
`build_cli/kotek-standalone` trees were removed after checking active processes.
About 3.3 GB was reclaimed; free space is 122 GB. Logs remain in `build_cli`
and the two WSL build trees.


## 2026-12-26 Z38 CMake Visual Studio output presets

The ordinary VS2022 supported-layout matrix passed before the final XP/shared-
render fixes. Every row completed 30 frames and exited 0:

| VS2022 configuration | Tests | Evidence |
|---|---|---|
| Debug/Release FullStatic | 220 zircon + 303 framework, all passed | `build_cli/z38-vs22-{,release-}fullstatic-runtime.log` |
| Debug/Release GameKtk | 220 zircon + 303 framework, all passed | `build_cli/z38-vs22-{,release-}gamektk-runtime.log` |
| Debug/Release KotekStatic-ZirconDLL | 220 zircon + 303 framework, all passed | `build_cli/z38-vs22-{,release-}zircon-dll-runtime.log` |

The final C++17/static-container/Sokol/OWN XP matrix was rebuilt after those
fixes. Every configuration below completed 30 frames, exited 0, and produced PE
5.02 operating-system/subsystem metadata (`game.ktk` was inspected too where
applicable):

| VS2022 `(v141_xp)` configuration | Tests | Evidence |
|---|---|---|
| Debug FullStatic | 115 + 80, all passed | `build_cli/z38-vs22-fullstatic-xp-{build-final,runtime-final,pe-final}.log` |
| Debug GameKtk | 115 + 80, all passed | `build_cli/z38-vs22-gamektk-xp-{build-final,runtime-final,pe-kotek-final,pe-game-final}.log` |
| Debug KotekStatic-ZirconDLL | 115 + 80, all passed | `build_cli/z38-vs22-zircon-dll-xp-{build,runtime,pe-kotek,pe-game}.log` |
| Release FullStatic | 115 + 80, all passed | `build_cli/z38-vs22-release-fullstatic-xp-{build,runtime,pe}.log` |
| Release GameKtk | 115 + 80, all passed | `build_cli/z38-vs22-release-gamektk-xp-{build,runtime,pe-kotek,pe-game}.log` |
| Release KotekStatic-ZirconDLL | 115 + 80, all passed | `build_cli/z38-vs22-release-zircon-dll-xp-{build,runtime,pe-kotek,pe-game}.log` |

Preset outputs are isolated under `build-z38-vs22/p/<id>`. VS2022 exposes the
ordinary and XP configurations; VS2026 `zircon.slnx` exposes only the ordinary
configurations and contains no `v141_xp` entries. FullDLL and the arbitrary
mixed layout remain experimental under K18.

These XP results are modern-host validation only. The process-wide tracker is
off in these configurations, PE 5.02 is metadata rather than an actual-XP boot,
and the D3D11-only Sokol path still requires an XP-capable replacement. Those
items remain K19.


The first ordinary VS2022 build exposed an outer-target bug: XP SDK paths were
also applied to standard Debug/Release host tools. The generator now seeds XP
paths inside each nested `p/<id>` tree before `project()` compiler checks, writes
only XP-suffixed groups in the outer non-XP solution, and replaces one marked
block idempotently instead of duplicating properties on every configure.
Ordinary VS2022 and VS2026 builds then selected the normal Windows 10 SDK and
completed successfully.

| Final ordinary gate | Verified result | Evidence |
|---|---|---|
| VS2022 Debug, tracker ON | 220 zircon + 304 framework tests; 30 frames; `live=0`, `errors=0`, exit 0 | `build_cli/z38-vs22-default-{configure-final,build-final,runtime-final}.log` |
| VS2026 Debug, tracker ON | 220 zircon + 304 framework tests; 30 frames; `live=0`, `errors=0`, exit 0 | `build_cli/default-{configure-final,build-final,runtime-final}.log` |

The seeded Debug FullStatic XP preset was then configured, rebuilt and run again:
115 + 80 tests passed, 30 frames completed and exit was 0. Its generated targets
contain one marked block and one group per standard configuration. Evidence:
`build_cli/z38-vs22-fullstatic-xp-{build-seeded,runtime-seeded}.log` and
`build-z38-vs22/p/fsdx/Directory.Build.targets` (the temporary tree is removed
after the matrix; the generator check is reproducible by reconfiguring the preset).

The final VS2026 all-UI run completed **51/51 workflows**, confirmed 51 completed
workflows again during engine shutdown, and exited 0 with `live=0`, `errors=0`:
`build_cli/default-ui-final.log`.


## 2026-12-26 K19 modern-host C++17/v141_xp and UI matrix

| Configuration | Verified result | Evidence |
|---|---|---|
| VS2022 FullStatic/GameKtk/KotekStatic-ZirconDLL XP | 115 + 80 tests; 51/51 UI; exit 0 | `build_cli/k19-vs22-{fullstatic,gamektk,zircon-dll}-xp-ui*.log` |
| VS2017 FullStatic XP | 261 tests in both runners; 51/51 UI; PE 5.02 | `build_cli/k19-vs17-fullstatic-xp-{build-final,ui,pe}.log` |
| VS2019 FullStatic XP | 261 tests in both runners; 51/51 UI; PE 5.02 | `build_cli/k19-vs19-fullstatic-xp-{build-final,ui,pe}.log` |
| VS2022 ordinary Debug | 220 + 304; 30 frames; `live=0`, `errors=0` | `build_cli/k19-vs22-default-{build-current,runtime-current}.log` |
| VS2026 ordinary Debug | 220 + 304; 30 frames; `live=0`, `errors=0` | `build_cli/k19-default-{build-current,runtime-current}.log` |

The offline generator's stale GL/Vulkan macros initially caused eight ImGui
OpenGL3 unresolved externals. Regeneration with Sokol-only macros fixed the
source/declaration mismatch (`build_cli/k19-offline-regenerate.log`).

A ZirconDLL UI run then exposed a real cross-module abort in Sokol GPU stats.
OS-level traces proved the last call was `ImGui::GetIO()` from a module without
the owning device's current context. The device now caches exact font-atlas
memory at setup and never queries that context from `Get_GpuStats`; all trace
code was removed. Final focused checks are
`build_cli/k19-{vs17,vs19,vs22}-fullstatic-xp-ui-render-stats-current.log`,
`build_cli/k19-vs22-gamektk-xp-ui-render-stats-current.log`, and the complete
`build_cli/k19-vs22-zircon-dll-xp-ui-final.log` (51 confirmed, exit 0).

These runs used modern Windows. Actual XP imports/boot and an XP-capable
renderer remain K19; PE 5.02 is not an OS compatibility proof and VS2026 has no
installed `v141_xp` toolset.

## 2026-12-26 K28/Z41 compiler-compatibility preprocessor audit

The focused compatibility-macro inventory decreased from 20 to 18 in zircon
and from 326 to 315 in kotek. Common implementations replaced avoidable
language-version branches in console translation, enum trailing-zero counting,
UTF conversion and native-test text formatting. The VS2013 alignment guard and
C++20-only string-view alias assertion remain because unguarded variants fail
for demonstrated compiler/type reasons.

| Configuration | Verified result | Evidence |
|---|---|---|
| VS2022 Debug | 221 zircon + 305 framework tests; 30 frames; `live=0`, `errors=0`, exit 0 | `build_cli/k28-vs22-runtime-test-arrays.log` |
| VS2022 editor UI, serial final run | 51/51 workflows; engine-confirmed 51 completions; `live=0`, `errors=0`, exit 0 | `build_cli/k28-vs22-ui-final.log` |
| VS2013/v120 FullStatic | 253 tests in both runners; 30 frames; exit 0 | `build_cli/k28-vs13-runtime.log` |
| VS2017 FullStatic | 263 tests in both runners; 30 frames; exit 0 | `build_cli/k28-vs17-runtime-arrays.log` |
| VS2019 FullStatic | 263 tests in both runners; 30 frames; exit 0 | `build_cli/k28-vs19-runtime-arrays.log` |
| WSL GCC | Build success; 221 + 303 tests, one expected NRI skip; 30 frames; exit 0 | `build_cli/k28-wsl-gcc-build-arrays.log`, `build_cli/k28-wsl-gcc-runtime.log` |
| WSL Clang | Build success; 221 + 303 tests, one expected NRI skip; 30 frames; exit 0 | `build_cli/k28-wsl-clang-build.log`, `build_cli/k28-wsl-clang-runtime.log` |

The final UI run above supersedes `build_cli/k28-vs22-ui.log`; that earlier run
overlapped native build activity and is not used as final evidence. No source
changes were made between the final VS2022 build and the successful serial UI
run.

VS2026 is an **unavailable environment leg**, not a passing or failing code
leg. `build_cli/k28-default-build.log` shows CMake rejecting generator instance
`C:/Program Files/Microsoft Visual Studio/18/Community` before compilation.
`vswhere -all` reports that instance as `isComplete=false` and
`isRebootRequired=true` after an IDE update. The previous VS2026 220 + 304 gate
is retained above as historical evidence only; rerun K28 there after the IDE
installation is completed and the host is rebooted.

Tracked C/C++ LOC was recounted after the refactor: 165,989 zircon and 208,944
kotek. Rounded README badges therefore remain 166k and 209k.

After process checks, the temporary `build-z38-vs22`, `build-vs13`,
`build-vs17` and `build-vs19` trees were removed. All cited logs remain in
`build_cli`; WSL/dependency trees were retained. Free space increased from
85 GB to 119 GB (approximately 34 GB reclaimed).


## 2026-12-26 K19 selectable Sokol GLCORE33 backend

`KOTEK_SOKOL_BACKEND=AUTO|D3D11|GLCORE33` now selects the Sokol API explicitly;
AUTO chooses GLCORE33 for XP and D3D11 otherwise. XP+D3D11 is rejected during
configuration. The GL implementation uses WGL context creation/present/vsync,
GLSL 330 grid/model/CSG/gizmo shaders, homogeneous depth, and native GL dynamic
CSG buffers with partial updates and previous-binding restoration. D3D11 keeps
its DXBC path. Unit tests pin backend names, shader payload formats and depth
selection without constructing the large renderer on the test stack.

| Configuration | Verified result | Evidence |
|---|---|---|
| VS2022 `v141_xp`, Sokol GLCORE33 | 118 zircon + 81 framework tests; 30 frames; 51/51 UI; exit 0 | `build_cli/k19-xp-gl-{build,runtime,ui}.log` |
| VS2022, Sokol D3D11 | 118 + 298; `live=0`, `errors=0`; 51/51 UI with `live=0` | `build_cli/k19-sokol-d3d-{runtime,ui}.log` |
| VS2022 ordinary BGFX | 221 + 305; 30 frames; `live=0`, `errors=0` | `build_cli/k19-vs22-bgfx-runtime.log` |
| VS2013 FullStatic GLCORE33 | 255 tests in both runners; 51/51 UI | `build_cli/k19-vs13-{runtime,ui}.log` |
| VS2017 FullStatic XP GLCORE33 | 265 tests in both runners; 51/51 UI | `build_cli/k19-vs17-{runtime,ui}.log` |
| VS2019 FullStatic XP GLCORE33 | 265 tests in both runners; 51/51 UI | `build_cli/k19-vs19-{runtime,ui}.log` |
| WSL Clang | 221 + 303 tests with one expected NRI skip; 30 frames; exit 0 | `build_cli/k19-wsl-clang-{build,rebuild,runtime}.log` |

The real GL framebuffer was inspected at `build_cli/k19-xp-gl-framebuffer.bmp`:
the grid and ImGui editor are rendered, not merely cleared. `dumpbin` imports
show no D3D11/DXGI dependency in the XP GL binaries; `game.ktk` imports
`OPENGL32.dll` (`build_cli/k19-xp-gl-imports-{kotek,game}.log`). Offline
solutions were regenerated with the GL macro, native backend header and
`opengl32.lib` dependency.

These are modern-host results. Actual Windows XP execution and a real
GL3.3-capable XP driver remain unverified; PE metadata and import inspection
are not an actual-OS boot. VS2026 is deferred until the owner completes the
pending IDE update/reboot. Temporary VS trees were removed after their logs
were preserved; approximately 40 GB was reclaimed and about 110 GB remained
free at that checkpoint.


### WSL GCC build-throughput result

The native-ext4 experiment placed only the build tree at
`/tmp/zircon-build-gcc-fast`; sources and dependency prefixes remained on
`/mnt/d`. Configure completed in 810.3 s plus 10.7 s generation (including
dependency downloads). GCC then built and linked all 523 steps successfully;
Ninja's final span was 2,927.2 s (48 min 47 s), and the complete background task
finished in about 1 h 1 min with exit 0.

A same-output comparison does **not** show a speedup. Across 538 outputs present
in both Ninja logs, the first NTFS durations total 12,106.9 s versus 22,701.2 s
on ext4 with `-j8` (the latter is about 1.88x more command time). Comparing the
latest NTFS records gives 11,414.4 s versus 22,697.9 s (about 1.99x). An early
average over all log records was rejected as an invalid mixed-workload metric.

These logs are not a controlled benchmark: parallel levels and command history
differ, and sources/dependencies still cross the `/mnt/d` boundary. Therefore
no ext4 speedup is claimed. A controlled same-revision test with source+build
on the same filesystem and separate `-j4`/`-j8` runs remains pending; build-only
ext4 placement is not accepted as an optimization.


### Final VS2022 recheck after test-namespace cleanup

The two new shader assertions were changed only to the canonical
`KUN_KOTEK KUN_KTK` wrappers. A fresh VS2022 configure/build/runtime then passed
221 zircon + 304 framework tests, completed 30 frames and exited 0:
`build_cli/k19-vs22-final-{configure,build,runtime}.log`. This clean gate has the
process tracker off; the separate ordinary BGFX row above (221 + 305 with
`live=0`) is the tracker-enabled configuration. The one-test difference is
configuration, not a skipped regression.


The verified temporary `build-vs22-final` tree was then removed. Free space on
`D:` increased from 93 GB to 111 GB (18 GB reclaimed); all cited configure,
build and runtime logs remain in `build_cli`.


## 2026-12-27 K19 final full WSL GCC gate

The original GCC tree with `KOTEK_NRI=ON` completed all 140 remaining build
steps and the runtime passed **221 zircon + 303 framework tests**, with one
expected `KotekRenderNRI.DeviceLifecycle` skip, 30 frames, clean shutdown and
exit 0. Evidence: `build_cli/k19-wsl-gcc-full-{build,runtime}.log`.

This supersedes the reduced `KOTEK_NRI=OFF` ext4 experiment as the full GCC
compatibility gate. That separate configuration also passed its available
207 + 298 tests and 30 frames (`build_cli/k19-wsl-gcc-native-rebuild.log` and
`build_cli/k19-wsl-gcc-runtime.log`), but is intentionally not presented as the
full 221 + 303 matrix. Clang's matching final gate is
`build_cli/k19-wsl-clang-{rebuild,runtime}.log`: 221 + 303, one expected NRI
skip, 30 frames and exit 0.


The temporary `/tmp/zircon-build-gcc-fast` experiment tree was also removed
after its build/runtime logs were preserved. The maintained `build-wsl-gcc`,
`build-wsl-clang`, dependency and tool trees remain available.


## 2026-12-27 validation cadence and VS2026-only check

Routine validation now uses VS2022-first, then affected VS2013/VS2026 builds
and focused tests. VS2017/2019 and BOTH WSL compilers move to the full matrix
run after every ten completed implementation tasks, together with every
supported configuration and complete UI coverage. Portability remains a code
requirement between full gates; unrun configurations are never claimed green.

The requested VS2026-only check did not reach compilation. `vswhere -all`
still reports the VS2026 instance as `isComplete=false`, `isLaunchable=false`
and `isRebootRequired=true`. CMake rejects the configured instance before
project generation because the Visual Studio Installer does not know it:
`build_cli/vs26-check-configure.log`. No build log exists, and no tests, UI
workflows, other compilers or full-matrix runs were executed for this check.
This remains an environment blocker, not a project-source failure.
