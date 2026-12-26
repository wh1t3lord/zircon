# Z38: output-layout presets for CMake-generated Visual Studio solutions.
#
# CMake fixes target linkage at configure time. One custom target drives an
# isolated configure+build for the CURRENT solution configuration, avoiding both
# target-type relabeling and ALL_BUILD's config-independent dependency fan-out.

if (NOT MSVC OR NOT "${CMAKE_GENERATOR}" MATCHES "^Visual Studio")
	return()
endif()
if (DEFINED ZIRCON_OUTPUT_PRESETS_ENABLE AND NOT ZIRCON_OUTPUT_PRESETS_ENABLE)
	return()
endif()

set(_zircon_preset_types "Debug" "Release")
set(_zircon_preset_names
	"FullStatic" "GameKtk" "KotekStatic-ZirconDLL" "FullDLL"
	"KotekDLL-ZirconStatic")
set(_zircon_preset_configs)
foreach (_build_type IN LISTS _zircon_preset_types)
	foreach (_preset IN LISTS _zircon_preset_names)
		list(APPEND _zircon_preset_configs "${_build_type}-${_preset}")
		if ("${CMAKE_GENERATOR}" STREQUAL "Visual Studio 17 2022" AND
			NOT KOTEK_WINDOWS_XP AND
			NOT "${CMAKE_GENERATOR_TOOLSET}" STREQUAL "v141_xp")
			list(APPEND _zircon_preset_configs
				"${_build_type}-${_preset} (v141_xp)")
		endif()
	endforeach()
endforeach()
list(APPEND CMAKE_CONFIGURATION_TYPES ${_zircon_preset_configs})
list(REMOVE_DUPLICATES CMAKE_CONFIGURATION_TYPES)
set(CMAKE_CONFIGURATION_TYPES "${CMAKE_CONFIGURATION_TYPES}" CACHE STRING
	"Visual Studio configurations, including isolated zircon output presets" FORCE)

# ALL_BUILD's ProjectReference list is configuration-independent in generated
# vcxproj files. Filter it in MSBuild itself: every preset removes every
# reference and adds back only the one driver for the current configuration.
# Standard configurations do not match any ItemGroup and remain unchanged.
set(_directory_targets "<Project xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n")
foreach (_solution_config IN LISTS _zircon_preset_configs)
	string(APPEND _directory_targets
		"  <ItemGroup Condition=\"'$(Configuration)'=='${_solution_config}' AND '$(MSBuildProjectName)'=='ALL_BUILD'\">\n"
		"    <ProjectReference Remove=\"**/*\" />\n"
		"    <ProjectReference Include=\"$(MSBuildProjectDirectory)\\zircon_output_preset.vcxproj\">\n"
		"      <Name>zircon_output_preset</Name>\n"
		"      <ReferenceOutputAssembly>false</ReferenceOutputAssembly>\n"
		"      <CopyToOutputDirectory>Never</CopyToOutputDirectory>\n"
		"    </ProjectReference>\n"
		"  </ItemGroup>\n")
endforeach()
# Preserve the existing long-target-name workaround emitted by its module.
string(APPEND _directory_targets
	"  <PropertyGroup Condition=\"'$(MSBuildProjectName)' == 'kotek.core.containers.multithreading.condition_variable'\">\n"
	"    <IntDir>obj\\$(Configuration)\\</IntDir>\n"
	"  </PropertyGroup>\n"
	"</Project>\n")
file(WRITE "${CMAKE_BINARY_DIR}/Directory.Build.targets" "${_directory_targets}")

set(_zircon_preset_options
	"-DKOTEK_OFFLINE_SOLUTIONS_AUTO=OFF"
	"-DZIRCON_OUTPUT_PRESETS_ENABLE=OFF")
foreach (_option IN ITEMS
	KOTEK_CONFIGURATION_TYPE KOTEK_DEPS_FOLDER KOTEK_DEPS_FOLDER_ENABLE
	KOTEK_VCPKG_TRIPLET KOTEK_NUGET_PLATFORM_NAME KOTEK_NUGET_COMPILER_NAME
	KOTEK_NUGET_ARCH_BIT_NUMBER KOTEK_LIBRARY_TYPE
	KOTEK_STD_LIBRARY_STATIC_CONTAINERS KOTEK_STD_LIBRARY_HYBRID_CONTAINERS
	KOTEK_STD_LIBRARY_DYNAMIC_CONTAINERS KOTEK_TESTS KOTEK_TESTS_RUNTIME
	KOTEK_ASSERT_STDERR_ROUTING KOTEK_USE_MEMORY_TRACKER
	KOTEK_MEMORY_LEAK_DETECTION KOTEK_MEMORY_ALLOCATOR_CPU
	KOTEK_JSON_LIBRARY KOTEK_JSON_SHORT_KEYS KOTEK_JSON_KEY_SHORT_LENGTH
	KOTEK_MATH_LIBRARY KOTEK_WINDOW_LIBRARY KOTEK_LOG_LIBRARY
	KOTEK_ECS_BACKEND KOTEK_NRI KOTEK_RENDER_BACKEND
	KOTEK_STARTUP_RENDERER KOTEK_STARTUP_RENDERER_VERSION
	KOTEK_STARTUP_RENDERER_VENDOR KOTEK_CPU_PROFILER KOTEK_GPU_PROFILER
	KOTEK_CPP_ASAN KOTEK_GAME_OUTPUT_LIBRARY_NAME
	ZIRCON_GRAPHICS_DEVELOPMENT ZIRCON_TESTS_HEAVY ZIRCON_CSG_PRECISION
	ZIRCON_BGFX_D3D11_SHADERS)
	if (DEFINED ${_option})
		list(APPEND _zircon_preset_options "-D${_option}=${${_option}}")
	endif()
