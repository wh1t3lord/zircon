# AGENTS.md — zircon (engine, layer 2)

> Last updated: 2026-12-11. Read `kotek/AGENTS.md` too. Keep this file short:
> current rules and unfinished work only, not implementation history.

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
9. **Portable backend structure.** Keep one implementation per class. Put OS
   differences under `KOTEK_USE_PLATFORM_*`, C++ library-feature differences
   under explicit standard/feature macros, and use `KOTEK_USE_LEGACY_COMPILER`
   only for genuinely unsupported language features. Backend choice is per
   module: established OSS, kotek `OWN`, or a marked user-override block.
   `KOTEK_USE_NOT_CUSTOM_LIBRARY` means only the global STD/Boost base-library
   choice; never overload it as an independent per-module selector. `EMB/DYN/
   HYB` selects container storage independently. OWN backends require API,
   behavior and performance parity tests against their OSS reference.
10. **Offline IDE contract.** CMake generates VS2022+; VS2013/2017/2019 use the
   offline generator. Commit `.sln`/`.vcxproj`, ignore generated configuration
   headers, keep `kotek` first as startup, separate kotek/zircon solution
   filters, and set debugger working directories by relative path to the
   generating repository root. Apply the same contract to future IDEs and test
   every supported static/implicit-DLL/explicit-plugin/per-module linkage mode.
   In mixed builds, keep each stateful dispatcher and its backend in one binary:
   renderer/bgfx, UI/ImGui and the core/window-manager/window/GLFW chain must
   not straddle an explicit-plugin boundary.
   Review external-library updates against the whole toolchain matrix: VS13/
   17/19, modern C++17/C++20, `v141_xp`, WSL GCC and Clang, and new toolchains.

## Tests and verification

- Tests are living code: update or remove outdated tests with the behavior.
  Prove contracts and edge cases, not method presence. Heavy stress stays
  under `ZIRCON_TESTS_HEAVY`; keep a lightweight default tier.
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
- Focus runtime tests with `GTEST_FILTER=...` in the environment. Both test
  runners preserve that filter; a `--gtest_filter` argv flag may be consumed by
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
build_cli/bin/Debug/kotek.exe --no_splash --editor_imgui --ui_test=all --kotek_frames=3000
./validate_all_configs.bat                       # required pre-push gate
```

Update CMake/runtime flag documentation in the same commit. Before committing or
pushing on Windows, compile and test with BOTH GCC and Clang under WSL as well as
MSVC. Keep logs inside build trees and report skipped/unavailable legs honestly.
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
| Z24 | Finish renderer gaps: real LOD simplification, HZB occlusion, scene camera/material data | active |
| Z34 | Restore component-field editing with typed descriptors, inspector widgets, journaled commits and UI tests | open |
| Z35 | Offline static and explicit shared-`game.ktk` solutions | done (2026-12-10); full-DLL/mixed generation remains in kotek K2/K18 |
| Z36 | Complete Sokol scene passes and bgfx framebuffer/workflow parity | open |
| Z37 | Curate `game.ktk` exports and complete the long-term API/ABI audit with kotek K25 | open, last |
