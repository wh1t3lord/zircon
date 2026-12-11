# Validation archive

This file preserves dated evidence and local log paths. It is not a claim that
later source changes are automatically covered. Logs stay in ignored build trees;
rerun the affected configuration when code changes.

## 2026-12-11 integrated checkpoint

### Offline output coverage

| Offline variant | Output model | State |
|---|---|---|
| `ide/vs/vs13`, `vs17`, `vs19` | all modules static; `kotek.exe` | generated and validated |
| `ide/vs/vs13-shared`, `vs17-shared`, `vs19-shared` | static kotek + explicitly loaded `game.ktk` | generated; v120 validated after the final source changes |
| standalone `kotek/ide/vs/vs13` | standalone static framework | generated and validated |
| full-DLL | kotek and zircon modules as DLLs | **not generated or supported; dependency cycles remain in K18** |
| arbitrary per-module mixed | selected static/implicit-DLL/explicit-plugin modules | **not generated offline; cycle-free groups and invocation manifests remain K2/K18** |

The committed `.sln`/`.vcxproj` files are maintained source artifacts. Generated
configuration headers, IDE state, build directories, user settings and logs are
not committed.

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
- Explicit-plugin/static-game: all 30 UI workflows and clean shutdown. Zero gtest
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
- `v141_xp` cannot be validated because that toolset is not installed.
- Sokol currently renders editor UI, but scene passes are metadata-only; real
  scene/framebuffer parity with bgfx remains zircon Z36.
- The generated graphics-development `game.ktk` export definition contained
  81,587 functions + 30,311 data exports (111,898 total), above the documented
  65,535 export-limit warning. The export surface requires deliberate curation
  under zircon Z37 / kotek K25, not warning suppression.
