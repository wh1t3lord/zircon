cmake_minimum_required(VERSION 3.21)
project(zircon)

# compiler globals (CRT, C++ standard, /FS, NOMINMAX) must apply to the WHOLE
# tree — kotek applies them in its own subdirectory scope otherwise, and zircon
# targets silently fall back to MSVC defaults (/MD), causing LNK2038.
include("kotek/cmake/windows/compiler_globals.cmake")

set(KOTEK_ENGINE_ROOT_FOLDER_NAME "kotek")
option(ZIRCON_OUTPUT_PRESETS_ENABLE "expose isolated output-layout presets in Visual Studio solutions" ON)
set(ZIRCON_PRESET_PARALLEL "4" CACHE STRING "parallel build jobs inside each isolated Visual Studio output preset")

# Configure-time host tools build from src/ecs before the final preset writer.
# A direct XP configure must therefore have its SDK paths available up front.
include("cmake/zircon_windows_xp_targets.cmake")
if (KOTEK_WINDOWS_XP)
	zircon_apply_windows_xp_build_targets()
endif()

# TODO: when CMake will fix that we can restore but for now we can't use this due to breaking USE_FOLDERS feature...
# TODO2: Rename cmake default filter folder CMakePredefinedTargets as just plain 'targets' word
#set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT "${KOTEK_ENGINE_ROOT_FOLDER_NAME}")

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

get_property(is_enabled GLOBAL PROPERTY USE_FOLDERS)

if(is_enabled)
else()
endif()

if ("${CMAKE_BUILD_TYPE}" STREQUAL "")
	set(CMAKE_BUILD_TYPE Debug)
endif()

message("[${PROJECT_NAME}]: build type is '${CMAKE_BUILD_TYPE}'")

message("[${PROJECT_NAME}]: CMAKE_SYSTEM_VERSION='${CMAKE_SYSTEM_VERSION}'")

if ("${KOTEK_DEPS_FOLDER}" STREQUAL "")
else()
	message("[${PROJECT_NAME}]: your dependency folder is '${KOTEK_DEPS_FOLDER}'")
endif()

include_directories(${KOTEK_ENGINE_ROOT_FOLDER_NAME}/src)

# per-CONFIG, not configure-time CMAKE_BUILD_TYPE: on multi-config generators
# (VS) a configure-time "Debug" puts KOTEK_DEBUG into the Release config too,
# silently masking every Release-only defect (CI's true-Release legs caught
# two classes of them in 2026-08)
add_compile_definitions($<$<CONFIG:Debug>:KOTEK_DEBUG>)

# test tiers (rule §2.8a, owner directive 2026-09-02): heavy stress suites
# (e.g. the 100k-op command-history stress) are opt-in; default boots run the
# lightweight tier of the same proofs
option(ZIRCON_TESTS_HEAVY "enable heavy stress suites (default: lightweight tiers)" OFF)
if (ZIRCON_TESTS_HEAVY)
	add_compile_definitions(ZIRCON_USE_TESTS_HEAVY)
endif()

# CSG scalar precision (task Z25, the plan's precision configuration):
# the one define selects BOTH the component storage scalar and the
# evaluation instantiation the integration uses — F32 (default, the
# editor/PC path), U32F (16.16 fixed-point, the deterministic bake
# path), F64 (robustness debug). The evaluation core stays templated
# and the tests instantiate all three modes in every build.
set(ZIRCON_CSG_PRECISION "F32" CACHE STRING "CSG scalar precision: F32 (default) | U32F (fixed-point 16.16 deterministic) | F64 (robustness debug)")
set_property(CACHE ZIRCON_CSG_PRECISION PROPERTY STRINGS F32 U32F F64)
if (NOT ZIRCON_CSG_PRECISION MATCHES "^(F32|U32F|F64)$")
	message(FATAL_ERROR "unknown ZIRCON_CSG_PRECISION='${ZIRCON_CSG_PRECISION}' (expected F32|U32F|F64)")
endif()
add_compile_definitions(ZIRCON_DEF_CSG_PRECISION=ZIRCON_CSG_PRECISION_${ZIRCON_CSG_PRECISION})
message("[${PROJECT_NAME}]: ZIRCON_CSG_PRECISION=${ZIRCON_CSG_PRECISION}")

