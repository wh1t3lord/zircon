cmake_minimum_required(VERSION 3.21)

project(zircon.render VERSION 1 LANGUAGES CXX)


add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/MP>)

# Each backend owns a same-named directory: bgfx/, nri/ and sokol/.
# Executor/pass/shader implementation for one backend must never live in
# another backend's directory; only explicitly backend-free contracts are shared.

### BGFX

# the executor: renderer + render-graph slots + pass base classes. Concrete
# passes live in the zircon.render.passes.bgfx project below (task Z3 split)
# and reach the graphs through zircon_game_manager + the generated pass
# factory.
set(to_include_bgfx_implementation_files
	"bgfx/zircon_renderer.h"
	"bgfx/zircon_renderer.cpp"
	"bgfx/zircon_render_pass_library_manager.h"
	"bgfx/zircon_render_pass_library_manager.cpp"
	"bgfx/passes/no_streaming/zircon_render_gizmo_draw.h"
	"bgfx/passes/no_streaming/zircon_render_gizmo_draw.cpp"
	"bgfx/passes/no_streaming/zircon_render_csg_editor_sync.h"
	"bgfx/passes/no_streaming/zircon_render_csg_editor_sync.cpp"
)

# Sokol owns its renderer, shader wrappers/blobs and pass registry here.
# Never put backend-named implementation files into another backend's folder.
set(to_include_sokol_implementation_files
	"sokol/zircon_renderer_sokol.h"
	"sokol/zircon_renderer_sokol.cpp"
	"sokol/zircon_render_sokol_grid_shader.h"
	"sokol/zircon_render_sokol_model_shader.h"
	"sokol/zircon_render_sokol_gizmo_shader.h"
	"sokol/zircon_render_sokol_csg_shader.h"
	"sokol/zircon_render_sokol_phong_fragment.h"
	"sokol/zircon_render_sokol_grid_vs_blob.inc"
	"sokol/zircon_render_sokol_grid_fs_blob.inc"
	"sokol/zircon_render_sokol_model_vs_blob.inc"
	"sokol/zircon_render_sokol_model_fs_blob.inc"
	"sokol/zircon_render_sokol_gizmo_vs_blob.inc"
	"sokol/zircon_render_sokol_gizmo_fs_blob.inc"
	"sokol/zircon_render_sokol_csg_vs_blob.inc"
	"sokol/passes/no_streaming/zircon_render_pass_factory_sokol.h"
)

set(to_include_bgfx_editor_pass_interface
	"bgfx/zircon_render_graph_pass_editor.h"
	"bgfx/zircon_render_graph_pass_editor.cpp"
)

set(to_include_bgfx_game_pass_interface
	"bgfx/zircon_render_graph_pass.h"
	"bgfx/zircon_render_graph_pass.cpp"
)

### BGFX

### shaders
file(GLOB to_include_shaders_bgfx
	"../../data_game/shaders/bgfx/*.frag"
	"../../data_game/shaders/bgfx/*.vert"
)

### shaders

### os
set(to_include_shared_os
	"os/zircon_render_graph_pass_console.h"
	"os/zircon_render_graph_pass_console.cpp"
)
###

### backend-free clustered light collection/classification shared by both
### pass libraries (the bgfx and NRI rigs consume the SAME implementation)
set(to_include_shared_lighting_files
	"bgfx/passes/no_streaming/zircon_render_light_buffer.h"
	"bgfx/passes/no_streaming/zircon_render_light_buffer.cpp"
)
###

### NRI renderer and its static/shared pass-library owner (Z5)
set(to_include_nri
	"nri/zircon_renderer_nri.h"
	"nri/zircon_renderer_nri.cpp"
	"nri/zircon_nri_pass_library_manager.h"
	"nri/zircon_nri_pass_library_manager.cpp"
)
###

set(to_include_module_files
	"zircon_render.h"
	"main_render_dll.cpp"
)

