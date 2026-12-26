# zircon_kpacker.cmake — builds the .kpack host tool at BUILD time through a
# nested standalone configure. The driver is configuration-aware: real compiler
# configurations build it; output-layout presets leave it to their isolated tree.

set(ZIRCON_KPACKER_BUILD_DIR "${CMAKE_BINARY_DIR}/zircon_tools_kpacker")
if (WIN32)
	set(ZIRCON_KPACKER_EXE "${ZIRCON_KPACKER_BUILD_DIR}/$<CONFIG>/zircon_kpacker.exe")
else()
	set(ZIRCON_KPACKER_EXE "${ZIRCON_KPACKER_BUILD_DIR}/$<CONFIG>/zircon_kpacker")
endif()
set(ZIRCON_KPACKER_STAMP "${ZIRCON_KPACKER_BUILD_DIR}/zircon_kpacker-$<CONFIG>.stamp")
set(ZIRCON_KPACKER_PACK_MODULE_DIR "${CMAKE_SOURCE_DIR}/kotek/src/kotek.core.filesystem.pack")

set(_zircon_kpacker_toolchain_args -G "${CMAKE_GENERATOR}")
if (CMAKE_GENERATOR_PLATFORM)
	list(APPEND _zircon_kpacker_toolchain_args -A "${CMAKE_GENERATOR_PLATFORM}")
endif()
if (CMAKE_GENERATOR_TOOLSET)
	list(APPEND _zircon_kpacker_toolchain_args -T "${CMAKE_GENERATOR_TOOLSET}")
endif()
set(_zircon_kpacker_configure_args
	${_zircon_kpacker_toolchain_args}
	-S "${CMAKE_SOURCE_DIR}/src/tools/zircon_kpacker"
	-B "${ZIRCON_KPACKER_BUILD_DIR}"
	"-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
	"-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
	"-DZIRCON_KOTEK_SOURCE_DIR=${CMAKE_SOURCE_DIR}/kotek/src"
	"-DZIRCON_KOTEK_GENERATED_DIR=${CMAKE_BINARY_DIR}/kotek/src"
	"-DZIRCON_KOTEK_DEVELOPMENT_TYPE=${KOTEK_DEVELOPMENT_TYPE}"
	"-DZIRCON_KOTEK_LOG_LIBRARY=${KOTEK_LOG_LIBRARY}"
	"-DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/kotek/vcpkg/scripts/buildsystems/vcpkg.cmake"
	"-DVCPKG_TARGET_TRIPLET=${KOTEK_VCPKG_TRIPLET}")
if (KOTEK_WINDOWS_XP)
	list(APPEND _zircon_kpacker_configure_args
		"-DKOTEK_USE_CPP_STANDARD=17" "-DKOTEK_WINDOWS_XP=ON")
endif()
set(_zircon_kpacker_depends
	"${CMAKE_SOURCE_DIR}/src/tools/zircon_kpacker/zircon_kpacker.cpp"
	"${CMAKE_SOURCE_DIR}/src/tools/zircon_kpacker/CMakeLists.txt"
	"${ZIRCON_KPACKER_PACK_MODULE_DIR}/src/kotek_kpack_writer.cpp"
	"${ZIRCON_KPACKER_PACK_MODULE_DIR}/src/kotek_filesystem_pack.cpp"
	"${ZIRCON_KPACKER_PACK_MODULE_DIR}/include/kotek_kpack_format.h"
	"${ZIRCON_KPACKER_PACK_MODULE_DIR}/include/kotek_filesystem_pack.h"
	"${CMAKE_BINARY_DIR}/kotek/src/kotek.core.defines.static.cpp/include/kotek_std_preprocessors.h")

add_custom_target(zircon_kpacker_tool ALL
	COMMAND ${CMAKE_COMMAND}
		"-DZIRCON_HOST_TOOL_CONFIG=$<CONFIG>"
		"-DZIRCON_HOST_TOOL_BUILD_DIR=${ZIRCON_KPACKER_BUILD_DIR}"
		"-DZIRCON_HOST_TOOL_STAMP=${ZIRCON_KPACKER_STAMP}"
		"-DZIRCON_HOST_TOOL_CONFIGURE_ARGS=${_zircon_kpacker_configure_args}"
		"-DZIRCON_HOST_TOOL_DEPENDS=${_zircon_kpacker_depends}"
		-P "${CMAKE_SOURCE_DIR}/cmake/zircon_build_host_tool.cmake"
	COMMENT "building zircon_kpacker (host tool when applicable)"
	VERBATIM)
set_target_properties(zircon_kpacker_tool PROPERTIES FOLDER "engine/tools")
