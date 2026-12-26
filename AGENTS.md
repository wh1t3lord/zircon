# AGENTS.md — zircon (engine, layer 2)

> Last updated: 2026-12-27. Read `kotek/AGENTS.md` too. Keep this file short:
> current rules and unfinished work only, not implementation history.
> Session history: [HISTORY.md](HISTORY.md). Task plans: [TASKS.md](TASKS.md).

## Scope

`kotek (framework) → zircon (engine) → game/business logic`. Zircon proves
kotek in practice and produces `game.ktk` from `src/engine`. `kotek/` is a
submodule: commit there first, then update its pointer here.

## Non-negotiable rules

1. **Embedded containers only.** ETL-only means STATIC CONTAINERS ONLY.
   Engine, runtime and tests use kotek aliases resolving to ETL/static storage
   (`static_vector_t`, `array_t`, `static_cstring_t`). No dynamic `std`
   containers/strings, raw `char[]`, hybrid/PMR storage or hidden reallocation.
   Keep the embedded-config guard active. Native legacy-compiler ports
   (including VS2013/v120 and every compiler without the required C++20
   features) must use this static-only configuration; dynamic/hybrid containers
   and unsupported implementations stay behind preprocessor feature guards,
   never STL fallbacks.
2. **Kotek wrappers only.** Do not call STL, CRT, OS or third-party APIs
   directly (including math, algorithms, filesystem and threading). Add the
   missing wrapper/backend to kotek first, then consume it. All ImGui calls go
   through `ktkIImguiWrapper`. Host tools are a separate exception only where
   documented; VS2013-targeted code is strictly ETL-only. Backend replacement
   must preserve the public API and observable behavior, not merely link: Sokol
   is the v120 replacement for bgfx, and its passes must pass the same editor/
   game workflows and framebuffer checks as bgfx. No-op renderers are build
   scaffolding only, never a completed backend.
3. **Data-oriented memory.** Prefer lookup tables over arrays/static vectors;
   hash maps need written justification. Use the smallest stored integer type,
   native words for loops, named capacities, SoA/AoSoA/pools/ring buffers for
   hot data, and bounded streaming over runtime caches. No magic capacities.
4. **No static storage duration.** No mutable globals, function-local
   `static`, or static class members. State belongs to an owner, context or
   registered service. Read-only constexpr POD and pristine vendored code are
   documented exceptions. `static` container types are unrelated and allowed.
5. **No exceptions.** No `try/catch`, throws or exception-driven validation.
   User data fails gracefully with a bounded result and useful diagnostics.
6. **Layer boundaries and namespace macros.** Never write `Kotek::` or
   `kotek::` qualifications. Compose `KUN_KOTEK KUN_CORE`, `KUN_KOTEK KUN_KTK`,
   `KUN_KOTEK KUN_JSON`, etc.; `KUN_*`/`kun_*` include `::`, while `KN_*`/`kn_*`
   do not. This preserves CMake namespace renaming. Cross-module contracts pass
   scalars, POD, C strings or handles—not container/JSON ownership. Third-party
   types stay behind kotek.
7. **Assets and shaders.** Slang only. Game assets live under
   `data_game/<semantic>`; user/runtime/test output lives under `data_user`.
   Never add committed top-level asset/output directories. Keep JSON compact
   through the shared key codec and preserve legacy-read compatibility.
8. **Simple changes only.** Keep diffs scoped, avoid speculative abstractions,
   and do not claim unsupported open-mesh/general-CSG behavior as complete.
9. **Portable backend structure.** Keep one implementation per class. Every
   backend's renderer/executor/pass/shader implementation lives in
   `src/render/<backend>/` (`bgfx`, `nri`, `sokol`); never place it in another
   backend's folder. Only explicitly backend-free contracts may be shared.
   C++20 is the project standard, but prefer the oldest common syntax that expresses the
   same semantics cleanly (usually the VS2013-compatible C++11 subset) instead
   of creating C++20/C++17/legacy branches. Do not scatter compatibility
   `#ifdef`s or fork implementations. Centralize unavoidable keyword/library
   gaps in existing feature macros/wrappers; a preprocessor branch is justified
   only for a real platform/backend/feature difference that has no equivalent
   common implementation. Put OS differences under `KOTEK_USE_PLATFORM_*` and
   use `KOTEK_USE_LEGACY_COMPILER` only for genuinely unsupported language
   features. Backend choice is per module: established OSS, kotek `OWN`, or a
   marked user-override block. `KOTEK_USE_NOT_CUSTOM_LIBRARY` means only the
   global STD/Boost base-library choice; never overload it as an independent
   per-module selector. `EMB/DYN/HYB` selects container storage independently.
   OWN backends require API, behavior and performance parity tests against
   their OSS reference.
