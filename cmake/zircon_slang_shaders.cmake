# zircon_slang_shaders.cmake — the Slang shader pipeline. Slang is zircon's
# ONLY user shading language (owner directive); one .slang source serves both
# render backends:
#
#   bgfx (vulkan renderer): slangc -target spirv, then zircon_shaderpack wraps
#       the blob into bgfx's .bin container (bin version 11) ->
#       data_user/shader_cache/bgfx/vulkan/<name>.<vs|fs>.bin
#   bgfx (d3d11 renderer — the default boot's active one): slangc -target hlsl
#       (sm_5_0) with -DZIRCON_SLANG_BGFX_FXC (fragment cbuffers land at b0 —
#       bgfx's d3d renderers bind the uniform cbuffer at slot 0 for BOTH
#       stages, unlike the vulkan b0-vs/b1-fs convention), the Windows SDK's
#       fxc compiles DXBC, zircon_shaderpack wraps it into the same v11
#       container with the same io/uniform metadata ->
#       data_user/shader_cache/bgfx/dx11/<name>.<vs|fs>.bin
#   NRI (dx12): slangc -target dxil (raw blob, no container) ->
#       data_user/shader_cache/nri/dx12/<name>.<vs|fs>.dxil
#
# Compute shaders (task Z24 B1) ride the same three routes through
# zircon_add_slang_compute_shader below: <name>.cs.slang with -entry
# cs_main (fxc profile cs_5_0, packer --type c), producing
# <name>.cs.bin / <name>.cs.dxil.
#
# Included from src/render/CMakeLists.txt. Steps:
#   1. fetch the pinned slang + dxc toolchains into ${CMAKE_BINARY_DIR}/_tools
#      (build tree, gitignored — never commit binaries; the pattern follows
#      kotek/cmake/windows/nri.cmake's pinned configure-time fetch)
#   2. build zircon_shaderpack (src/tools/zircon_shaderpack) at BUILD time via
#      a nested standalone configure — the same pattern zircon_generator uses
#      (see the PRE_BUILD step in src/render/CMakeLists.txt)
#   3. per shader/stage/backend custom commands (incremental: rebuilds only
#      when the .slang source, the shared module, or the packer change)
#   4. target zircon_shaders; game.ktk (target `zircon`, src/engine) depends
#      on it so `cmake --build` always produces fresh blobs before boot

# --- pinned toolchains (verified 2026-08-01: hashes match the release zips) -
set(ZIRCON_SLANG_VERSION "2026.14.1")
set(ZIRCON_SLANG_ZIP_URL
	"https://github.com/shader-slang/slang/releases/download/v${ZIRCON_SLANG_VERSION}/slang-${ZIRCON_SLANG_VERSION}-windows-x86_64.zip")
set(ZIRCON_SLANG_ZIP_SHA256
	"5ed0a59d650a0af0aca45d5db4e083b3d8fb5cea05748747dd95dfbe9c580658")
# dxc v1.9.2607 — slangc loads dxcompiler.dll/dxil.dll dynamically for
# -target dxil; they must sit next to slangc.exe
set(ZIRCON_DXC_ZIP_URL
	"https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.9.2607/dxc_2026_07_29.zip")
set(ZIRCON_DXC_ZIP_SHA256
	"a1dfb116ba3eeae6a1582291b53a8e7bf65ad760676bd3194685c8f7367cd241")

set(ZIRCON_SHADER_TOOLS_DIR "${CMAKE_BINARY_DIR}/_tools")
set(ZIRCON_SLANG_BIN_DIR "${ZIRCON_SHADER_TOOLS_DIR}/slang/bin")
set(ZIRCON_SLANGC "${ZIRCON_SLANG_BIN_DIR}/slangc.exe")

# WSL builds use the pinned Windows shader compiler. Only that process needs
# Win32 paths; CMake dependency/output bookkeeping and the native shader packer
# must retain their original UNIX paths.
function(zircon_slang_host_path output_var input_path)
	if (UNIX AND ZIRCON_SLANGC MATCHES "\\.exe$")
		find_program(ZIRCON_WSLPATH_EXECUTABLE NAMES wslpath)
		if (NOT ZIRCON_WSLPATH_EXECUTABLE)
			message(FATAL_ERROR
				"[zircon]: Windows slangc under UNIX requires wslpath for tool arguments")
		endif()
		execute_process(
			COMMAND "${ZIRCON_WSLPATH_EXECUTABLE}" -w "${input_path}"
			RESULT_VARIABLE wslpath_result
			OUTPUT_VARIABLE wslpath_output
			ERROR_VARIABLE wslpath_error
			OUTPUT_STRIP_TRAILING_WHITESPACE)
		if (NOT wslpath_result EQUAL 0 OR "${wslpath_output}" STREQUAL "")
			message(FATAL_ERROR
				"[zircon]: cannot convert shader tool path '${input_path}': ${wslpath_error}")
		endif()
		set(${output_var} "${wslpath_output}" PARENT_SCOPE)
	else()
		set(${output_var} "${input_path}" PARENT_SCOPE)
	endif()