set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Single-config generators put host tools at the root; multi-config generators
# append the active configuration. Share the correct path with every codegen.
if (CMAKE_CONFIGURATION_TYPES)
	set(ZIRCON_GENERATOR_EXECUTABLE "${CMAKE_BINARY_DIR}/zircon_tools/$<CONFIG>/zircon_generator")
else()
	set(ZIRCON_GENERATOR_EXECUTABLE "${CMAKE_BINARY_DIR}/zircon_tools/zircon_generator")
endif()

message("[${PROJECT_NAME}]: output dir is '${CMAKE_BINARY_DIR}'")

# full-static configuration (KOTEK_DEVELOPMENT_TYPE=STATIC): kotek.game
# calls the game-module entry points directly and needs the declaring
# header — kotek's defines module hard-fails (FATAL_ERROR at
# kotek.core.defines.static.cpp/CMakeLists.txt:551) without these vars.
# zircon_game.h is self-contained (only the ktkMainManager fwd-decl), so it
# is safe to include from kotek.game's TU. Keep the paths relocatable:
# bare quoted header name + its directory as KOTEK_USER_GAME_PROJECT_NAME
# (kotek.game turns it into ../../../<name> from its own source dir, which
# lands on this repo's root).
if ("${KOTEK_DEVELOPMENT_TYPE}" STREQUAL "STATIC")
	set(KOTEK_GAME_MODULE_FUNCTIONS_FILE "\"zircon_game.h\"" CACHE INTERNAL "header declaring the user's game-module entry points (STATIC dev type)")
	set(KOTEK_USER_GAME_PROJECT_NAME "src/engine" CACHE INTERNAL "include dir of the user's game-module entry header, relative to the layer root")
	set(KOTEK_USER_GAME_MODULE_FOR_LINK_NAME "zircon" CACHE INTERNAL "CMake target of the user's game module for kotek.game to link (STATIC dev type)")
	message("[${PROJECT_NAME}]: full-static game module, functions file: ${KOTEK_GAME_MODULE_FUNCTIONS_FILE}")
endif()

add_subdirectory("${KOTEK_ENGINE_ROOT_FOLDER_NAME}")

# kotek's K6 help returns before its own dependency/module setup, which also
# leaves kotek_add_library undefined. Stop the superproject too instead of
# falling through to zircon's targets after the registry has printed.
if ("${KOTEK_HELP}" STREQUAL "ON")
	return()
endif()

# Backend-free pool implementations are called directly by the statically
# linked game and pass libraries in PLUGIN mode; there is no runtime service
# boundary to load explicitly. Keep the leaf in their single owning binary.
list(APPEND KOTEK_PLUGIN_STATIC_MODULES "zircon.render.geometry")

# the linkage-scenario define (KOTEK_USE_LINKAGE_STATIC/SHARED/PLUGIN) is
# applied by kotek/cmake/library.cmake in kotek's own directory scope only;
# zircon targets need it too (they use the KOTEK_INVOKE_MODULE_* macros and
# guard test code with it)
add_compile_definitions(KOTEK_USE_LINKAGE_${KOTEK_LINKAGE})

# Z12 embedded-config guard: force-include into every zircon.* target defined
# BELOW (directory scope — kotek's targets were already added above and are
# unaffected, so kotek itself stays configurable with any library type).
# Fails the build unless ktk_* aliases resolve to static containers.
if (WIN32)
	add_compile_options("/FI${CMAKE_CURRENT_SOURCE_DIR}/src/core/include/zircon_config_guard.h")
else()
	add_compile_options("-include" "${CMAKE_CURRENT_SOURCE_DIR}/src/core/include/zircon_config_guard.h")
endif()

# mirror of kotek's option (cache var is global): game.ktk's CRT routes its
# asserts to stderr too when automation runs without modal dialogs
if ("${KOTEK_ASSERT_STDERR_ROUTING}" STREQUAL "ON")
	add_compile_definitions(KOTEK_USE_ASSERT_STDERR_ROUTING)
endif()