endforeach()

add_custom_target(zircon_output_preset ALL
	COMMAND ${CMAKE_COMMAND}
		"-DZIRCON_PRESET_CONFIG=$<CONFIG>"
		"-DZIRCON_ROOT=${CMAKE_CURRENT_SOURCE_DIR}"
		"-DZIRCON_OUTER_BINARY=${CMAKE_BINARY_DIR}"
		"-DZIRCON_GENERATOR=${CMAKE_GENERATOR}"
		"-DZIRCON_GENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
		"-DZIRCON_GENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
		"-DZIRCON_OUTER_WINDOWS_XP=${KOTEK_WINDOWS_XP}"
		"-DZIRCON_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
		"-DZIRCON_PRESET_OPTIONS=${_zircon_preset_options}"
		"-DZIRCON_PRESET_PARALLEL=${ZIRCON_PRESET_PARALLEL}"
		-P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/zircon_build_output_preset.cmake"
	COMMENT "Configure and build the isolated $<CONFIG> output"
	USES_TERMINAL)
# Standard configurations never run the preset driver. Each custom
# configuration runs exactly one driver, whose script reads $<CONFIG>.
foreach (_other_config IN LISTS CMAKE_CONFIGURATION_TYPES)
	list(FIND _zircon_preset_configs "${_other_config}" _is_preset)
	if (_is_preset EQUAL -1)
		string(TOUPPER "${_other_config}" _other_upper)
		set_property(TARGET zircon_output_preset PROPERTY
			"EXCLUDE_FROM_DEFAULT_BUILD_${_other_upper}" TRUE)
	endif()
endforeach()

# The startup project remains kotek. Its debugger selects the same isolated
# binary that the current configuration builds, while the working directory
# stays relative to the generating repository root.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/zircon_preset_paths.cmake")
set(_debugger_expression "${CMAKE_BINARY_DIR}/bin/$<CONFIG>/kotek.exe")
foreach (_build_type IN LISTS _zircon_preset_types)
	foreach (_preset IN LISTS _zircon_preset_names)
		set(_solution_config "${_build_type}-${_preset}")
		zircon_preset_path_id(_path_id "${_build_type}" "${_preset}" FALSE)
		set(_output_dir "${CMAKE_BINARY_DIR}/p/${_path_id}")
		set(_debugger_expression
			"$<IF:$<STREQUAL:$<CONFIG>,${_solution_config}>,${_output_dir}/bin/${_build_type}/kotek.exe,${_debugger_expression}>")
		if ("${CMAKE_GENERATOR}" STREQUAL "Visual Studio 17 2022" AND
			NOT KOTEK_WINDOWS_XP AND
			NOT "${CMAKE_GENERATOR_TOOLSET}" STREQUAL "v141_xp")
			set(_solution_config "${_solution_config} (v141_xp)")
			zircon_preset_path_id(_path_id "${_build_type}" "${_preset}" TRUE)
			set(_output_dir "${CMAKE_BINARY_DIR}/p/${_path_id}")
			set(_debugger_expression
				"$<IF:$<STREQUAL:$<CONFIG>,${_solution_config}>,${_output_dir}/bin/${_build_type}/kotek.exe,${_debugger_expression}>")
		endif()
	endforeach()
endforeach()
set_property(TARGET ${KOTEK_PROJECT_NAME_OVERRIDE_KOTEK} PROPERTY
	VS_DEBUGGER_COMMAND "${_debugger_expression}")
file(RELATIVE_PATH _zircon_debugger_root
	"${CMAKE_CURRENT_BINARY_DIR}/kotek/src/kotek.exe"
	"${CMAKE_CURRENT_SOURCE_DIR}")
set_property(TARGET ${KOTEK_PROJECT_NAME_OVERRIDE_KOTEK} PROPERTY
	VS_DEBUGGER_WORKING_DIRECTORY "$(ProjectDir)${_zircon_debugger_root}")
message(STATUS "[zircon]: isolated output presets enabled: ${_zircon_preset_configs}")