endfunction()

if (NOT EXISTS "${ZIRCON_SLANGC}")
	message(STATUS "[zircon]: fetching slang ${ZIRCON_SLANG_VERSION} into ${ZIRCON_SHADER_TOOLS_DIR} (one-time)...")
	set(slang_zip "${ZIRCON_SHADER_TOOLS_DIR}/slang-${ZIRCON_SLANG_VERSION}.zip")
	file(DOWNLOAD "${ZIRCON_SLANG_ZIP_URL}" "${slang_zip}"
		EXPECTED_HASH "SHA256=${ZIRCON_SLANG_ZIP_SHA256}"
		SHOW_PROGRESS STATUS slang_dl_status)
	list(GET slang_dl_status 0 slang_dl_code)
	if (NOT slang_dl_code EQUAL 0)
		list(GET slang_dl_status 1 slang_dl_msg)
		message(FATAL_ERROR "[zircon]: slang download failed: ${slang_dl_msg}")
	endif()
	file(ARCHIVE_EXTRACT INPUT "${slang_zip}"
		DESTINATION "${ZIRCON_SHADER_TOOLS_DIR}/slang")
	file(REMOVE "${slang_zip}")
	if (NOT EXISTS "${ZIRCON_SLANGC}")
		message(FATAL_ERROR "[zircon]: slang archive extracted but slangc.exe is missing — upstream layout changed?")
	endif()
endif()

if (NOT EXISTS "${ZIRCON_SLANG_BIN_DIR}/dxcompiler.dll" OR
	NOT EXISTS "${ZIRCON_SLANG_BIN_DIR}/dxil.dll")
	message(STATUS "[zircon]: fetching dxc (dxil backend for slangc) into ${ZIRCON_SHADER_TOOLS_DIR} (one-time)...")
	set(dxc_zip "${ZIRCON_SHADER_TOOLS_DIR}/dxc.zip")
	file(DOWNLOAD "${ZIRCON_DXC_ZIP_URL}" "${dxc_zip}"
		EXPECTED_HASH "SHA256=${ZIRCON_DXC_ZIP_SHA256}"
		SHOW_PROGRESS STATUS dxc_dl_status)
	list(GET dxc_dl_status 0 dxc_dl_code)
	if (NOT dxc_dl_code EQUAL 0)
		list(GET dxc_dl_status 1 dxc_dl_msg)
		message(FATAL_ERROR "[zircon]: dxc download failed: ${dxc_dl_msg}")
	endif()
	file(ARCHIVE_EXTRACT INPUT "${dxc_zip}"
		DESTINATION "${ZIRCON_SHADER_TOOLS_DIR}/dxc-extract")
	file(COPY_FILE
		"${ZIRCON_SHADER_TOOLS_DIR}/dxc-extract/bin/x64/dxcompiler.dll"
		"${ZIRCON_SLANG_BIN_DIR}/dxcompiler.dll" ONLY_IF_DIFFERENT)
	file(COPY_FILE
		"${ZIRCON_SHADER_TOOLS_DIR}/dxc-extract/bin/x64/dxil.dll"
		"${ZIRCON_SLANG_BIN_DIR}/dxil.dll" ONLY_IF_DIFFERENT)
	file(REMOVE_RECURSE "${ZIRCON_SHADER_TOOLS_DIR}/dxc-extract")
	file(REMOVE "${dxc_zip}")
endif()

# --- fxc (Windows SDK) for the optional bgfx d3d11 route ---------------------
option(ZIRCON_BGFX_D3D11_SHADERS
	"Build bgfx d3d11 shaders through Slang HLSL and Windows SDK fxc" ${WIN32})
if (ZIRCON_BGFX_D3D11_SHADERS)
	# the SDK bin folders are versioned (10.0.26100.0, ...); the newest wins
	file(GLOB zircon_fxc_candidates
		"C:/Program Files (x86)/Windows Kits/10/bin/*/x64/fxc.exe")

	if (NOT zircon_fxc_candidates)
		message(FATAL_ERROR
			"[zircon]: fxc.exe not found — the bgfx d3d11 shader route needs the "
			"Windows 10/11 SDK (expected under C:/Program Files (x86)/Windows "
			"Kits/10/bin/<version>/x64/fxc.exe); install the SDK or configure "
			"-DZIRCON_BGFX_D3D11_SHADERS=OFF")
	endif()

	list(SORT zircon_fxc_candidates COMPARE NATURAL)
	list(POP_BACK zircon_fxc_candidates ZIRCON_FXC)
	message(STATUS "[zircon]: bgfx d3d11 shader route uses fxc: ${ZIRCON_FXC}")