set(to_include_bgfx
	${to_include_bgfx_implementation_files}
	${to_include_bgfx_game_pass_interface}
	${to_include_bgfx_editor_pass_interface}
	${to_include_shaders_bgfx}
)

# Backend-free geometry shared by the executor and every pass-library
# variant. One binary owns the range allocator and both pool implementations;
# no bgfx/Sokol/NRI type crosses this boundary.
set(to_include_shared_geometry_files
	"bgfx/passes/no_streaming/zircon_render_model_vertex.h"
	"bgfx/passes/no_streaming/zircon_render_pool_range_allocator.h"
	"bgfx/passes/no_streaming/zircon_render_chunk_pool.h"
	"bgfx/passes/no_streaming/zircon_render_chunk_pool.cpp"
	"bgfx/passes/no_streaming/zircon_render_csg_editor_pool.h"
	"bgfx/passes/no_streaming/zircon_render_csg_editor_pool.cpp"
	"main_render_geometry_dll.cpp"
)
kotek_add_library(zircon.render.geometry ${to_include_shared_geometry_files})
kotek_target_precompile_headers(zircon.render.geometry PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<kotek.pch/pch.h>>")
kotek_target_link_libraries(zircon.render.geometry PUBLIC zircon.core)
kotek_target_link_libraries(zircon.render.geometry PUBLIC zircon.ecs)
kotek_target_link_libraries(zircon.render.geometry PUBLIC kotek.core.filesystem.pack)
set_target_properties(zircon.render.geometry PROPERTIES FOLDER "engine/render")
if (UNIX)
	set_property(TARGET zircon.render.geometry PROPERTY POSITION_INDEPENDENT_CODE ON)
endif()
source_group("Shared/Geometry" FILES ${to_include_shared_geometry_files})

kotek_add_library(${PROJECT_NAME}
	${to_include_bgfx}
	${to_include_sokol_implementation_files}
	${to_include_module_files}
	${to_include_shared_os}
	${to_include_shared_lighting_files}
	${to_include_nri}
)

# TODO: add if when game.ktk builds as shared

set_target_properties(${PROJECT_NAME} PROPERTIES FOLDER "engine/render")

if (UNIX)
    set_property(TARGET ${PROJECT_NAME} PROPERTY POSITION_INDEPENDENT_CODE ON)
endif()


source_group("BGFX/Implementation" FILES ${to_include_bgfx_implementation_files})
source_group("BGFX/Passes/Game/Interfaces" FILES ${to_include_bgfx_game_pass_interface})
source_group("BGFX/Passes/Editor/Interfaces" FILES ${to_include_bgfx_editor_pass_interface})
source_group("BGFX/Shaders" FILES ${to_include_shaders_bgfx})
source_group("BGFX/Passes/OS" FILES ${to_include_shared_os})
source_group("Sokol" FILES ${to_include_sokol_implementation_files})
source_group("NRI" FILES ${to_include_nri})

source_group("Module" FILES ${to_include_module_files})

kotek_target_precompile_headers(${PROJECT_NAME} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<kotek.pch/pch.h>>")

kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.core)
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.ecs)
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.world)
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.editor)
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.game)
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC kotek.render)
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.render.geometry)
# render glue shared by all raster backends (pass bases, simplified graph) —
# static leaf, linked directly even in PLUGIN mode
kotek_target_link_libraries(${PROJECT_NAME} PUBLIC kotek.render.shared.bgfx)

if (ZIRCON_GRAPHICS_DEVELOPMENT)
	# the pass-library manager (task Z3 P3a) owns a kotek
	# dll::shared_library handle for the hot-swappable passes DLL; the
	# default configuration never references the dll-container module
	kotek_target_link_libraries(${PROJECT_NAME} PUBLIC kotek.core.containers.dll)
endif()

