# Write the coherent XP SDK include/library order without duplicating groups on
# repeated configures. The caller supplies every configuration that needs XP.
function(zircon_write_windows_xp_build_targets target_file)
	set(_xp_groups "")
	foreach (_solution_config ${ARGN})
		string(APPEND _xp_groups
			"  <PropertyGroup Condition=\"'$(Configuration)'=='${_solution_config}'\">\n"
			"    <IncludePath>$(VC_IncludePath);$(WindowsSdkDir_81)Include\\um;$(WindowsSdkDir_81)Include\\shared;$(WindowsSdk_71A_IncludePath);$(IncludePath)</IncludePath>\n"
			"    <LibraryPath>$(OutDir);$(VC_LibraryPath_x64);$(WindowsSdk_71A_LibraryPath_x64);$(WindowsSdkDir_81)Lib\\winv6.3\\um\\x64;$(LibraryPath)</LibraryPath>\n"
			"  </PropertyGroup>\n")
	endforeach()

	set(_xp_begin "<!-- zircon-xp-begin -->")
	set(_xp_end "<!-- zircon-xp-end -->")
	if (EXISTS "${target_file}")
		file(READ "${target_file}" _target_content)
	else()
		string(CONCAT _target_content
			"<Project xmlns=\"http://schemas.microsoft.com/developer/msbuild/2003\">\n"
			"  <PropertyGroup Condition=\"'$(MSBuildProjectName)' == 'kotek.core.containers.multithreading.condition_variable'\">\n"
			"    <IntDir>obj\\$(Configuration)\\</IntDir>\n"
			"  </PropertyGroup>\n"
			"</Project>\n")
	endif()
	# Only our marked block is replaced; preset-driver ItemGroups are preserved.
	string(REGEX REPLACE "${_xp_begin}(.|\n)*${_xp_end}" ""
		_target_content "${_target_content}")
	string(REPLACE "</Project>"
		"  ${_xp_begin}\n${_xp_groups}  ${_xp_end}\n</Project>"
		_target_content "${_target_content}")
	file(WRITE "${target_file}" "${_target_content}")
endfunction()

# Apply XP paths after all other Directory.Build.targets writers so their rules
# survive. An outer non-XP configure must NOT modify ordinary Debug/Release:
# the preset driver seeds its nested build before project() compiler checks.
function(zircon_apply_windows_xp_build_targets)
	if (NOT MSVC)
		return()
	endif()
	if (NOT KOTEK_WINDOWS_XP)
		set(_has_xp_presets FALSE)
		foreach (_solution_config IN LISTS CMAKE_CONFIGURATION_TYPES)
			if ("${_solution_config}" MATCHES "v141_xp")
				set(_has_xp_presets TRUE)
			endif()
		endforeach()
		if (NOT _has_xp_presets)
			return()
		endif()
	endif()

	set(_xp_configs)
	foreach (_solution_config IN LISTS CMAKE_CONFIGURATION_TYPES)
		if (KOTEK_WINDOWS_XP OR "${_solution_config}" MATCHES "v141_xp")
			list(APPEND _xp_configs "${_solution_config}")
		endif()
	endforeach()
	zircon_write_windows_xp_build_targets(
		"${CMAKE_BINARY_DIR}/Directory.Build.targets" ${_xp_configs})
endfunction()