endif()

# --- zircon_shaderpack, built at BUILD time (nested standalone configure) ---
set(ZIRCON_SHADERPACK_BUILD_DIR "${CMAKE_BINARY_DIR}/zircon_tools_shaderpack")
if (CMAKE_CONFIGURATION_TYPES)
	set(ZIRCON_SHADERPACK_EXE
		"${ZIRCON_SHADERPACK_BUILD_DIR}/$<CONFIG>/zircon_shaderpack${CMAKE_EXECUTABLE_SUFFIX}")
else()
	set(ZIRCON_SHADERPACK_EXE
		"${ZIRCON_SHADERPACK_BUILD_DIR}/zircon_shaderpack${CMAKE_EXECUTABLE_SUFFIX}")
endif()
# per-config stamp: a Debug-built stamp must not satisfy a Release build
set(ZIRCON_SHADERPACK_STAMP
	"${ZIRCON_SHADERPACK_BUILD_DIR}/zircon_shaderpack-$<CONFIG>.stamp")

add_custom_command(
	OUTPUT "${ZIRCON_SHADERPACK_STAMP}"
	COMMAND ${CMAKE_COMMAND}
		-S "${CMAKE_SOURCE_DIR}/src/tools/zircon_shaderpack"
		-B "${ZIRCON_SHADERPACK_BUILD_DIR}"
	COMMAND ${CMAKE_COMMAND}
		--build "${ZIRCON_SHADERPACK_BUILD_DIR}"
		--config $<CONFIG>
	COMMAND ${CMAKE_COMMAND} -E touch "${ZIRCON_SHADERPACK_STAMP}"
	DEPENDS
		"${CMAKE_SOURCE_DIR}/src/tools/zircon_shaderpack/zircon_shaderpack.cpp"
		"${CMAKE_SOURCE_DIR}/src/tools/zircon_shaderpack/CMakeLists.txt"
	COMMENT "building zircon_shaderpack (host tool)"
	VERBATIM
)

# --- per-shader registry ----------------------------------------------------
# The io-name sets and the uniform table cannot be recovered from the raw
# blobs (slangc emits no bgfx metadata), so every shader declares them here;
# they must mirror the .slang source (conventions: data_game/shaders/slang/
# zircon_core.slang). Uniform spec: name:type:regIndex:regCount[:num] with
# regIndex = cbuffer byte offset — see zircon_shaderpack --help.
#
# zircon_add_slang_shader(<name>
#     VS_IN <csv attributes, SPIR-V location order>
#     VS_OUT <csv varyings>
#     VS_UNIFORMS <spec>...
#     FS_IN <csv varyings>
#     FS_UNIFORMS <spec>...
#     FS_UNIFORMS_VULKAN <spec>...)  # storage entries — the vulkan FS pack
#                                    # only (the d3d11 reader binds SRVs
#                                    # from the DXBC registers; the compute
#                                    # function's CS_UNIFORMS_VULKAN is the
#                                    # precedent, task Z24 B5b)
set(ZIRCON_SLANG_SHADER_DIR "${CMAKE_SOURCE_DIR}/data_game/shaders/slang")
set(ZIRCON_SHADER_CACHE_DIR "${CMAKE_SOURCE_DIR}/data_user/shader_cache")
set(ZIRCON_SHADER_SPV_DIR "${CMAKE_BINARY_DIR}/generated/shaders")
file(MAKE_DIRECTORY
	"${ZIRCON_SHADER_CACHE_DIR}/bgfx/vulkan"
	"${ZIRCON_SHADER_CACHE_DIR}/nri/dx12"
	"${ZIRCON_SHADER_SPV_DIR}")
if (ZIRCON_BGFX_D3D11_SHADERS)
	file(MAKE_DIRECTORY "${ZIRCON_SHADER_CACHE_DIR}/bgfx/dx11")
endif()

set(ZIRCON_SHADER_OUTPUTS "")