### passes (bgfx) — the concrete render passes. STATIC in the default
### config (zero behavior change vs. the pre-split monolith); under
### -DZIRCON_GRAPHICS_DEVELOPMENT=ON (task Z3 P3a) the same sources build
### as the hot-swappable passes/zircon.render.passes.bgfx.dll (loaded by
### the executor's zircon_render_pass_library_manager) PLUS a static
### fallback twin (zircon.render.passes.bgfx.static) linked into
### game.ktk. The generated enum/factory headers
### (zircon_render_*_passes_enum.h, zircon_render_pass_factory.h) are
### regenerated in-place by the PRE_BUILD step below and are intentionally
### NOT listed as sources: they do not exist at configure time on a fresh
### clone.
set(to_include_bgfx_game_passes_no_streaming_files
	"bgfx/passes/no_streaming/zircon_render_graph_pass_present.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_present.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_model_static.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_model_static.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_model_static_gpu_driven.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_model_static_gpu_driven.cpp"
	# task Z24 B4: the BCn texture upload path (the no-decode contract —
	# prepare reads + validates through the dispatcher, create uploads
	# the blocks AS-IS); bgfx-free parse reused from zircon.core
	"bgfx/passes/no_streaming/zircon_render_texture_bcn.h"
	"bgfx/passes/no_streaming/zircon_render_texture_bcn.cpp"
	# task Z24 B5a: the static heightfield terrain's chunk builder —
	# bgfx-free (the chunk pool's discipline): the RAW heightmap intake
	# through the dispatcher + the no-cracks grid-mesh chunk build into
	# the shared B1 pool (consumed by the gpu-driven pass's collect)
	"bgfx/passes/no_streaming/zircon_render_terrain_chunks.h"
	"bgfx/passes/no_streaming/zircon_render_terrain_chunks.cpp"
	# task Z24 B5b: the bgfx-side GPU rig (the backend-free light table
	# above lives in this executor target and is shared with NRI)
	"bgfx/passes/no_streaming/zircon_render_light_cluster_rig.h"
	"bgfx/passes/no_streaming/zircon_render_light_cluster_rig.cpp"
	"bgfx/passes/no_streaming/zircon_render_shadow_cascade.h"
	"bgfx/passes/no_streaming/zircon_render_shadow_cascade.cpp"
	"bgfx/passes/no_streaming/zircon_render_shadow_rig.h"
	"bgfx/passes/no_streaming/zircon_render_shadow_rig.cpp"
)

set(to_include_bgfx_editor_passes_no_streaming_files
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_imgui.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_imgui.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_present.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_present.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_model_static.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_model_static.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_grid.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_grid.cpp"
	# task Z25 A2: the editor CSG compound draw (the one-draw-call
	# dynamic pool + the pass) — the factory codegen picks the pass
	# class up from this directory; its backend-free pool lives in
	# zircon.render.geometry
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_csg.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_csg.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_gizmo_own.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_gizmo_own.cpp"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_gizmo_imguizmo.h"
	"bgfx/passes/no_streaming/zircon_render_graph_pass_editor_gizmo_imguizmo.cpp"
)

# The vendored ImGuizmo implementation is compiled by zircon.editor.ui, its
# only consumer; no concrete pass-library symbols leak back into the UI (Z9).

# embedded shader/font blobs consumed by the editor imgui pass
set(to_include_bgfx_passes_embedded_files
	"bgfx/passes/fs_imgui_image.bin.h"
	"bgfx/passes/fs_ocornut_imgui.bin.h"
	"bgfx/passes/vs_imgui_image.bin.h"
	"bgfx/passes/vs_ocornut_imgui.bin.h"
	"bgfx/passes/droidsans.ttf.h"
	"bgfx/passes/icons_font_awesome.ttf.h"
	"bgfx/passes/icons_kenney.ttf.h"
	"bgfx/passes/robotomono_regular.ttf.h"
	"bgfx/passes/roboto_regular.ttf.h"
)

