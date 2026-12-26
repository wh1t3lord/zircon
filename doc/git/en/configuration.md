# zircon — configuration reference

How to configure the engine: at build time through kotek's CMake options, at
runtime through `kotek.exe` arguments and the user configuration files. This
file is maintained alongside the code — a change that adds or alters an option,
an argument, or a config key updates this file in the same commit.

## CMake

zircon adds these options of its own; everything else is configured through
kotek's options — see
[kotek's configuration reference](https://github.com/wh1t3lord/kotek/blob/main/doc/git/en/configuration.md)
(`cmake -DKOTEK_HELP=ON` prints the same registry from the build).

| Option | Default | Meaning |
|---|---|---|
| `ZIRCON_GRAPHICS_DEVELOPMENT` | `OFF` | builds both backend pass libraries as hot-swappable DLLs under `passes/` (`zircon.render.passes.bgfx.dll` and `zircon.render.passes.nri.dll`) with static fallback twins linked into `game.ktk`; `game.ktk` re-exports its static closure so each DLL resolves engine symbols from the single loaded copy. `OFF` keeps passes statically linked. Runtime loading is selected per active backend by the `graphics_development` config key / `--graphics_development` override (default ON in these builds) |
| `ZIRCON_TESTS_HEAVY` | `OFF` | the heavy stress test tiers (rule §2.8a): heavy suites run only with `-DZIRCON_TESTS_HEAVY=ON`; the default lightweight tier of the same proofs is what boots and CI run |
| `ZIRCON_CSG_PRECISION` | `F32` | the CSG scalar precision (task Z25) — one scalar drives both the component storage and the evaluation integration: `F32` (the editor/PC path, float with the documented epsilon policy), `U32F` (16.16 fixed-point in a u32 lane — the deterministic bake path: identical input produces byte-identical output on every IEEE-754 platform), `F64` (robustness-debug; validates that the f32/u32f paths do not diverge). The evaluation core stays templated on the scalar and the unit proofs instantiate all three modes in every build |
| `ZIRCON_BGFX_D3D11_SHADERS` | `ON` on Windows, `OFF` elsewhere | builds the bgfx d3d11 shader route through Slang HLSL and the Windows SDK `fxc.exe`. Disable it on non-Windows hosts; Vulkan SPIR-V and NRI DXIL shader generation remain enabled |

Native debugging is the default and needs no extra flag:

```bash
cmake -S . -B build
```

It keeps the stock CRT assertion dialogs and debugger breakpoints. Agents and
CI use the separate CLI tree instead:

```bash
cmake -S . -B build_cli -DKOTEK_ASSERT_STDERR_ROUTING=ON
```

CLI mode routes CRT assertions/errors to stderr and fails fast without a modal
dialog or debugger-triggered break; ordinary console logging stays enabled.
Both modes share one ordinary CRT process-heap policy with per-module
allocation/leak block lists disabled, preventing cross-module frees from
poisoning independent static-CRT lists. Assertion dialogs and debugger breaks
remain controlled only by `KOTEK_ASSERT_STDERR_ROUTING`.
`validate_all_configs.bat` configures missing trees, builds the native, static,
dynamic, mixed, plugin, math and `v141_xp` legs, and boots every CLI-routed leg.
A configure/build failure or missing binary fails the gate; skips are not green.

To build every zircon module as an implicit DLL while keeping kotek static
(the editor modules included, task Z9):

```bash
cmake -S . -B build-shared -DKOTEK_ASSERT_STDERR_ROUTING=ON -DKOTEK_LINKAGE_FORCE_SHARED="zircon.core;zircon.ecs;zircon.editor;zircon.editor.commands;zircon.editor.session;zircon.editor.ui;zircon.game;zircon.game.session;zircon.render;zircon.world"
```

The render-pass libraries remain static implementation details of `game.ktk`.
Full `KOTEK_LINKAGE=SHARED` additionally requires breaking kotek's own module
cycles and is tracked by K18, not Z9.

kotek's `KOTEK_JSON_SHORT_KEYS=AUTO` keeps human-readable JSON keys in
Debug and emits stable 4-character base32 keys in the other configurations
(`KOTEK_JSON_KEY_SHORT_LENGTH=3` selects 3 characters). The key names below are
the LOGICAL names; serialized Release files use their encoded form, and reads
accept both the old full names and the new short form.

Two hard requirements are enforced by zircon itself
(`src/core/include/zircon_config_guard.h`, force-included into every zircon
target):

| Requirement | Why |
|---|---|
| `KOTEK_LIBRARY_TYPE=EMB` (the default) | the `ktk_*` aliases must resolve to static (etl-based) containers — zircon never reallocates behind its back |
| `KOTEK_STD_LIBRARY_STATIC_CONTAINERS=ON` (the default) | static containers must exist to resolve to |

For a strict shipping configuration where dynamic and hybrid containers do not
exist at all, additionally pass
`-DKOTEK_STD_LIBRARY_DYNAMIC_CONTAINERS=OFF -DKOTEK_STD_LIBRARY_HYBRID_CONTAINERS=OFF`.

When `KOTEK_DEVELOPMENT_TYPE=STATIC`, the layer root provides the three
`KOTEK_GAME_MODULE_*` / `KOTEK_USER_GAME_*` variables (see kotek's table).
The deployed game module is named exactly `game.ktk` on every platform, without
a Unix `lib` prefix, so the runtime loader uses the same name on Windows and Linux.

## Runtime arguments

zircon is the game module of `kotek.exe`, so every argument in
[kotek's runtime table](https://github.com/wh1t3lord/kotek/blob/main/doc/git/en/configuration.md#runtime-arguments-kotekexe)
applies. The arguments zircon itself consumes:

| Argument | Meaning |
|---|---|
| `--editor_imgui` | run the ImGui editor session (editor + game render graphs, tool windows, command history) |
| `--editor` | run the wxWidgets SDK path (only in `KOTEK_USE_SDK` builds) |
| `--graphics_development` | force the feature on for this run: the active backend creates passes through its DLL under `passes/` instead of its statically linked passlib — only in `ZIRCON_GRAPHICS_DEVELOPMENT=ON` builds; other builds warn and keep static passes |
| `--ui_test=<name\|all>` | run the UI-press test harness (task Z17) in the frame loop of an `--editor_imgui` boot, after the regular ktk_test suites: the named UI test or the whole catalog, one step per frame, input injected through the imgui wrapper's backend-callback seam (no OS event synthesis), assertions on engine contracts. The harness stops the application when the run finishes (per-test `[       OK ] Zircon_UI.<name>` / `[  FAILED ]` lines in the boot log); pair with `--kotek_frames=N` as a safety cap (a cut-short run fails loudly at module shutdown). bgfx-renderer editor boots only |

Zircon consumes the shared K23 flags through `ktkIFrameworkConfig`, without a
second argument parser. Ordered `--exec` commands run after built-in console
registration. `--fixed_step` drives the game manager's frame delta and elapsed
time; `--seed` initializes its owner-scoped xorshift32 generator. Pressing Play
resets both elapsed time and the seeded sequence, so pre-Play editor time cannot
perturb the simulation.

Useful combinations:

```
kotek.exe --no_splash --kotek_frames=30    # boot, run 30 frames, exit — the smoke test
kotek.exe --editor_imgui                    # the editor
kotek.exe --render_nri_dx12                 # boot on the NRI (DirectX 12) renderer
kotek.exe --no_splash --editor_imgui --ui_test=all --kotek_frames=50000  # all UI workflows
```

## Configuration files (all under `data_user/` — never the repo root)

| File | Contents |
|---|---|
| `data_user/game_config.json` | engine configuration (serialized by `zircon_config`) — keys below |
| `data_user/sdk/settings/imgui.ini` | editor UI layout (window positions, docking) |
| `data_user/sdk/scenes/` | saved scenes/levels, incl. their command-history journals |
| `data_user/shader_cache/` | compiled shader binaries |

`game_config.json` keys:

| Key | Type | Default | Meaning |
|---|---|---|---|
| `render_passes_editor` | string (comma list) | `present,grid,csg,gizmo_own,imgui` | the editor session's render pass set, in execution order; names come from the pass factory registry; the editor CSG pass (Z25 A2) draws the one-draw-call CSG pool; imgui must stay last (it draws the UI over everything) |
| `render_passes_game` | string (comma list) | `present,model_static` | the game session's render pass set, in execution order. The GPU-driven A/B (task Z24 B1): swap `model_static` for `model_static_gpu_driven` (the chunked GPU-driven baseline — compute frustum cull + one indirect draw) by editing this key, by a scene's `scene.json` `render_passes`, or live at the console with `render_passes_game_toggle_ab()` |
| `add_required_components_automatically` | bool | `true` | entity creation auto-attaches the required components |
| `sphere_bounding_box_quality` | int | `8` | tessellation quality of generated bounding spheres |
| `graphics_development` | bool | `true` in `ZIRCON_GRAPHICS_DEVELOPMENT=ON` builds, `false` otherwise | the active backend loads its hot-swappable pass DLL from `passes/` instead of using its static passlib; inert in builds without the option (warning and static fallback) |
| `sdk_camera_rotation_quaternion` | bool | `false` | editor camera rotation representation (task Z20): `true` accumulates mouse deltas into the camera component's quaternion (yaw about world Y, pitch about the local right axis, same ±89° window), `false` keeps the euler yaw/pitch driver; toggleable live in the Settings window |
| `sdk_camera_input_bootstrap` | bool | `true` | editor camera bootstrap entity (task Z20, opt-out per owner): when an editor session's world starts without a scene load, the engine auto-creates the one sdk_camera+sdk_input+transform entity the camera driver needs; `false` leaves the world untouched (for scenes that always bring their own camera); toggleable in the Settings window, applies to the next session start |
| `localization_editor_language` | string (language tag) | `en` | active language of the EDITOR localization instance (task Z22): names the `data_game/configs/locale/editor/<tag>.json` table; SINGLE-LANGUAGE residency (one table per instance — a missing key echoes the key itself with one deduped warning); runtime-switchable through `zircon_localization_manager::set_language` (persisted at the next save; a rejected switch keeps the previous working table and tag); tags are 1–16 chars of `[a-zA-Z0-9_-]` (the tag becomes a file name) |
| `localization_game_language` | string (language tag) | `en` | active language of the GAME localization instance (`data_game/configs/locale/game/<tag>.json`) — layer-3 in-game text, same single-residency contract; switches at load |
| `render_geometry_path` | string | `classic` | the classic/nanite geometry-path selection (task Z24 B3c): `classic` = the bgfx chunked GPU-driven path (the house default), `nanite` = the NRI cluster pipeline (GPU cluster cull + LOD cut + indirect draw). Applied at BOOT (the render device + pass sets install at module init — a runtime device switch is out of scope for v1); flippable at the console with `render_geometry_path` (persists, takes effect at the next boot). The CLI `--render_nri_dx12` wins over the key when both are present |

## Tools

Host tools build at engine BUILD time through nested standalone configures
(the `zircon_shaderpack` pattern) — a plain `cmake --build` produces them
under `<build>/zircon_tools_<name>/<config>/`.

### zircon_kpacker (the .kpack packer, filesystem plan B2b)

Packs a folder tree into a `.kpack` archive and maintains existing archives
offline. The format spec (v1) is kotek's `kotek_kpack_format.h`: entries
keyed by a 64-bit fnv1a **name hash** (names are not stored), 64 KB
independent compression blocks (`stored`/`zstd`/`zlib`), 4 KB-aligned data
spans in load order. The tool never reimplements the codec: it links
kotek's `kotek.core.filesystem.pack` module sources and drives the shared
`kpack_write_file` encoder; `verify` mounts the archive through the real
runtime reader (`ktkFileSystem_Pack`) — the engine's own code path.

```
zircon_kpacker pack --root <folder> --out <file.kpack>
    [--compression stored|zstd|zlib]  (default: zstd)
    [--order <load-order.json>] [--extensions .json,.txt,...]
    [--no-names-manifest]
zircon_kpacker add --pack <file.kpack> --file <disk path>
    --name <entry name> [--compression stored|zstd|zlib]
zircon_kpacker remove --pack <file.kpack> --name <entry name>
zircon_kpacker list --pack <file.kpack>
zircon_kpacker verify --pack <file.kpack>
```

- **pack** walks `<folder>` recursively (bounded by the reader's 4096-entry
  cap) and writes one `.kpack`. Entry order = physical load order on disk:
  with `--order` (a json **array** of root-relative paths, forward slashes —
  `["configs/sys_info.json", "textures/a.png"]`) the listed files come first
  in manifest order and unlisted files follow lexicographically (a warning
  names the count); without it, plain lexicographic after the fold rule
  (`\`→`/`, case-folded). `--extensions` keeps only the listed suffixes
  (case-insensitive). Source files are memory-mapped read-only — the tool
  never copies a whole file into its own buffers; the encoder consumes one
  64 KB block at a time.
- **names sidecar**: since the format stores only hashes, the tool embeds a
  reserved last entry `_kpack_names.json` (zstd) holding `{"names":[...]}`
  in entry order. `add`/`remove` REQUIRE it (a rewrite re-emits the kept
  entries by name through the shared encoder — a hash is not invertible);
  `list`/`verify` use it when present. Packs packed with
  `--no-names-manifest` are list/verify-only (list then shows
  hash+offset+sizes+codec per entry).
- **mutation model (offline)**: `add`/`remove` read the whole entry set and
  REWRITE the pack wholesale through the shared encoder (temp sibling +
  replace; no in-place surgery). Intended for small packs, tool-side; the
  runtime never mutates a shipped pack — editor saves land in the
  `data_user/` override dirs instead.
- **verify** (the CI integrity gate): full structural validation
  (magic/flags/tables/offsets/alignment/duplicate hashes), every block
  decompressed cleanly (v1 stores no checksums — clean decompression + size
  consistency is the gate; a `stored`-block byte flip is undetectable by
  design), the runtime reader mounts the pack, and every named entry is
  re-read through it byte-for-byte.
- Exit codes: `0` success, `1` operational failure (io/corrupt/conflict),
  `2` usage error.

Typical flow for shipping packed content: pack `data_game/` subtrees to
`data_game/packs/*.kpack` — at boot the filesystem mounts that folder
newest-first and prepends the pack backend to the priority list (packs
override native dirs; a miss falls through to native silently), so packed
and unpacked content coexist and `data_user/` overrides still win when the
user orders them first.

### zircon_bcn_bake (the BCn texture baker, renderer plan B4)

Bakes raw RGBA8 images into `.bcn` block-compressed textures OFFLINE (the
plan's texture pipeline: encode at bake time, pack as `.kpack` entries,
and the runtime uploads the BCn blocks **as-is** — the hardware decodes in
the sampler, zero CPU; the runtime never transcodes or decodes). The
encoders are vendored single-file open-source libraries compiled into the
tool only — never engine/runtime code (`rgbcx` for BC1/BC3/BC5, `bc7enc`
for BC7; the tests decode with `bc7decomp`/`bcdec` for the quality pins;
see `src/tools/zircon_bcn_encoder/README.md` for provenance + licenses).
The `.bcn` format (32-byte header + mip table + the block payload in
bgfx's exact `hasMips` memory layout) is specified in
`src/core/zircon_texture_bcn.h` — the single source of truth the bake
driver, this tool and the render-side uploader all share.

```
zircon_bcn_bake --in <file.zraw> --scene <scene> --name <tex>
    [--root data_game]
    [--class albedo|normal|ao|mask|hdr] [--format bc1|bc3|bc5|bc7|bc6h]
    [--quality fast|default|high] [--mips full|N]
zircon_bcn_bake --synthesize_boot_checker [--root data_game] [--quality q]
```

- **class -> default format** (the plan's mapping; `--format` overrides):
  `albedo=bc7`, `normal=bc5`, `ao=bc7`, `mask=bc1`, `hdr=bc6h` — **BC6H
  encode is DEFERRED this phase** (no license-clean single-file BC6H
  encoder exists; the plan's HDR use is skies — a later intake task).
- **input**: `.zraw` = the house intake container (16-byte header
  `'ZRAW01'` + width + height, then RGBA8) — no PNG/TGA dependency this
  phase; real-format intake is the recorded later task. Dimensions must
  be multiples of 4 within [4, 4096] (the v1 dimension rule).
- **output**: `<root>/textures/<scene>/<name>.bcn` — PACKING it into a
  `.kpack` is `zircon_kpacker`'s job (the tools compose; the dispatcher
  reads both shapes). The mip chain defaults to `full` (down to 1x1 —
  the bgfx upload path requires the full chain today), box-filtered 2x2
  per level with integer round-nearest (deterministic).
- **--synthesize_boot_checker** regenerates the shipped boot probe
  `data_game/textures/boot/boot_checker.bcn` (the B1 gpu-driven pass
  uploads it at create as the no-decode path's live proof; the loader
  resolves content-root-relative names through `kFolderIndex_DataGame`,
  the folder doctrine) from the recipe in `zircon_texture_bcn.h` — run
  it after any format/encoder change (the
  `Zircon_TextureBcn.BootFixtureMatchesEncoder` test pins the bytes).
- Exit codes: `0` success, `1` operational failure, `2` usage error.

The consumer-side guide to the whole filesystem (helpers, streaming, the
override chain, embedded defaults) is
[filesystem.md](filesystem.md).


## CMake Visual Studio output presets

A normal `cmake ..` keeps its existing static-framework plus `game.ktk` default.
CMake-generated Visual Studio 2022+ solutions additionally expose Debug and
Release forms of `FullStatic`, `GameKtk`, and `KotekStatic-ZirconDLL`.
`FullDLL` and `KotekDLL-ZirconStatic` are also emitted for K18 experiments, but
are not supported configurations yet.

CMake fixes each target's linkage at configure time, so these are not cosmetic
solution-configuration relabels. The `zircon_output_preset` driver configures
and builds exactly the selected layout in an isolated `p/<id>` subdirectory.
IDs are `fs`, `gk`, `kszd`, `fd`, and `kdzs`, followed by `d` or `r`, plus `x`
for XP; for example, Debug GameKtk XP uses `p/gkdx/bin/Debug`. Set
`ZIRCON_OUTPUT_PRESETS_ENABLE=OFF` to omit these configurations and
`ZIRCON_PRESET_PARALLEL=N` to bound each isolated build. The `kotek` debugger
command follows the selected isolated binary and keeps a repository-relative
working directory.

VS2022 also emits `(v141_xp)` forms when its outer configure is not already an
XP configure. They use `-T v141_xp`, C++17, static containers, Sokol and the OWN
backends. A direct `-T v141_xp -DKOTEK_WINDOWS_XP=ON` configure does not add a
redundant suffix. VS2026 currently emits no XP variants. Sokol's `AUTO` backend
selects GLCORE33 for XP and D3D11 otherwise; `KOTEK_SOKOL_BACKEND` can override
that choice on non-XP hosts. PE 5.02 metadata and a modern-host boot do not
prove execution on Windows XP; actual-OS validation with a GL3.3-capable driver
remains K19.

## Offline Visual Studio solutions

Every Windows `cmake ..` configure builds the host generator inside the active
build tree and refreshes all three solutions, creating `ide/vs/vs13`,
`ide/vs/vs17`, and `ide/vs/vs19` when they are absent. Generation failures fail
the configure instead of silently leaving stale projects. Set
`-DKOTEK_OFFLINE_SOLUTIONS_AUTO=OFF` to opt out; configure/build/generation logs
stay under `<build>/offline_solution_generator/logs`.

Use `generate_vs2013.bat`, `generate_vs2017.bat`, or `generate_vs2019.bat` in
`kotek/src/kotek.tools.solution_generator`. Each script produces ONE solution in
`ide/vs/vs13`, `ide/vs/vs17`, or `ide/vs/vs19` with these solution configurations
in Debug and Release forms: `FullStatic`, `GameKtk`, `FullDLL`,
`KotekStatic-ZirconDLL`, `KotekDLL-ZirconStatic`, and `Custom`. `FullStatic` is
the default; `GameKtk` keeps framework and zircon implementation modules static,
links zircon's static closure into `game.ktk`, and loads its four public entries
explicitly. `--shared-game` remains only as a deprecated CLI alias.

VS2017/2019 additionally provide `(v141_xp)` variants of every listed
Debug/Release preset; VS2013 does not. These variants use C++17/static
containers, `_WIN32_WINNT=0x0501`, coherent SDK 8.1 headers with SDK 7.1A OS
import libraries, and explicit 5.02 executable subsystems. The Debug
FullStatic/GameKtk variants for both toolsets compiled, booted and passed their
runtime tests on the modern Windows host. Sokol selects GLCORE33 for these XP
configurations and uses GLSL 330 shaders rather than D3D11/DXBC. This is not
proof of execution on an actual Windows XP system: real XP OS validation with a
GL3.3-capable driver remains K19. These offline runners do not enable
`KOTEK_USE_MEMORY_TRACKER`; their logs are not native `live=0` proof.

`FullDLL` and the two mixed presets are emitted and isolated for K18 validation,
but are not yet supported output configurations: dependency cycles and the
required export/invocation work remain open. `Custom` defaults to full static;
arbitrary per-project changes are the user's responsibility and are not CI-tested.
Build output is isolated in `build-vsXX/<solution-configuration>`. CMake accepts
Visual Studio 2022+ generators; older Visual Studio generators are rejected and
directed to these offline solutions. The `v141_xp` toolset under a modern
generator requires an installed toolset. VS2022 modern-CMake XP presets are
validated on the modern Windows host; actual Windows XP execution remains K19.

Every offline solution puts `kotek` first as the default startup project,
separates kotek/zircon solution filters, and uses a repository-root-relative
debugger working directory. Solutions and projects are committed;
configuration-specific `generated/` headers are ignored. The standalone kotek
repository has the same layout under `kotek/ide/vs` and produces `kotek.sln`.

See [kotek's configuration reference](../../../kotek/doc/git/en/configuration.md#offline-visual-studio-solution-generator)
for generator arguments, dependencies, supported CMake parsing, and validation
status.