function(zircon_add_slang_shader name)
	# FS_ONLY reuses an existing vertex stage (the visibility prepass shares
	# meshlet_cluster.vs) instead of generating a redundant shader family.
	cmake_parse_arguments(ZS "FS_ONLY" "VS_IN;VS_OUT;FS_IN" "VS_UNIFORMS;FS_UNIFORMS;FS_UNIFORMS_VULKAN" ${ARGN})
	set(ZS_STAGES vs fs)
	if (ZS_FS_ONLY)
		set(ZS_STAGES fs)
	endif()

	foreach(stage IN LISTS ZS_STAGES)
		string(TOUPPER "${stage}" STAGE)
		set(slang_file "${ZIRCON_SLANG_SHADER_DIR}/${name}.${stage}.slang")
		set(spv_file "${ZIRCON_SHADER_SPV_DIR}/${name}.${stage}.spv")
		set(bgfx_bin "${ZIRCON_SHADER_CACHE_DIR}/bgfx/vulkan/${name}.${stage}.bin")
		set(nri_dxil "${ZIRCON_SHADER_CACHE_DIR}/nri/dx12/${name}.${stage}.dxil")
		zircon_slang_host_path(slang_tool_file "${slang_file}")
		zircon_slang_host_path(spv_tool_file "${spv_file}")
		zircon_slang_host_path(nri_tool_file "${nri_dxil}")

		if ("${stage}" STREQUAL "vs")
			set(pack_type v)
			# empty name lists must not emit the flag at all: a quoted ""
			# list element is dropped on expansion, which would make the
			# packer swallow the NEXT flag as this one's value (the grid
			# vertex stage has no vertex inputs)
			set(pack_names "")
			if (NOT "${ZS_VS_IN}" STREQUAL "")
				list(APPEND pack_names --in-names "${ZS_VS_IN}")
			endif()
			if (NOT "${ZS_VS_OUT}" STREQUAL "")
				list(APPEND pack_names --out-names "${ZS_VS_OUT}")
			endif()
		else()
			set(pack_type f)
			set(pack_names "")
			if (NOT "${ZS_FS_IN}" STREQUAL "")
				list(APPEND pack_names --in-names "${ZS_FS_IN}")
			endif()
		endif()

		set(pack_uniforms "")
		foreach(spec IN LISTS ZS_${STAGE}_UNIFORMS)
			list(APPEND pack_uniforms --uniform "${spec}")
		endforeach()

		# the vulkan pack additionally carries the storage table (the
		# vulkan descriptor layout is built from it — renderer_vk.cpp's
		# UniformType::End branch); the d3d11 pack omits it exactly like
		# shaderc's hlsl route does
		set(pack_uniforms_vulkan ${pack_uniforms})
		foreach(spec IN LISTS ZS_${STAGE}_UNIFORMS_VULKAN)
			list(APPEND pack_uniforms_vulkan --uniform "${spec}")
		endforeach()

		add_custom_command(
			OUTPUT "${bgfx_bin}" "${nri_dxil}"
			# bgfx (vulkan): SPIR-V blob -> bgfx .bin container
			COMMAND "${ZIRCON_SLANGC}" "${slang_tool_file}"
				-entry ${stage}_main -target spirv -profile spirv_1_5
				-o "${spv_tool_file}"
			COMMAND "${ZIRCON_SHADERPACK_EXE}"
				--type ${pack_type} --input "${spv_file}" --output "${bgfx_bin}"
				${pack_names} ${pack_uniforms_vulkan}
			# NRI (dx12): raw DXIL blob, no container
			COMMAND "${ZIRCON_SLANGC}" "${slang_tool_file}"
				-entry ${stage}_main -target dxil -profile sm_6_0 -DZIRCON_NRI
				-o "${nri_tool_file}"
			DEPENDS
				"${slang_file}"
				"${ZIRCON_SLANG_SHADER_DIR}/zircon_core.slang"
				"${ZIRCON_SHADERPACK_STAMP}"
			COMMENT "slang: ${name}.${stage} -> bgfx/vulkan .bin + nri/dx12 .dxil"
			VERBATIM
		)

		if (ZIRCON_BGFX_D3D11_SHADERS)
			# --- bgfx d3d11: Slang -> HLSL (sm_5_0) -> FXC DXBC -> the same
			# v11 .bin container + metadata as the vulkan pack above (bgfx's
			# d3d11 reader parses the identical layout); the runtime loader
			# resolves shader_cache/bgfx/<renderer>/<name>.<stage>.bin
			set(hlsl_file "${ZIRCON_SHADER_SPV_DIR}/${name}.${stage}.hlsl")
			set(dxbc_file "${ZIRCON_SHADER_SPV_DIR}/${name}.${stage}.dxbc")
			set(bgfx_bin_d3d11
				"${ZIRCON_SHADER_CACHE_DIR}/bgfx/dx11/${name}.${stage}.bin")
			zircon_slang_host_path(hlsl_tool_file "${hlsl_file}")
			zircon_slang_host_path(dxbc_tool_file "${dxbc_file}")

			if ("${stage}" STREQUAL "vs")
				set(fxc_profile vs_5_0)
			else()
				set(fxc_profile ps_5_0)
			endif()

			add_custom_command(
				OUTPUT "${bgfx_bin_d3d11}"
				COMMAND "${ZIRCON_SLANGC}" "${slang_tool_file}"
					-entry ${stage}_main -target hlsl -profile sm_5_0
					-DZIRCON_SLANG_BGFX_FXC
					-o "${hlsl_tool_file}"
				COMMAND "${ZIRCON_FXC}" /nologo /T ${fxc_profile}
					/E ${stage}_main /Fo "${dxbc_tool_file}" "${hlsl_tool_file}"
				COMMAND "${ZIRCON_SHADERPACK_EXE}"
					--type ${pack_type} --input "${dxbc_file}"
					--output "${bgfx_bin_d3d11}"
					${pack_names} ${pack_uniforms}
				DEPENDS
					"${slang_file}"
					"${ZIRCON_SLANG_SHADER_DIR}/zircon_core.slang"
					"${ZIRCON_SHADERPACK_STAMP}"
				COMMENT "slang: ${name}.${stage} -> bgfx/dx11 .bin (fxc)"
				VERBATIM
			)
			list(APPEND ZIRCON_SHADER_OUTPUTS "${bgfx_bin_d3d11}")
		endif()

		list(APPEND ZIRCON_SHADER_OUTPUTS "${bgfx_bin}" "${nri_dxil}")
	endforeach()

	set(ZIRCON_SHADER_OUTPUTS "${ZIRCON_SHADER_OUTPUTS}" PARENT_SCOPE)
