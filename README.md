# zircon

[![build](https://github.com/wh1t3lord/zircon/actions/workflows/build.yml/badge.svg?branch=main)](https://github.com/wh1t3lord/zircon/actions/workflows/build.yml)
[![tests](https://github.com/wh1t3lord/zircon/actions/workflows/tests.yml/badge.svg?branch=main)](https://github.com/wh1t3lord/zircon/actions/workflows/tests.yml)
[![zircon LOC](https://img.shields.io/badge/zircon%20C%2FC%2B%2B%20LOC-171k-blue)](https://github.com/wh1t3lord/zircon)
[![kotek LOC](https://img.shields.io/badge/kotek%20C%2FC%2B%2B%20LOC-216k-blue)](https://github.com/wh1t3lord/kotek)

zircon is a game engine built on the [kotek](https://github.com/wh1t3lord/kotek)
framework — and its practical proof. It is the second layer of the stack
(**kotek** → **zircon** → game content) and is developed as an embedded-style
foundation: strict memory budgets, static data structures, and streaming over
materialization.

For non-specialists: if kotek is the groundwork, zircon is the building that
proves the groundwork holds. Everything the framework promises — modularity,
replaceability, discipline — this engine consumes, stresses, and demonstrates
in practice.

## The stack at a glance

| Layer | Responsibility | What consumers can replace |
|---|---|---|
| **kotek** | Interfaces, containers, memory, OS/filesystem, module dispatch, render/UI backends | Individual implementations, backends, and complete modules |
| **zircon** | ECS, editor/game sessions, resources, rendering, editor tooling | The whole engine as `game.ktk`, or its modules and passes |
| **Game content** | Game-specific systems, scenes, assets, and business logic | A new layer without modifying kotek or zircon |
| **Plugins** | `plugins/<module>.dll` or `plugins/plugins.json` overrides | Built-in module entries in every supported linkage mode |

## Current engine systems

| Area | Implemented and tested behavior |
|---|---|
| Editor | Component inspection/editing, CSG modelling, grid/projections, gizmo, Play/ESC, 51 automated UI workflows |
| Undo/redo | Full-retention journaled history, snapshots, component/CSG edits, exact undo/redo |
| Rendering | Executor/pass split, hot-swappable bgfx passes, NRI D3D12 path, Sokol legacy path |
| Resources | Packed and unpacked lookup, zlib archives, streaming VFM, embedded defaults |
| Localization | One active locale in memory, streaming language switches for editor/game |
| Output layouts | Static, `game.ktk`, and zircon-DLL presets; experimental full-DLL/mixed layouts |
| Legacy | Generated VS2013/2017/2019 solutions and C++17/static-only `v141_xp` presets on VS2022 |

See [HISTORY.md](HISTORY.md) for verified changes and [TASKS.md](TASKS.md) for
remaining work. A compatibility matrix run on a modern Windows host is not a
claim that the D3D11 renderer runs on Windows XP.

## What zircon demonstrates

<p align="center">
  <img src="doc/git/engine-overview.svg" alt="zircon engine overview — game manager, sessions, ECS, undo/redo journal, render split, resource manager" width="880"/>
</p>

- **Embedded discipline enforced at compile time.** The engine builds only
  against kotek's embedded configuration — static containers, no hidden
  reallocation — and a hard compile-time guard rejects any other configuration.
  This is a rule the codebase enforces, not a convention it hopes for.
- **Full-retention undo/redo.** An append-only journal with periodic snapshots:
  history is never truncated and survives restarts. Verified by a 100,000-command
  randomized stress test — full undo to origin is byte-identical, redo replays
  identically, and the journal stays compressed and bounded on disk.
- **Editor and game sessions.** An ImGui-based editor (command history,
  inspector, a runtime render-pass management window, and other tool windows)
  runs beside the game session, each with its own render pipeline.
- **A two-project render architecture.** An executor (render graph and GPU
  resource management) is separated from a pass library that hot-swaps in
  graphics-development mode: edit a render pass, rebuild one library, and the
  running editor reloads it without restarting (its own section below). bgfx
  drives rasterization; NVIDIA NRI (DirectX 12, phase one operational) is the
  Vulkan/ray-tracing path.

<p align="center">
  <img src="doc/git/render-split.svg" alt="render architecture — executor and hot-swappable passes library with the reload loop" width="880"/>
</p>

- **The engine as a replaceable module.** zircon itself builds as a single
  loadable module (`game.ktk`) of kotek's launcher — the framework's plugin
  philosophy applied to the engine itself.

<p align="center">
  <img src="doc/git/undo-journal.svg" alt="full-retention undo/redo — append-only journal with snapshots, proven by a 100k-command stress test" width="880"/>
</p>

## Flagship feature: hot-swappable render passes

<p align="center">
  <img src="doc/git/zircon_render_passes_hotreload.svg" alt="render pass hot-reload — watch, shadow copy, frame-boundary swap, recreate" width="880"/>
</p>

**What it is.** Rendering is split in two. The executor (`zircon.render`)
owns the frame, the render graphs, and every GPU resource. The pass library
(`zircon.render.passes.bgfx`) owns the passes themselves — present, editor
grid, gizmo, models, imgui. In a default build the library is statically
linked and the split costs nothing. Built with
`ZIRCON_GRAPHICS_DEVELOPMENT=ON`, the same library is a DLL the running
editor reloads on the fly: edit a pass's source, rebuild one library, and the
change is on screen at the next frame boundary — the editor never restarts
and never drops a frame.

**Why it's cool.** Iteration speed is the feature every graphics programmer
feels in their hands, and the mechanism behind it is deliberately boring: a
polling watcher notices the rebuilt DLL, the engine loads a *shadow copy*
(the real file is never locked, so your next rebuild always links), and the
swap happens exactly where it is safe — at a frame boundary, with every pass
destroyed through the library that created it before that library unloads. A
broken build can never take the editor down: a failed candidate is rejected
before the swap and the old library keeps drawing. The same seam carries the
per-session pass sets (scene file → config → built-in default), the Render
Passes editor window (enable, disable, reorder, add, remove at runtime), and
the live classic ↔ GPU-driven A/B toggle for the game's model pass.

**Why modern engines lack it.** Most engines bake their renderer modules into
one monolithic binary: a pass is code-frozen at ship, and "hot reload" means
a scripting layer or an editor restart. A genuinely swappable code library
demands ABI discipline — objects created and destroyed inside the same
module, no ownership shared across the boundary, no module-local statics on
the seam — and most codebases never enforce it, so the feature never becomes
safe enough to ship. Here the discipline is structural: the host and the
library meet at a four-function C-ABI surface (count / name / create /
destroy), passes carry POD and handles only, and GPU resources stay
executor-side by construction.

**The honest review.** The discipline *is* the cost. A reload recreates
passes — it does not migrate them — so a pass that accumulates state must
keep it outside the library. Rich types cannot cross the seam; everything is
names, opaque pointers, and POD. The module-boundary rules are enforced by
asserts and review rather than the type system, and violating one crashes at
the swap, not at the edit. And the mechanism is concrete, not abstract:
Windows + bgfx today, with the NRI pass library shaped for the same split but
not yet reloading. Full protocol:
[doc/git/en/render_passes.md](doc/git/en/render_passes.md).

## Flagship feature: plugin overrides — a framework that cannot die to abandonment

<p align="center">
  <img src="doc/git/zircon_plugin_override.svg" alt="plugin override flow — every module entry call consults the plugins/ registry first" width="880"/>
</p>

**What it is.** Every kotek module — containers, logging, math, filesystem,
windowing, render backends — enters and leaves the process through four
uniform entry points (`InitializeModule_*` / `ShutdownModule_*` /
`SerializeModule_*` / `DeserializeModule_*`), and every call to them is
**override-first**: before the built-in runs, the framework consults the
`plugins/` folder next to the data directories. Drop
`plugins/<module-folder-name>.dll` there — or map the module to your own file
name in `plugins/plugins.json` (the json wins) — and your implementation runs
instead of the built-in. In every linkage mode: static `.lib`, implicit
`.dll`, and explicit-load plugin builds alike. zircon itself rides the same
philosophy from the other side: the whole engine is `game.ktk`, the
launcher's replaceable game module.

**Why it's cool.** Replace one module, several, or all of them — a faster
container, a logging backend wired to your infrastructure, a windowing layer
for a platform the project never shipped. No fork, no patch queue, no waiting
on upstream: if the original developers walk away, a community can keep every
part of the framework alive indefinitely, one module at a time. The override
surface is discoverable from the binary itself — `--kotek_plugins_template`
and `--kotek_plugins_modules` write the skeleton files listing every module
the build knows.

**Why modern engines lack it.** DLL-level module replacement needs an
ABI-stable, uniform entry contract maintained across the *whole* codebase —
one signature for every module, a generated registry mapping names to
symbols, and the standing rule that module code only talks through
interfaces. Engines that grew organically bake modules together with direct
calls; by the time replacement is wanted, the call graph is inseparable.
kotek enforced the single invoke macro and the registry from the start, so
override-first dispatch was an additive change rather than surgery.

**The honest review.** Overrides replace whole module entries, not individual
functions, and a plugin can only implement interfaces it knows — extending
the interface set still takes a source change. The entry contract is
deliberately narrow (`bool(ktkMainManager*)`, C linkage); everything richer
flows through the main manager's interface slots. Inside your DLL you live by
the same module-boundary rules as the engine; a failed load or a typo'd
export name falls back to the built-in with only a warning in the log; and a
loaded override stays mapped until the process exits — swapping a plugin
means restarting. Full reference:
[doc/git/en/plugins.md](doc/git/en/plugins.md).

## Who this repository is for

- **Engine programmers** evaluating architecture: the engine shows the
  framework's contracts under real load, including their failure modes and how
  they were fixed (documented in `AGENTS.md`).
- **Students**: a complete, honest example of an engine layer — sessions, ECS,
  command history, render graphs — written to be read.
- **Managers and reviewers**: this is the second of two substantial, working
  repositories designed and maintained end-to-end by one engineer.

## Building

Modern builds require a C++20 compiler and CMake 3.21+. kotek is a git
submodule. CMake generates Visual Studio 2022+ solutions; older Visual Studio
versions use the offline solutions generated automatically during a Windows
configure.

```bash
git clone --recursive https://github.com/wh1t3lord/zircon.git
cd zircon
cmake -S . -B build
cmake --build build --config Debug --parallel 4
```

The default layout is unchanged: the framework and zircon modules are static,
and zircon links into `game.ktk`. Visual Studio also provides isolated
`FullStatic`, `GameKtk`, and `KotekStatic-ZirconDLL` configurations, plus
experimental full-DLL/mixed layouts. On VS2022 each supported layout also has a
`(v141_xp)` variant; outputs are isolated under `build/p/<id>`.

```bash
cmake --build build --config "Debug-FullStatic" --parallel 4
cmake --build build --config "Debug-GameKtk (v141_xp)" --parallel 4
```

Run from the repository root so data folders resolve correctly:

```bash
build/bin/Debug/kotek.exe --no_splash --kotek_frames=30
build/bin/Debug/kotek.exe --editor_imgui
build/bin/Debug/kotek.exe --render_nri_dx12
```

## Documentation map

| Document | Contents |
|---|---|
| [AGENTS.md](AGENTS.md) | Current engineering rules and task registry |
| [TASKS.md](TASKS.md) | Remaining work and implementation plans |
| [HISTORY.md](HISTORY.md) | Dated verified changes |
| [configuration.md](doc/git/en/configuration.md) | CMake options, runtime flags, output presets, config keys |
| [validation.md](doc/git/en/validation.md) | Exact test matrices and log paths |
| [render_passes.md](doc/git/en/render_passes.md) | Executor/pass split and hot-reload protocol |
| [plugins.md](doc/git/en/plugins.md) | Override registration and ABI rules |
| [filesystem.md](doc/git/en/filesystem.md) | VFM, packed data, streaming, embedded defaults |

## Status and verification

CI builds the default and full-static configurations on every push and the
full matrix nightly. Local verification on **2026-12-27**:

| Configuration | Result |
|---|---|
| VS2022 default Debug | 221 zircon + 305 framework tests, 30 frames, `live=0`, `errors=0` |
| VS2026 default Debug | Previous gate: 220 + 304; the K28 rerun awaits completion of the pending IDE update/reboot |
| WSL GCC / Clang | 221 + 303 tests on each, one expected NRI skip, 30 frames |
| Editor UI | 51/51 workflows, including component fields, CSG, undo/redo, Play/ESC |
| VS2022 `v141_xp` GLCORE33 | 118 + 81 tests, 51/51 UI, 30 frames, OPENGL32 imports |
| Modern Sokol D3D11 | 118 + 298 tests, 51/51 UI, `live=0`, `errors=0` |
| Offline VS2013/2017/2019 GLCORE33 | 255 / 265 / 265 tests in both runners; 51/51 UI on each |

Full-DLL and arbitrary mixed layouts remain experimental. Sokol AUTO selects
GLCORE33 for XP and D3D11 otherwise. XP tests ran on a modern Windows host;
actual Windows XP execution with a GL3.3-capable driver remains open. The
100,000-command randomized history stress test also passes.

## LOC metric

The badges show rounded tracked C/C++ LOC, measured on **2026-12-26**:
**171,154** lines for zircon and **215,566** for kotek. Counts include C, C++
and inline sources in each repository, excluding `external/`, `vcpkg/`,
`nuget/`, `ide/`, and ignored build trees. kotek is counted once in its own
repository, not again as zircon's submodule. Recount before publishing so the
badges stay current.

## About the author

zircon and the kotek framework beneath it are designed and implemented by a
single engineer ([wh1t3lord](https://github.com/wh1t3lord)) — architecture,
engine systems, editor, rendering infrastructure, build and CI pipelines, and
tests. The work is characterized by interface design intended to outlive its
implementations, embedded-grade memory discipline, and an insistence that
every claim in the documentation is verifiable in the repository.
