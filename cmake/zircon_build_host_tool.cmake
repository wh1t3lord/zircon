# Build a nested host tool only for real compiler configurations. Output-layout
# presets (Debug-FullStatic, etc.) return immediately: the isolated preset driver
# builds whatever it needs in its own tree.

if (NOT ZIRCON_HOST_TOOL_CONFIG MATCHES "^(Debug|Release|RelWithDebInfo|MinSizeRel)$")
	return()
endif()

set(_needs_build TRUE)
if (EXISTS "${ZIRCON_HOST_TOOL_STAMP}")
	set(_needs_build FALSE)
	file(TIMESTAMP "${ZIRCON_HOST_TOOL_STAMP}" _stamp_time)
	foreach (_dependency IN LISTS ZIRCON_HOST_TOOL_DEPENDS)
		if (EXISTS "${_dependency}")
			file(TIMESTAMP "${_dependency}" _dependency_time)
			if (_dependency_time GREATER _stamp_time)
				set(_needs_build TRUE)
				break()
			endif()
		endif()
	endforeach()
endif()
if (NOT _needs_build)
	return()
endif()

message(STATUS "building host tool in ${ZIRCON_HOST_TOOL_BUILD_DIR} (${ZIRCON_HOST_TOOL_CONFIG})")
execute_process(
	COMMAND ${CMAKE_COMMAND} ${ZIRCON_HOST_TOOL_CONFIGURE_ARGS}
	RESULT_VARIABLE _configure_result)
if (NOT _configure_result EQUAL 0)
	message(FATAL_ERROR "host-tool configure failed (${_configure_result})")
endif()
execute_process(
	COMMAND ${CMAKE_COMMAND} --build "${ZIRCON_HOST_TOOL_BUILD_DIR}"
		--config "${ZIRCON_HOST_TOOL_CONFIG}"
	RESULT_VARIABLE _build_result)
if (NOT _build_result EQUAL 0)
	message(FATAL_ERROR "host-tool build failed (${_build_result})")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -E touch "${ZIRCON_HOST_TOOL_STAMP}")