endfunction()

# registry: one call per shader (metadata mirrors the .slang sources)
# model_static: forward-Phong lit static geometry (task Z3 P2g) — the FS
# LightParams cbuffer holds the four pass-written light uniforms + the B5b
# cluster meta vec4 + the B5c shadow extension (the four cascade VPs, the
# split thresholds, the shadow meta, the predefined u_view); the FS reads
# the frame's light table + tile lists through 6 SRVs (task Z24 B5b —
# vulkan storage table entries at bindings 2..7 = stages 0..5) and the CSM
# depth array through the stage-6 sampler (task Z24 B5c — vulkan binding
# 8, texDimension 3 = 2D array; the d3d11 pack omits the sampler entry:
# the d3d11 reader skips sampler uniforms and binds SRV/sampler by stage
# from the DXBC registers)
zircon_add_slang_shader(model_static
	VS_IN "a_position,a_normal,a_color0"
	VS_OUT "v_worldPos,v_normal,v_color0"
	VS_UNIFORMS
		"u_model:mat4:0:4"
		"u_viewProj:mat4:64:4"
	FS_IN "v_worldPos,v_normal,v_color0"
	FS_UNIFORMS
		"u_lightDir:vec4:0:1"
		"u_lightColor:vec4:16:1"
		"u_ambient:vec4:32:1"
		"u_cameraPos:vec4:48:1"
		"u_lightClusterInfo:vec4:64:1"
		"u_shadowCascadeViewProj:mat4:80:16:4"
		"u_shadowSplitFar:vec4:336:1"
		"u_shadowMeta:vec4:352:1"
		"u_view:mat4:368:4"
	FS_UNIFORMS_VULKAN
		"u_lightPositions:storagebuffer_ro:2:0"
		"u_lightDirections:storagebuffer_ro:3:0"
		"u_lightColors:storagebuffer_ro:4:0"
		"u_lightParams:storagebuffer_ro:5:0"
		"u_lightTileCounts:storagebuffer_ro:6:0"
		"u_lightTileIndices:storagebuffer_ro:7:0"
		"u_shadowMap:sampler:8:0:0:0:3:0"
)
# model_static_gpu_driven (task Z24 B1): the GPU-driven chunked path's
# draw pair. The VS carries no model matrix (chunk transforms are baked
# into the shared pool at registration) — only u_viewProj; the FS is the
# model_static forward-Phong contract verbatim (shared lighting code,
# same LightParams layout/binding discipline) + the same B5b clustered
# extension
zircon_add_slang_shader(model_static_gpu_driven
	VS_IN "a_position,a_normal,a_color0"
	VS_OUT "v_worldPos,v_normal,v_color0"
	VS_UNIFORMS
		"u_viewProj:mat4:0:4"
	FS_IN "v_worldPos,v_normal,v_color0"
	FS_UNIFORMS
		"u_lightDir:vec4:0:1"
		"u_lightColor:vec4:16:1"
		"u_ambient:vec4:32:1"
		"u_cameraPos:vec4:48:1"
		"u_lightClusterInfo:vec4:64:1"
		"u_shadowCascadeViewProj:mat4:80:16:4"
		"u_shadowSplitFar:vec4:336:1"
		"u_shadowMeta:vec4:352:1"
		"u_view:mat4:368:4"
	FS_UNIFORMS_VULKAN
		"u_lightPositions:storagebuffer_ro:2:0"
		"u_lightDirections:storagebuffer_ro:3:0"
		"u_lightColors:storagebuffer_ro:4:0"
		"u_lightParams:storagebuffer_ro:5:0"
		"u_lightTileCounts:storagebuffer_ro:6:0"
		"u_lightTileIndices:storagebuffer_ro:7:0"
		"u_shadowMap:sampler:8:0:0:0:3:0"
)