# the pass-library C ABI (task Z3 P3a): the stable create/destroy/
# enumerate surface the executor's zircon_render_pass_library_manager
# talks to. Compiled into every variant of the passes target (static
# default, dev-mode static twin, dev-mode DLL) so the seam is
# mode-agnostic.
set(to_include_bgfx_passes_library_files
	"bgfx/passes/zircon_passlib.h"
	"bgfx/passes/zircon_passlib.cpp"
)

set(to_include_bgfx_passes_all_files
	${to_include_bgfx_game_passes_no_streaming_files}
	${to_include_bgfx_editor_passes_no_streaming_files}
	${to_include_bgfx_passes_embedded_files}
	${to_include_bgfx_passes_library_files}
)

if (NOT "${KOTEK_RENDER_BACKEND}" STREQUAL "SOKOL")
set(ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME zircon.render.passes.bgfx)

# the setup every passes variant shares (the graphics-development
# configuration builds the same sources twice: the hot-swappable DLL +
# a static in-build fallback twin)
function(zircon_configure_passes_target target_name)
	kotek_target_precompile_headers(${target_name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<kotek.pch/pch.h>>")
endfunction()

# the PRE_BUILD codegen of the pass enum/factory headers
# (zircon_render_*_passes_enum.h, zircon_render_pass_factory.h) —
# regenerated in-place, intentionally NOT listed as sources (they do not
# exist at configure time on a fresh clone)
function(zircon_add_passes_codegen target_name)
	add_custom_command(
		TARGET ${target_name}
		PRE_BUILD
		COMMAND ${CMAKE_COMMAND}
			-S ${CMAKE_SOURCE_DIR}/src/tools/cpp_generators/ecs_fields_generator
			-B ${CMAKE_BINARY_DIR}/zircon_tools
			-DKOTEK_DEPS_FOLDER=${KOTEK_DEPS_FOLDER}
			-DKOTEK_DEPS_FOLDER_ENABLE=${KOTEK_DEPS_FOLDER_ENABLE}
			-DKOTEK_ENGINE_ROOT_FOLDER_NAME=${KOTEK_ENGINE_ROOT_FOLDER_NAME}
			-DKOTEK_NUGET_PLATFORM_NAME=${KOTEK_NUGET_PLATFORM_NAME}
			-DKOTEK_NUGET_COMPILER_NAME=${KOTEK_NUGET_COMPILER_NAME}
			-DKOTEK_NUGET_ARCH_BIT_NUMBER=${KOTEK_NUGET_ARCH_BIT_NUMBER}
		COMMAND ${CMAKE_COMMAND}
			--build ${CMAKE_BINARY_DIR}/zircon_tools
			--config $<CONFIG>
		COMMAND "${ZIRCON_GENERATOR_EXECUTABLE}" --type 2 ${CMAKE_SOURCE_DIR}/src/render/bgfx/passes/no_streaming
	    COMMENT "generating render = no_streaming"
	)
endfunction()

if (ZIRCON_GRAPHICS_DEVELOPMENT)
	### graphics-development configuration (task Z3 P3a): the passes ###
	### build as a hot-swappable DLL next to the data dirs, plus a    ###
	### static twin inside game.ktk as the fallback (and for the      ###
	### engine test sources that exercise the generated factory)      ###

	# the static twin: identical to the default-configuration passes
	# library, only renamed. Linked into game.ktk; used when the
	# graphics_development feature is off or the DLL cannot be loaded.
	add_library(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static STATIC
		${to_include_bgfx_passes_all_files}
	)

	set_target_properties(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static
		PROPERTIES FOLDER "engine/render/passes")

	if (UNIX)
	    set_property(TARGET ${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static
			PROPERTY POSITION_INDEPENDENT_CODE ON)
	endif()

	zircon_add_passes_codegen(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static)
	zircon_configure_passes_target(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static)

	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC zircon.render)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC zircon.core)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC zircon.ecs)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC zircon.world)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC zircon.editor)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC zircon.game)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC kotek.render)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static PUBLIC kotek.render.shared.bgfx)

	# the hot-swappable DLL: output to <repo root>/passes/ (the boot
	# discipline runs kotek.exe from the repo root, so the loader finds
	# it at the fixed relative path in
	# ZIRCON_DEF_RENDER_PASS_LIBRARY_SHARED_FILE_PATH). It links ONLY
	# game.ktk's import library — every engine/bgfx/imgui symbol
	# resolves from the single copy inside game.ktk (statically linking
	# any of them would duplicate global state across the boundary:
	# bgfx's context, imgui's GImGui, etl's module-local terminators).
	# game.ktk loads the DLL via LoadLibrary at runtime and never links
	# it — there is no link cycle.
	add_library(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} SHARED
		${to_include_bgfx_passes_all_files}
	)

	set_target_properties(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PROPERTIES
		FOLDER "engine/render/passes"
		OUTPUT_NAME "zircon.render.passes.bgfx")

	# exact per-config output dirs (a multi-config generator would
	# append a $<CONFIG> subdir to the plain properties): the DLL and
	# its PDB land flat in passes/
	foreach (zircon_gfxdev_config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
		set_target_properties(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PROPERTIES
			RUNTIME_OUTPUT_DIRECTORY_${zircon_gfxdev_config} "${CMAKE_SOURCE_DIR}/passes"
			PDB_OUTPUT_DIRECTORY_${zircon_gfxdev_config} "${CMAKE_SOURCE_DIR}/passes")
	endforeach()

	zircon_configure_passes_target(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME})

	target_compile_definitions(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PRIVATE
		# dllexport on the 4 C-ABI entries (zircon_passlib.h)
		ZIRCON_PASSLIB_SHARED)

	# the imgui symbols (incl. the GImGui data symbol the vendored
	# ImGuizmo reads directly) live in game.ktk — data imports must be
	# declared. As a compile OPTION with embedded quotes: CMake's VS
	# generator splits a parenthesized target_compile_definitions value
	# into garbage ('IMGUI_API=__declspec;(;dllimport;)'), while
	# AdditionalOptions passes through verbatim and cl parses the quoted
	# /D value correctly
	target_compile_options(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PRIVATE
		"/DIMGUI_API=__declspec(dllimport)")

	# the dependency edges (task Z3 P3b mid-run hot-reload): the DLL
	# links game.ktk's import library BY PATH — deliberately NOT
	# through a `zircon` target edge. A target edge would pull game.ktk
	# into every `--target zircon.render.passes.bgfx` build, and
	# game.ktk statically contains the twin: a passes-only edit
	# recompiles the twin, re-archives its .lib and forces a game.ktk
	# relink, which fails LNK1168 while the graphics-development editor
	# has game.ktk loaded. With the by-path link the mid-run build
	# graph contains only the twin (its re-archive is harmless —
	# nothing pulls from it here) and the DLL itself; game.ktk stays
	# untouched. game.lib sits FIRST on the link line so every symbol
	# the DLL references resolves from game.ktk's export surface
	# (measured 2026-09-03: all imports come from the static closure,
	# none from zircon's own objects or the twin); the transitively
	# linked engine libs after it stay unpulled (pull semantics — a
	# statically-linked second copy would duplicate global state:
	# bgfx's context, imgui's GImGui, etl's module-local terminators).
	# The twin edge stays: it carries the usage requirements (the
	# shared closure's include dirs / compile definitions) and orders
	# the twin's PRE_BUILD pass-factory codegen before this target's
	# compiles — subsuming the old add_dependencies.
	target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PRIVATE
		"${CMAKE_BINARY_DIR}/lib/$<CONFIG>/game.lib"
		${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}.static)

	# fresh-tree ordering gate: nothing above orders this target after
	# `zircon` (game.lib's producer) in ALL_BUILD — that edge is
	# exactly the one that must not exist (see above). On the very
	# first full build the DLL can reach its link before game.ktk's
	# link produced the import library; the gate waits for it
	# (game.ktk IS part of ALL_BUILD, so it always appears). A bare
	# `--target` build on a tree game.ktk was never built in times out
	# with an actionable error instead of a cryptic LNK1104.
	add_custom_command(
		TARGET ${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}
		PRE_LINK
		COMMAND ${CMAKE_COMMAND}
			"-DZIRCON_WAIT_FILE=${CMAKE_BINARY_DIR}/lib/$<CONFIG>/game.lib"
			"-DZIRCON_WAIT_DESCRIPTION=game.ktk's import library (produced by target 'zircon')"
			-P "${CMAKE_SOURCE_DIR}/cmake/zircon_wait_for_file.cmake"
		VERBATIM
	)

	# unresolved-symbol hygiene: game.ktk re-exports its closure, so
	# anything still missing must fail loudly here (a silent pull from a
	# statically-linked copy would duplicate global state) — nothing but
	# zircon (game.ktk's import lib) is on the link line above
	target_link_options(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PRIVATE
		/IGNORE:4197)
