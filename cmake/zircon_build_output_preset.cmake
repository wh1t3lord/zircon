# Invoked by zircon_output_presets.cmake with ZIRCON_PRESET_CONFIG=$<CONFIG>.
# Configure and build exactly one isolated output tree, then stop on any error.

if (NOT ZIRCON_PRESET_CONFIG)
	message(FATAL_ERROR "ZIRCON_PRESET_CONFIG is required")
endif()

set(_solution_config "${ZIRCON_PRESET_CONFIG}")
if ("${_solution_config}" MATCHES "^Debug-")
	set(_build_type Debug)
	set(_preset "${_solution_config}")
	string(REPLACE "Debug-" "" _preset "${_preset}")
elseif ("${_solution_config}" MATCHES "^Release-")
	set(_build_type Release)
	set(_preset "${_solution_config}")
	string(REPLACE "Release-" "" _preset "${_preset}")
else()
	# A standard configuration is not a preset; do no work.
	return()
endif()

set(_xp_variant FALSE)
string(FIND "${_preset}" " (v141_xp)" _xp_suffix_position)
if (NOT _xp_suffix_position EQUAL -1)
	set(_xp_variant TRUE)
	string(REPLACE " (v141_xp)" "" _preset "${_preset}")
endif()
set(_supported_names
	"FullStatic" "GameKtk" "KotekStatic-ZirconDLL" "FullDLL"
	"KotekDLL-ZirconStatic")
list(FIND _supported_names "${_preset}" _preset_index)
if (_preset_index EQUAL -1)
	message(FATAL_ERROR "unknown zircon output preset '${_solution_config}'")
endif()

set(_zircon_modules
	"zircon.core;zircon.ecs;zircon.editor;zircon.editor.commands;zircon.editor.session;zircon.editor.ui;zircon.game;zircon.game.session;zircon.render;zircon.world")
set(_force_shared "")
set(_force_static "")
if ("${_preset}" STREQUAL "FullStatic")
	set(_development_type STATIC)
	set(_linkage STATIC)
elseif ("${_preset}" STREQUAL "GameKtk")
	set(_development_type SHARED)
	set(_linkage STATIC)
elseif ("${_preset}" STREQUAL "KotekStatic-ZirconDLL")
	set(_development_type SHARED)
	set(_linkage STATIC)
	set(_force_shared "${_zircon_modules}")
elseif ("${_preset}" STREQUAL "FullDLL")
	# Experimental until K18; explicit user opt-in only.
	set(_development_type SHARED)
	set(_linkage SHARED)
elseif ("${_preset}" STREQUAL "KotekDLL-ZirconStatic")
	# Experimental until K18; zircon and its closure stay static.
	set(_development_type STATIC)
	set(_linkage SHARED)
	set(_force_static "${_zircon_modules}")
endif()

include("${ZIRCON_ROOT}/cmake/zircon_preset_paths.cmake")
zircon_preset_path_id(_path_id "${_build_type}" "${_preset}" "${_xp_variant}")
# Preserve semicolon module lists as ONE -D argument through execute_process.
string(REPLACE ";" "\\;" _force_shared "${_force_shared}")
string(REPLACE ";" "\\;" _force_static "${_force_static}")
set(_binary_dir "${ZIRCON_OUTER_BINARY}/p/${_path_id}")
set(_output_dir "${ZIRCON_OUTER_BINARY}/p/${_path_id}")
set(_configure_args
	-S "${ZIRCON_ROOT}"
	-B "${_binary_dir}"
	-G "${ZIRCON_GENERATOR}"
	"-DKOTEK_DEVELOPMENT_TYPE=${_development_type}"
	"-DKOTEK_LINKAGE=${_linkage}"
	"-DKOTEK_LINKAGE_FORCE_SHARED=${_force_shared}"
	"-DKOTEK_LINKAGE_FORCE_STATIC=${_force_static}"
	"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY=${_output_dir}/bin"
	"-DCMAKE_LIBRARY_OUTPUT_DIRECTORY=${_output_dir}/lib"
	"-DCMAKE_ARCHIVE_OUTPUT_DIRECTORY=${_output_dir}/lib"
	${ZIRCON_PRESET_OPTIONS})