# shadow depth pair (task Z24 B5c): the CSM cascade depth-only draw of the
# GPU-driven path — position-only VS through the cascade's VP (the
# predefined u_viewProj, filled from the cascade view's transform) + the
# void FS (the cascade frame buffers carry no color attachment). No FS
# uniforms at all
zircon_add_slang_shader(shadow_depth
	VS_IN "a_position"
	VS_OUT ""
	VS_UNIFORMS
		"u_viewProj:mat4:0:4"
	FS_IN ""
)

# editor infinite grid (task Z3 P2d): vertex-id fullscreen triangle (no
# vertex inputs), analytic XZ grid in the fragment stage; the perspective
# inverse is pass-owned (bgfx's predefined cache is stale on camera changes),
# while orthographic views use direct basis-ray uniforms
zircon_add_slang_shader(grid
	VS_IN ""
	VS_OUT "v_ndc"
	FS_IN "v_ndc"
	FS_UNIFORMS
		"u_editorInvViewProj:mat4:0:4"
		"u_cameraPos:vec4:64:1"
		"u_editorGridRight:vec4:80:1"
		"u_editorGridUp:vec4:96:1"
		"u_editorGridForward:vec4:112:1"
		"u_editorGridProjection:vec4:128:1"
)

# editor own-gizmo overlay (task Z3 P2e): position-only handle meshes,
# u_modelViewProj is a bgfx predefined uniform (auto-filled from
# setTransform * the view transform), u_color is the pass's per-draw
# solid color
zircon_add_slang_shader(gizmo
	VS_IN "a_position"
	VS_OUT ""
	VS_UNIFORMS
		"u_modelViewProj:mat4:0:4"
	FS_IN ""
	FS_UNIFORMS
		"u_color:vec4:0:1"
)

# editor CSG compound draw (task Z25 A2): the shared dynamic pool
# streamed with world-space positions/normals (rebuild-merge bake) —
# the model_static_gpu_driven draw contract verbatim (same IO structs,
# same ModelParams u_viewProj predefined cbuffer, the shared
# zircon_evaluate_phong fragment)
zircon_add_slang_shader(editor_csg
	VS_IN "a_position,a_normal,a_color0"
	VS_OUT "v_worldPos,v_normal,v_color0"
	VS_UNIFORMS
		"u_viewProj:mat4:0:4"
	FS_IN "v_worldPos,v_normal,v_color0"
	FS_UNIFORMS
		"u_lightDir:vec4:0:1"
		"u_lightColor:vec4:16:1"
		"u_ambient:vec4:32:1"
		"u_cameraPos:vec4:48:1"
)

# NRI meshlet visibility-buffered forward+ path (task Z29): ONE vertex stage
# feeds the R32Uint visibility FS and the forward FS. The interleaved soup's
# third attribute is a nonzero cluster id, flat across each triangle. The
# forward FS reads the visibility texture at t0 and shades only its winner.
zircon_add_slang_shader(meshlet_cluster
	VS_IN "a_position,a_normal,a_texcoord0"
	VS_OUT "v_normal,v_cluster_id,v_worldPos"
	VS_UNIFORMS
		"u_viewProj:mat4:0:4"
		"u_lightClusterInfo:vec4:64:1"
	FS_IN "v_normal,v_cluster_id,v_worldPos"
)
zircon_add_slang_shader(meshlet_cluster_visibility FS_ONLY
	FS_IN "v_normal,v_cluster_id,v_worldPos"
)