else()
	### default configuration: one static passes library (zero behavior ###
	### change vs. the pre-split monolith)                              ###
	kotek_add_library(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME}
		${to_include_bgfx_passes_all_files}
	)

	set_target_properties(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PROPERTIES FOLDER "engine/render/passes")

	if (UNIX)
	    set_property(TARGET ${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PROPERTY POSITION_INDEPENDENT_CODE ON)
	endif()

	zircon_add_passes_codegen(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME})
	zircon_configure_passes_target(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME})

	# the pass sources include editor session/ecs/world headers and the
	# kotek render modules; all zircon modules are static today so this
	# propagates include paths only (the final link happens in game.ktk)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC zircon.render)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC zircon.core)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC zircon.ecs)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC zircon.world)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC zircon.editor)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC zircon.game)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC kotek.render)
	kotek_target_link_libraries(${ZIRCON_RENDER_PASSES_BGFX_TARGET_NAME} PUBLIC kotek.render.shared.bgfx)
endif()
endif()

source_group("BGFX/Passes/Game/No Streaming" FILES ${to_include_bgfx_game_passes_no_streaming_files})
source_group("BGFX/Passes/Editor/No Streaming" FILES ${to_include_bgfx_editor_passes_no_streaming_files})
source_group("BGFX/Passes/Embedded" FILES ${to_include_bgfx_passes_embedded_files})
source_group("BGFX/Passes/Library" FILES ${to_include_bgfx_passes_library_files})