# Mirror the native tracker switch into zircon targets. game.ktk registers its
# module runtime in main_game_dll.cpp; without this define its allocations and
# snapshot checks were silently excluded from the process-wide proof.
if ("${KOTEK_USE_MEMORY_TRACKER}" STREQUAL "ON" AND WIN32)
	add_compile_definitions(KOTEK_USE_MEMORY_TRACKER)
	# Match kotek's diagnostic symbols: optimized leak reports need PDB data.
	add_compile_options(/Zi)
	add_link_options(/DEBUG)
endif()

# graphics-development mode (task Z3 P3a): the bgfx render passes build as a
# hot-swappable DLL (passes/zircon.render.passes.bgfx.dll next to
# data_game/data_user, LoadLibrary'd by the renderer at init) with a static
# twin as the in-build fallback, and game.ktk re-exports its whole static
# closure so the DLL resolves every engine/bgfx/imgui symbol from the one
# loaded copy. OFF = the passes stay statically linked (zero behavior
# change). The runtime side is the graphics_development config key /
# --graphics_development CLI override.
option(ZIRCON_GRAPHICS_DEVELOPMENT
	"build the bgfx render passes as a hot-swappable DLL loaded from passes/ (task Z3 P3)"
	OFF)

if ("${ZIRCON_GRAPHICS_DEVELOPMENT}" STREQUAL "ON")
	add_compile_definitions(ZIRCON_USE_GRAPHICS_DEVELOPMENT)
endif()

message("[${PROJECT_NAME}]: ZIRCON_GRAPHICS_DEVELOPMENT=${ZIRCON_GRAPHICS_DEVELOPMENT}")

message("[${PROJECT_NAME}]: KOTEK_UNICODE=${KOTEK_UNICODE}")
message("[${PROJECT_NAME}]: KOTEK_TESTS_RUNTIME=${KOTEK_TESTS_RUNTIME}")
message("[${PROJECT_NAME}]: KOTEK_TESTS=${KOTEK_TESTS}")
message("[${PROJECT_NAME}]: KOTEK_CPU_PROFILER=${KOTEK_CPU_PROFILER}")
message("[${PROJECT_NAME}]: KOTEK_GPU_PROFILER=${KOTEK_GPU_PROFILER}")
message("[${PROJECT_NAME}]: math library is KOTEK_MATH_LIBRARY=${KOTEK_MATH_LIBRARY}")


add_subdirectory("src/core")
add_subdirectory("src/ecs")
add_subdirectory("src/game")
add_subdirectory("src/game/session")
add_subdirectory("src/editor")
add_subdirectory("src/editor/commands")
add_subdirectory("src/editor/ui")
add_subdirectory("src/editor/session")
add_subdirectory("src/engine")
add_subdirectory("src/render")
add_subdirectory("src/world")

# host tools built at BUILD time through nested standalone configures (the
# zircon_shaderpack pattern): the .kpack packer (filesystem plan B2b) — it
# compiles kotek's kotek.core.filesystem.pack module sources, so it sits
# below the kotek add_subdirectory (the generated headers must exist)
include("cmake/zircon_kpacker.cmake")
# the BCn texture baker (renderer plan B4) — same nested-standalone shape:
# it compiles the engine's texture format/bake sources from source +
# the vendored single-file BCn encoders (tool-side only, never runtime)
include("cmake/zircon_bcn_bake.cmake")

# PLUGIN mode: finalize erased-edge usage for the zircon layer too (kotek's
# own pass already ran at the end of kotek/CMakeLists.txt)
if (COMMAND kotek_finalize_plugin_links)
	kotek_finalize_plugin_links()
endif()

add_dependencies(${KOTEK_ENGINE_ROOT_FOLDER_NAME} zircon)

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT ${KOTEK_PROJECT_NAME_OVERRIDE_KOTEK})

# Z38: CMake-generated VS solutions expose isolated output-layout presets.
# Keep the PE subsystem consistent with the offline v141_xp projects too.
if (KOTEK_WINDOWS_XP AND MSVC)
	target_link_options(${KOTEK_PROJECT_NAME_OVERRIDE_KOTEK} PRIVATE
		/SUBSYSTEM:CONSOLE,5.02)
endif()
include("cmake/zircon_output_presets.cmake")
# The preset writer replaces Directory.Build.targets; restore the XP groups
# afterwards. Direct XP builds without presets already wrote them up front.
if (ZIRCON_OUTPUT_PRESETS_ENABLE)
	zircon_apply_windows_xp_build_targets()
endif()