# compute shaders (task Z24 B1, the GPU-driven path): a new stage for the
# pipeline — same three routes as vs/fs with -entry cs_main (fxc profile
# cs_5_0, packer --type c). CS_UNIFORMS carries the cbuffer members (both
# containers); CS_UNIFORMS_VULKAN carries the storage buffer/image entries
# that ONLY the vulkan container needs — the d3d11 reader skips End-typed
# entries and binds UAVs/SRVs from the DXBC registers (renderer_d3d11.cpp
# ShaderD3D11::create + the CSSetUnorderedAccessViews stage-array), so the
# d3d11 pack omits them exactly like shaderc's hlsl route does
#
# zircon_add_slang_compute_shader(<name>
#     CS_UNIFORMS <spec>...         # cbuffer members — both containers
#     CS_UNIFORMS_VULKAN <spec>...) # storage entries — the vulkan pack only
function(zircon_add_slang_compute_shader name)
	cmake_parse_arguments(ZS "" "" "CS_UNIFORMS;CS_UNIFORMS_VULKAN" ${ARGN})

	set(slang_file "${ZIRCON_SLANG_SHADER_DIR}/${name}.cs.slang")
	set(spv_file "${ZIRCON_SHADER_SPV_DIR}/${name}.cs.spv")
	set(bgfx_bin "${ZIRCON_SHADER_CACHE_DIR}/bgfx/vulkan/${name}.cs.bin")
	set(nri_dxil "${ZIRCON_SHADER_CACHE_DIR}/nri/dx12/${name}.cs.dxil")
	zircon_slang_host_path(slang_tool_file "${slang_file}")
	zircon_slang_host_path(spv_tool_file "${spv_file}")
	zircon_slang_host_path(nri_tool_file "${nri_dxil}")

	set(pack_uniforms "")
	foreach(spec IN LISTS ZS_CS_UNIFORMS ZS_CS_UNIFORMS_VULKAN)
		list(APPEND pack_uniforms --uniform "${spec}")
	endforeach()

	set(pack_uniforms_d3d11 "")
	foreach(spec IN LISTS ZS_CS_UNIFORMS)
		list(APPEND pack_uniforms_d3d11 --uniform "${spec}")
	endforeach()

	add_custom_command(
		OUTPUT "${bgfx_bin}" "${nri_dxil}"
		# bgfx (vulkan): SPIR-V blob -> bgfx .bin container (with the
		# storage table the vulkan descriptor layout is built from)
		COMMAND "${ZIRCON_SLANGC}" "${slang_tool_file}"
			-entry cs_main -target spirv -profile spirv_1_5
			-o "${spv_tool_file}"
		COMMAND "${ZIRCON_SHADERPACK_EXE}"
			--type c --input "${spv_file}" --output "${bgfx_bin}"
			${pack_uniforms}
		# NRI (dx12): raw DXIL blob, no container
		COMMAND "${ZIRCON_SLANGC}" "${slang_tool_file}"
			-entry cs_main -target dxil -profile sm_6_0 -DZIRCON_NRI
			-o "${nri_tool_file}"
		DEPENDS
			"${slang_file}"
			"${ZIRCON_SLANG_SHADER_DIR}/zircon_core.slang"
			"${ZIRCON_SHADERPACK_STAMP}"
		COMMENT "slang: ${name}.cs -> bgfx/vulkan .bin + nri/dx12 .dxil"
		VERBATIM
	)

	if (ZIRCON_BGFX_D3D11_SHADERS)
		# bgfx d3d11: Slang -> HLSL (sm_5_0) -> FXC DXBC -> the same v11 .bin
		# container; ZIRCON_SLANG_BGFX_FXC selects the typed-buffer forms
		# (bgfx's d3d11 renderer creates TYPED UAV/SRV views, not structured —
		# renderer_d3d11.cpp BufferD3D11::create) and the b0 cbuffer slot
		set(hlsl_file "${ZIRCON_SHADER_SPV_DIR}/${name}.cs.hlsl")
		set(dxbc_file "${ZIRCON_SHADER_SPV_DIR}/${name}.cs.dxbc")
		set(bgfx_bin_d3d11 "${ZIRCON_SHADER_CACHE_DIR}/bgfx/dx11/${name}.cs.bin")
		zircon_slang_host_path(hlsl_tool_file "${hlsl_file}")
		zircon_slang_host_path(dxbc_tool_file "${dxbc_file}")

		add_custom_command(
			OUTPUT "${bgfx_bin_d3d11}"
			COMMAND "${ZIRCON_SLANGC}" "${slang_tool_file}"
				-entry cs_main -target hlsl -profile sm_5_0
				-DZIRCON_SLANG_BGFX_FXC
				-o "${hlsl_tool_file}"
			COMMAND "${ZIRCON_FXC}" /nologo /T cs_5_0
				/E cs_main /Fo "${dxbc_tool_file}" "${hlsl_tool_file}"
			COMMAND "${ZIRCON_SHADERPACK_EXE}"
				--type c --input "${dxbc_file}" --output "${bgfx_bin_d3d11}"
				${pack_uniforms_d3d11}
			DEPENDS
				"${slang_file}"
				"${ZIRCON_SLANG_SHADER_DIR}/zircon_core.slang"
				"${ZIRCON_SHADERPACK_STAMP}"
			COMMENT "slang: ${name}.cs -> bgfx/dx11 .bin (fxc)"
			VERBATIM
		)
		list(APPEND ZIRCON_SHADER_OUTPUTS "${bgfx_bin_d3d11}")
	endif()

	list(APPEND ZIRCON_SHADER_OUTPUTS "${bgfx_bin}" "${nri_dxil}")
	set(ZIRCON_SHADER_OUTPUTS "${ZIRCON_SHADER_OUTPUTS}" PARENT_SCOPE)