### NRI passes: the same static/shared duality as bgfx. Passes use only
### kotek's opaque frame/geometry interfaces, never NRI backend types.
set(to_include_nri_passes_no_streaming_files
	"nri/passes/no_streaming/zircon_render_graph_pass_present_nri.h"
	"nri/passes/no_streaming/zircon_render_graph_pass_present_nri.cpp"
	"nri/passes/no_streaming/zircon_render_graph_pass_meshlet_cluster_nri.h"
	"nri/passes/no_streaming/zircon_render_graph_pass_meshlet_cluster_nri.cpp"
	"nri/passes/no_streaming/zircon_render_graph_pass_editor_present_nri.h"
	"nri/passes/no_streaming/zircon_render_graph_pass_editor_model_static_nri.h"
)
set(to_include_nri_passes_library_files
	"nri/passes/zircon_render_graph_pass_nri.h"
	"nri/passes/zircon_nri_passlib.h"
	"nri/passes/zircon_nri_passlib.cpp"
)
set(to_include_nri_passes_all_files
	${to_include_nri_passes_no_streaming_files}
	${to_include_nri_passes_library_files}
)

function(zircon_configure_nri_passes_target target_name)
	kotek_target_precompile_headers(${target_name} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<kotek.pch/pch.h>>")
	set_target_properties(${target_name} PROPERTIES FOLDER "engine/render/passes")
	if (UNIX)
		set_property(TARGET ${target_name} PROPERTY POSITION_INDEPENDENT_CODE ON)
	endif()
endfunction()

function(zircon_link_nri_passes_dependencies target_name)
	kotek_target_link_libraries(${target_name} PUBLIC zircon.render)
	kotek_target_link_libraries(${target_name} PUBLIC zircon.core)
	kotek_target_link_libraries(${target_name} PUBLIC zircon.ecs)
	kotek_target_link_libraries(${target_name} PUBLIC zircon.world)
	kotek_target_link_libraries(${target_name} PUBLIC zircon.game)
endfunction()

if (ZIRCON_GRAPHICS_DEVELOPMENT)
	add_library(zircon.render.passes.nri.static STATIC ${to_include_nri_passes_all_files})
	zircon_configure_nri_passes_target(zircon.render.passes.nri.static)
	zircon_link_nri_passes_dependencies(zircon.render.passes.nri.static)

	add_library(zircon.render.passes.nri SHARED ${to_include_nri_passes_all_files})
	zircon_configure_nri_passes_target(zircon.render.passes.nri)
	set_target_properties(zircon.render.passes.nri PROPERTIES OUTPUT_NAME "zircon.render.passes.nri")
	foreach (zircon_gfxdev_config DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
		set_target_properties(zircon.render.passes.nri PROPERTIES
			RUNTIME_OUTPUT_DIRECTORY_${zircon_gfxdev_config} "${CMAKE_SOURCE_DIR}/passes"
			PDB_OUTPUT_DIRECTORY_${zircon_gfxdev_config} "${CMAKE_SOURCE_DIR}/passes")
	endforeach()
	target_compile_definitions(zircon.render.passes.nri PRIVATE ZIRCON_NRI_PASSLIB_SHARED)
	target_link_libraries(zircon.render.passes.nri PRIVATE
		"${CMAKE_BINARY_DIR}/lib/$<CONFIG>/game.lib"
		zircon.render.passes.nri.static)
	add_custom_command(TARGET zircon.render.passes.nri PRE_LINK
		COMMAND ${CMAKE_COMMAND}
			"-DZIRCON_WAIT_FILE=${CMAKE_BINARY_DIR}/lib/$<CONFIG>/game.lib"
			"-DZIRCON_WAIT_DESCRIPTION=game.ktk's import library (produced by target 'zircon')"
			-P "${CMAKE_SOURCE_DIR}/cmake/zircon_wait_for_file.cmake"
		VERBATIM)
	target_link_options(zircon.render.passes.nri PRIVATE /IGNORE:4197)
else()
	kotek_add_library(zircon.render.passes.nri ${to_include_nri_passes_all_files})
	zircon_configure_nri_passes_target(zircon.render.passes.nri)
	zircon_link_nri_passes_dependencies(zircon.render.passes.nri)
endif()

source_group("NRI/Passes/No Streaming" FILES ${to_include_nri_passes_no_streaming_files})
source_group("NRI/Passes/Library" FILES ${to_include_nri_passes_library_files})

### Slang shaders (the only user shading language; serves bgfx-vulkan via
### SPIR-V + zircon_shaderpack, and NRI-dx12 via DXIL). Defines the
### zircon_shaders target and makes game.ktk (target `zircon`) depend on it.
include("${CMAKE_SOURCE_DIR}/cmake/zircon_slang_shaders.cmake")

# IDE visibility for the Slang sources (compilation is the zircon_shaders
# target's job, driven by the registry in cmake/zircon_slang_shaders.cmake)
file(GLOB to_include_shaders_slang
	"../../data_game/shaders/slang/*.slang"
)
source_group("Slang/Shaders" FILES ${to_include_shaders_slang})
target_sources(${PROJECT_NAME} PRIVATE ${to_include_shaders_slang})