10. **Offline IDE contract.** CMake generates VS2022+; VS2013/2017/2019 use ONE
   offline solution per version. On Windows, every CMake configure builds the
   generator inside the active build tree and refreshes or creates all three
   solutions (`KOTEK_OFFLINE_SOLUTIONS_AUTO=OFF` opts out). Its Debug/Release
   solution configurations are
   `FullStatic`, `GameKtk`, `FullDLL`, `KotekStatic-ZirconDLL`,
   `KotekDLL-ZirconStatic`, and `Custom`; standalone kotek keeps only applicable
   presets. VS2017/2019 also emit `(v141_xp)` variants (C++17/static containers,
   `_WIN32_WINNT=0x0501`, explicit 5.02 subsystems); VS2013 emits none. Use
   coherent SDK 8.1 headers and SDK 7.1A OS import libraries. Sokol AUTO selects
   GLCORE33 for XP and D3D11 otherwise; actual XP OS with a GL3.3-capable driver
   remains K19. Map presets to local project configurations
   and isolate every output directory. FullStatic/GameKtk are the supported
   layouts; FullDLL/mixed remain K18 validation work. Custom defaults to
   full-static and arbitrary per-project edits are the user's responsibility.
   Commit `.sln`/`.vcxproj`, ignore
   generated configuration headers, keep `kotek` first as startup, separate
   kotek/zircon solution filters, and set debugger working directories by
   relative path to the generating repository root. Apply the same contract to
   future IDEs and test every supported static/implicit-DLL/explicit-plugin/
   per-module linkage mode.
   In mixed builds, keep each stateful dispatcher and its backend in one binary:
   renderer/bgfx, UI/ImGui and the core/window-manager/window/GLFW chain must
   not straddle an explicit-plugin boundary.
   Review external-library updates against the whole toolchain matrix: VS13/
   17/19, modern C++17/C++20, `v141_xp`, WSL GCC and Clang, and new toolchains.
11. **Build-tree hygiene is part of done.** Before creating another build tree,
   after every validation matrix, and before reporting a task complete, check
   free disk space and remove temporary configure directories and superseded
   generated build trees. Keep only `build`, `build_cli`, `build-static-leg`,
   `build-wsl-gcc`, `build-wsl-clang`, `build-wsl-deps`, `build-wsl-tools`, plus trees explicitly needed by the
   current task; update this list when that active set intentionally changes.
   Verify paths and that no compiler/test process uses a tree before deletion;
   never delete sources, assets, user data or unfamiliar directories. Keep
   transient logs inside build trees and report removed paths and reclaimed
   space. Do not postpone this cleanup to a later session.

## Tests and verification

- **VS2022-first + routine compiler gate.** Implement and validate each task on
  VS2022 first. After its affected tests are green, build the affected targets
  on VS2013/v120 and VS2026; do not run VS2017/2019 or WSL for every task. Any
  later functional change restarts the VS2022 gate. If VS2026 is unavailable or
  incomplete, record that leg as blocked instead of silently substituting another
  compiler or claiming it passed.
- **Ten-task full matrix.** After every ten completed implementation tasks, run
  all supported configurations/linkage modes and the complete tests/UI matrix,
  including VS2017/2019 and BOTH WSL GCC and Clang. `validate_all_configs.bat`
  belongs to this full gate, not to every per-task push. Between full gates keep
  code portable by construction and run focused affected tests/UI workflows;
  never claim a configuration that was not run.
- Tests are living code: update or remove outdated tests with the behavior.
  Prove contracts and edge cases, not method presence. Heavy stress stays
  under `ZIRCON_TESTS_HEAVY`; keep a lightweight default tier.
- **No third-party unit-test/mocking frameworks.** New tests use only the native
  `kotek.core.testing` API in `kotek/src/kotek.core.testing/include/kotek_core_testing.h`;
  mocks use `kotek_mocking.h`. The framework and every new test must compile
  under VS2013/v120 with the C++11 subset and feature macros only for real gaps.
  Leak reports must identify ownership; never hide a real engine leak by
  suppressing diagnostics.
- Offline test objects need explicit empty registrars called by `run_unit_tests`
  or the static linker discards them. Legacy section sentinels belong only to
  the `kotek.game` runner TU, never to individual test TUs.
- Every component mutation is journaled. Cover add/delete/edit, every
  serialized field, combinations, exact undo/redo and journal reopen.
- Every new editor widget/interaction ships a Z17 UI workflow. Exercise real
  ImGui input and assert engine state; also inspect real framebuffer output
  for renderer/UX work. Do not leave modal asserts, hangs or silent exits.
- Run UI harnesses serially, even from different build trees: they share
  `data_user/game_config.json`, scene state and the command journal. Concurrent
  UI runs invalidate drift checks and are not valid evidence of a code failure.
  After NRI editor runs restore the bgfx scene pass set; after graphics-development
  runs restore its persisted feature (`2ek4:false` in short-key configs) and
  verify a non-gfx boot has no override warning. Exit `0` alone is not a pass:
  verify the expected test count and `[  PASSED  ]`, with no `[  FAILED ]`,
  assertion or config-drift markers in the final log.