endfunction()

# model_static_gpu_driven (task Z24 B1): the compute frustum cull of the
# GPU-driven chunked path. The CullParams cbuffer holds the six frustum
# planes (vec4 x6 = 96 bytes) + the meta vec4 (x = chunk count, y = the
# kernel mode: 0 clear / 1 cull / 2 stats-copy); the vulkan storage table
# binds the chunk bounds AoSoA array (binding 2 = stage 0, read-only;
# 2 x float4 per chunk), the narrow draw-ranges records (binding 3 =
# stage 1, read-only; 1 x uint4 per chunk), the indirect command buffer
# (binding 4 = stage 2, read-write), the visible-count counter (binding
# 5 = stage 3, read-write) and the 1x1 R32U stats image (binding 6 =
# stage 4; tex component Uint=2, dimension 2D=2, format R32U=48 —
# bgfx/src/shader.cpp's id tables)
zircon_add_slang_compute_shader(model_static_gpu_driven_cull
	CS_UNIFORMS
		"u_cullPlanes:vec4:0:6:6"
		"u_cullMeta:vec4:96:1"
	CS_UNIFORMS_VULKAN
		"u_chunkBounds:storagebuffer_ro:2:0"
		"u_chunkRanges:storagebuffer_ro:3:0"
		"u_indirectCommands:storagebuffer:4:0"
		"u_visibleCount:storagebuffer:5:0"
		"u_statsImage:storageimage:6:0:0:2:2:48"
)

# meshlet cluster cull (task Z24 B3c): the nanite path's GPU cluster cull +
# the LOD cut through the kotek geometry seam's compute extension. The
# CullParams push-constant block carries the six frustum planes
# (vec4 x6 = 96 bytes) + the camera vec4 (offset 96) + the meta vec4
# (offset 112: x = cluster count, y = kernel mode, z = the projection
# scale, w = the error threshold); the storage table binds the cluster
# table (binding 1, read-write byte-address) + the compacted indirect
# commands (binding 2) + the visible counter (binding 3). The NRI route
# consumes the raw DXIL; the bgfx containers build for pipeline
# uniformity only (nothing bgfx binds this kernel)
zircon_add_slang_compute_shader(meshlet_cluster_cull
	CS_UNIFORMS
		"u_cullPlanes:vec4:0:6:6"
		"u_cullCamera:vec4:96:1"
		"u_cullMeta:vec4:112:1"
	CS_UNIFORMS_VULKAN
		"u_clusterTable:storagebuffer_ro:1:0"
		"u_indirectCommands:storagebuffer:2:0"
		"u_visibleCount:storagebuffer:3:0"
)

# light cluster binning (task Z24 B5b): the clustered forward+ light-to-
# tile assignment of the game passes. The LightBinParams cbuffer carries
# the six frustum planes (vec4 x6 = 96 bytes) + the view-projection (the 4
# float4 groups at offset 96) + the screen meta vec4 (offset 160: x/y =
# the backbuffer size in px, z/w = tiles_x/tiles_y bits) + the bin meta
# vec4 (offset 176: x = light count, y = kernel mode, z = tile pixels, w =
# per-tile cap); the vulkan storage table binds the three light streams
# (bindings 2-4, read-only), the tile counts + compacted index lists +
# the bin counters (bindings 5-7, read-write) and the 2x1 R32U stats image
# (binding 8; tex component Uint=2, dimension 2D=2, format R32U=48)
zircon_add_slang_compute_shader(light_cluster_bin
	CS_UNIFORMS
		"u_cullPlanes:vec4:0:6:6"
		"u_lightViewProj:vec4:96:4:4"
		"u_screenMeta:vec4:160:1"
		"u_binMeta:vec4:176:1"
	CS_UNIFORMS_VULKAN
		"u_lightPositions:storagebuffer_ro:2:0"
		"u_lightDirections:storagebuffer_ro:3:0"
		"u_lightParams:storagebuffer_ro:4:0"
		"u_lightTileCounts:storagebuffer:5:0"
		"u_lightTileIndices:storagebuffer:6:0"
		"u_binCounters:storagebuffer:7:0"
		"u_statsImage:storageimage:8:0:0:2:2:48"
)

add_custom_target(zircon_shaders DEPENDS ${ZIRCON_SHADER_OUTPUTS})
set_target_properties(zircon_shaders PROPERTIES FOLDER "engine/render/shaders")

# game.ktk (target `zircon`, src/engine) boots from these blobs — building the
# engine builds the shaders first
add_dependencies(zircon zircon_shaders)