if (ZIRCON_GENERATOR_PLATFORM)
	list(APPEND _configure_args -A "${ZIRCON_GENERATOR_PLATFORM}")
endif()
if (_xp_variant)
	list(APPEND _configure_args -T v141_xp)
elseif (ZIRCON_GENERATOR_TOOLSET)
	list(APPEND _configure_args -T "${ZIRCON_GENERATOR_TOOLSET}")
endif()
if (ZIRCON_TOOLCHAIN_FILE)
	list(APPEND _configure_args
		"-DCMAKE_TOOLCHAIN_FILE=${ZIRCON_TOOLCHAIN_FILE}")
endif()

if (_xp_variant OR ZIRCON_OUTER_WINDOWS_XP OR
	"${ZIRCON_GENERATOR_TOOLSET}" STREQUAL "v141_xp")
	# project() runs compiler checks before the nested root can write its own
	# targets. Seed the nested directory so those checks never inherit XP paths
	# from the outer ordinary Debug/Release configurations.
	file(MAKE_DIRECTORY "${_binary_dir}")
	include("${ZIRCON_ROOT}/cmake/zircon_windows_xp_targets.cmake")
	zircon_write_windows_xp_build_targets(
		"${_binary_dir}/Directory.Build.targets"
		Debug Release MinSizeRel RelWithDebInfo)
	list(APPEND _configure_args
		"-DKOTEK_WINDOWS_XP=ON"
		"-DKOTEK_CPP_STANDARD=17"
		"-DKOTEK_VCPKG_TRIPLET=x64-windows-v141"
		"-DKOTEK_LIBRARY_TYPE=EMB"
		"-DKOTEK_STD_LIBRARY_STATIC_CONTAINERS=ON"
		"-DKOTEK_STD_LIBRARY_HYBRID_CONTAINERS=OFF"
		"-DKOTEK_STD_LIBRARY_DYNAMIC_CONTAINERS=OFF"
		"-DKOTEK_RENDER_BACKEND=SOKOL"
		"-DKOTEK_NRI=OFF"
		"-DKOTEK_LOG_LIBRARY=CUSTOM"
		"-DKOTEK_JSON_LIBRARY=KOTEK_OWN"
		"-DKOTEK_MATH_LIBRARY=KOTEK_OWN"
		"-DKOTEK_MEMORY_ALLOCATOR_CPU=OFF"
		"-DKOTEK_USE_MEMORY_TRACKER=OFF"
		"-DKOTEK_CPU_PROFILER=OFF"
		"-DKOTEK_GPU_PROFILER=OFF"
		"-DKOTEK_UI_GAME_LIBRARY=NONE"
		"-DZIRCON_BGFX_D3D11_SHADERS=OFF")
else()
	list(APPEND _configure_args "-DKOTEK_WINDOWS_XP=OFF")
endif()

message(STATUS "[zircon]: configuring isolated ${_solution_config} in ${_binary_dir}")
execute_process(
	COMMAND ${CMAKE_COMMAND} ${_configure_args}
	RESULT_VARIABLE _configure_result)
if (NOT _configure_result EQUAL 0)
	message(FATAL_ERROR "failed to configure ${_solution_config} (exit ${_configure_result})")
endif()

if (NOT ZIRCON_PRESET_PARALLEL)
	set(ZIRCON_PRESET_PARALLEL 4)
endif()
message(STATUS "[zircon]: building isolated ${_solution_config}")
execute_process(
	COMMAND ${CMAKE_COMMAND} --build "${_binary_dir}"
		--config "${_build_type}" --parallel "${ZIRCON_PRESET_PARALLEL}"
	RESULT_VARIABLE _build_result)
if (NOT _build_result EQUAL 0)
	message(FATAL_ERROR "failed to build ${_solution_config} (exit ${_build_result})")
endif()