- Focus runtime tests with `KTK_TEST_FILTER=...` in the environment. Both test
  runners preserve that filter; a `--ktk_test_filter` argv flag may be consumed by
  the first runner and lost by the second.
- For target-scoped WSL builds, build `kotek`, not only `zircon`: the executable's
  post-build step deploys the fresh `game.ktk` beside it. Do not edit sources
  during a validation build; rerun it after any late edit and check object
  timestamps when clock skew is reported. A timed-out native build may leave
  compiler processes alive: inspect the process tree before retrying, never run
  two builders over one tree.
- Build with `--parallel 4`. Run automation from the zircon root using
  `build_cli` and `KOTEK_ASSERT_STDERR_ROUTING=ON`, never the native assert
  build. Use bounded frame/time budgets and keep logs inside the build tree.
  Direct compiler invocations must route every output (`/Fo`, `/Fd`, `/Fe`) to
  an ignored build tree, never the repository root.
- Concurrent configure processes MUST guard every source-tree codegen section
  with the same `file(LOCK ... GUARD PROCESS)` scope. Generate into a build-tree
  staging directory and publish only completed files through
  `configure_file(... COPYONLY)`; compilers must never read partial output.

```bash
cmake -S . -B build                              # native asserts/debugger
cmake -S . -B build_cli -DKOTEK_ASSERT_STDERR_ROUTING=ON
cmake --build build_cli --config Debug --parallel 4
# Full UI and every configuration belong to the ten-task gate:
build_cli/bin/Debug/kotek.exe --no_splash --editor_imgui --ui_test=all --kotek_frames=3000
./validate_all_configs.bat
```

Update CMake/runtime flag documentation in the same commit. Routine pushes use
the affected VS2022/VS2013/VS2026 gates; VS2017/2019 and BOTH WSL compilers are
required at the ten-task full-matrix gate, not on every push. Keep logs inside
build trees and report skipped/unavailable legs honestly.
Dated results and exact log paths live in
[doc/git/en/validation.md](doc/git/en/validation.md); they are historical evidence,
not a substitute for rerunning an affected leg.

## Task registry

| ID | Remaining work | State |
|----|----------------|-------|
| Z3 | bgfx pass-library split and hot reload | done (2026-12-11) |
| Z5 | NRI editor/game passes, static/shared split and hot reload | done (2026-12-05) |
| Z7 | Static ETL/container and kotek-wrapper migration | done (2026-12-05); inactive ENTT guards remain with that backend |
| Z8 | Resolve live TODOs: scene serialization, graceful format rejection, dead code and backend traps | active |
| Z14 | Expand functional coverage for every class/public function; keep suites current | active |
| Z18 | Finish mutable static-storage purge, including kotek K24 | active |
| Z21 | Bake per-scene feature manifests/POD; remove game-pass per-frame component probes | open |
| Z24 | Finish renderer gaps: real LOD simplification, HZB occlusion, scene camera/material data | paused for owner editor/game feedback |
| Z34 | Restore component-field editing with typed descriptors, inspector widgets, journaled commits and UI tests | done (2026-12-12) |
| Z35 | Unify offline VS solutions and validate FullStatic/GameKtk presets | done (2026-12-21); VS2017/2019 FullStatic/GameKtk and their v141_xp variants green; FullDLL/mixed remain kotek K2/K18 |
| Z36 | Complete Sokol scene passes and bgfx framebuffer/workflow parity | done (2026-12-12) |
| Z37 | Curate `game.ktk` exports and complete the long-term API/ABI audit with kotek K25 | open, last |
| Z38 | Add real output-preset selection to CMake-generated VS2022+ solutions | done (2026-12-26); supported ordinary and six VS2022 XP presets green; final ordinary gates pass 220+304 and 51/51 UI with `live=0`; FullDLL/mixed remain K18 |
| Z39 | Migrate every zircon test/runner to the independent `kotek.core.testing` API and remove external test/mocking packages and compatibility names | done (2026-12-20); counts preserved, native/legacy/WSL matrices green, native `live=0` |
| Z40 | Fix all shutdown leaks and prove zero live allocations for every supported output/linkage mode | done (2026-12-21); supported Windows/WSL matrices green, external graphics/CRT residuals documented |
| Z41 | Audit and minimize compiler-compatibility `#ifdef` branches while preserving one common implementation | done (2026-12-26); VS2022/legacy/WSL and 51/51 UI green; VS2026 rerun awaits completion of the pending IDE update/reboot |
| Z42 | Run controlled WSL source+build filesystem and `-j4`/`-j8` benchmarks | open; build-only ext4 showed no speedup; see TASKS.md |
