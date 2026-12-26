# zircon_bcn_bake.cmake — builds the BCn texture baker at BUILD time through a
# nested standalone configure. Output-layout presets leave host tools to their
# isolated trees instead of receiving unsupported configuration names.

set(ZIRCON_BCN_BAKE_BUILD_DIR "${CMAKE_BINARY_DIR}/zircon_tools_bcn_bake")
if (WIN32)
	set(ZIRCON_BCN_BAKE_EXE "${ZIRCON_BCN_BAKE_BUILD_DIR}/$<CONFIG>/zircon_bcn_bake.exe")
else()
	set(ZIRCON_BCN_BAKE_EXE "${ZIRCON_BCN_BAKE_BUILD_DIR}/$<CONFIG>/zircon_bcn_bake")
endif()
set(ZIRCON_BCN_BAKE_STAMP "${ZIRCON_BCN_BAKE_BUILD_DIR}/zircon_bcn_bake-$<CONFIG>.stamp")
set(ZIRCON_BCN_BAKE_TOOL_DIR "${CMAKE_SOURCE_DIR}/src/tools/zircon_bcn_encoder")

set(_zircon_bcn_bake_toolchain_args -G "${CMAKE_GENERATOR}")
if (CMAKE_GENERATOR_PLATFORM)
	list(APPEND _zircon_bcn_bake_toolchain_args -A "${CMAKE_GENERATOR_PLATFORM}")
endif()
if (CMAKE_GENERATOR_TOOLSET)
	list(APPEND _zircon_bcn_bake_toolchain_args -T "${CMAKE_GENERATOR_TOOLSET}")
endif()
set(_zircon_bcn_bake_configure_args
	${_zircon_bcn_bake_toolchain_args}
	-S "${ZIRCON_BCN_BAKE_TOOL_DIR}"
	-B "${ZIRCON_BCN_BAKE_BUILD_DIR}"
	"-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}"
	"-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}"
	"-DZIRCON_KOTEK_SOURCE_DIR=${CMAKE_SOURCE_DIR}/kotek/src"
	"-DZIRCON_KOTEK_GENERATED_DIR=${CMAKE_BINARY_DIR}/kotek/src"
	"-DZIRCON_KOTEK_DEVELOPMENT_TYPE=${KOTEK_DEVELOPMENT_TYPE}"
	"-DZIRCON_KOTEK_LOG_LIBRARY=${KOTEK_LOG_LIBRARY}"
	"-DCMAKE_TOOLCHAIN_FILE=${CMAKE_SOURCE_DIR}/kotek/vcpkg/scripts/buildsystems/vcpkg.cmake"
	"-DVCPKG_TARGET_TRIPLET=${KOTEK_VCPKG_TRIPLET}")
if (KOTEK_WINDOWS_XP)
	list(APPEND _zircon_bcn_bake_configure_args
		"-DKOTEK_USE_CPP_STANDARD=17" "-DKOTEK_WINDOWS_XP=ON")
endif()
set(_zircon_bcn_bake_depends
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/zircon_bcn_bake.cpp"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/zircon_bcn_encoder_adapter.h"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/zircon_tool_alias_prologue.h"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/CMakeLists.txt"
	"${CMAKE_SOURCE_DIR}/src/core/zircon_texture_bcn.h"
	"${CMAKE_SOURCE_DIR}/src/core/zircon_texture_bcn.cpp"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/rgbcx.cpp"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/rgbcx.h"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/bc7enc.cpp"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/bc7enc.h"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/bc7decomp.cpp"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/bc7decomp.h"
	"${ZIRCON_BCN_BAKE_TOOL_DIR}/bcdec.h"
	"${CMAKE_BINARY_DIR}/kotek/src/kotek.core.defines.static.cpp/include/kotek_std_preprocessors.h")

add_custom_target(zircon_bcn_bake_tool ALL
	COMMAND ${CMAKE_COMMAND}
		"-DZIRCON_HOST_TOOL_CONFIG=$<CONFIG>"
		"-DZIRCON_HOST_TOOL_BUILD_DIR=${ZIRCON_BCN_BAKE_BUILD_DIR}"
		"-DZIRCON_HOST_TOOL_STAMP=${ZIRCON_BCN_BAKE_STAMP}"
		"-DZIRCON_HOST_TOOL_CONFIGURE_ARGS=${_zircon_bcn_bake_configure_args}"
		"-DZIRCON_HOST_TOOL_DEPENDS=${_zircon_bcn_bake_depends}"
		-P "${CMAKE_SOURCE_DIR}/cmake/zircon_build_host_tool.cmake"
	COMMENT "building zircon_bcn_bake (host tool when applicable)"
	VERBATIM)
set_target_properties(zircon_bcn_bake_tool PROPERTIES FOLDER "engine/tools")
