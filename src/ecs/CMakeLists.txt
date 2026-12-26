cmake_minimum_required(VERSION 3.21)

project(zircon.ecs VERSION 1 LANGUAGES CXX)


add_compile_options($<$<CXX_COMPILER_ID:MSVC>:/MP>)

set(zircon_enum_file_name "zircon_ecs_auto_enum_components.h")
set(zircon_create_component_by_enum_file_name "zircon_factory_create_component.cpp")
set(zircon_get_component_name_by_enum "zircon_factory_get_component_name_by_enum.cpp")
set(zircon_create_component_by_name "zircon_factory_create_component_by_name.cpp")
set(zircon_validate_get_component_type_of_all_components "zircon_validate_get_component_type_of_all_components.cpp")
set(zircon_serialize_deserialize_component "zircon_serialize_deserialize_component.cpp")
set(zircon_generate_header_component_fields "zircon_component_fields.h")
set(to_include_module_files 
	"zircon_ecs_components.h"
	"main_ecs_dll.cpp"
)

set(to_include_game_ecs_files
	"zircon_component_camera.cpp"
	"zircon_component_camera.h"
	"zircon_component_input.cpp"
	"zircon_component_input.h"
	"zircon_component_transform.cpp"
	"zircon_component_transform.h"
	"zircon_component_geometry.h"
	"zircon_component_geometry.cpp"
	"zircon_component_actor.h"
	"zircon_component_actor.cpp"
	"zircon_component_terrain_cbt.h"
	"zircon_component_terrain_cbt.cpp"
	"zircon_component_terrain_static.h"
	"zircon_component_terrain_static.cpp"
	"zircon_component_terrain_gcm.h"
	"zircon_component_terrain_gcm.cpp"
	"zircon_component_frustum.h"
	"zircon_component_frustum.cpp"
	"zircon_component_bounding_sphere.h"
	"zircon_component_bounding_sphere.cpp"
	"zircon_component_ui_surface.h"
	"zircon_component_ui_surface.cpp"
	"zircon_component_ui_camera.h"
	"zircon_component_ui_camera.cpp"
	"zircon_component_animation.h"
	"zircon_component_animation.cpp"
	# task Z25 A1 (CSG): the component pair — appended LAST so the
	# codegen'd enum keeps every existing value stable (scenes serialize
	# components by NAME, but stable enum values keep journals
	# debugging-friendly)
	"zircon_component_csg_primitive.h"
	"zircon_component_csg_primitive.cpp"
	"zircon_component_csg.h"
	"zircon_component_csg.cpp"
	# task Z24 B5b (clustered forward+ lighting): the light component —
	# appended LAST of the game list (the same append-only rule; the enum
	# values are runtime-only — scenes AND journaled commands serialize
	# components by NAME — the sdk trio shifting by one is the CSG
	# precedent's accepted cost)
	"zircon_component_light.h"
	"zircon_component_light.cpp"
)

set(to_include_game_factory_files 
	"zircon_factory.h"
	"zircon_factory_definitions.h"
	"zircon_factory.cpp"
)

set(to_include_sdk_ecs_files
	"zircon_component_sdk_scene_name.h"
	"zircon_component_sdk_scene_name.cpp"
	"zircon_component_sdk_camera.h"
	"zircon_component_sdk_camera.cpp"
	"zircon_component_sdk_input.h"
	"zircon_component_sdk_input.cpp"
)

#find_package(Python3 REQUIRED COMPONENTS Interpreter Development)

# All configure processes generate the same source-tree files. Serialize this
# whole section so concurrent GCC/Clang/MSVC configures cannot interleave a
# WRITE from one process with APPENDs from another and corrupt the headers.
file(LOCK "${CMAKE_SOURCE_DIR}/data_user/zircon_ecs_codegen.lock"
	GUARD PROCESS TIMEOUT 600)

# Generate outside the source tree, then publish completed files atomically.
# A concurrent compiler must never observe the WRITE/APPEND sequence below.
set(zircon_codegen_staging_dir "${CMAKE_BINARY_DIR}/zircon_ecs_codegen")
file(MAKE_DIRECTORY "${zircon_codegen_staging_dir}")
set(zircon_enum_file_name "${zircon_codegen_staging_dir}/${zircon_enum_file_name}")
set(zircon_create_component_by_enum_file_name "${zircon_codegen_staging_dir}/${zircon_create_component_by_enum_file_name}")
set(zircon_get_component_name_by_enum "${zircon_codegen_staging_dir}/${zircon_get_component_name_by_enum}")
set(zircon_create_component_by_name "${zircon_codegen_staging_dir}/${zircon_create_component_by_name}")
set(zircon_validate_get_component_type_of_all_components "${zircon_codegen_staging_dir}/${zircon_validate_get_component_type_of_all_components}")
set(zircon_serialize_deserialize_component "${zircon_codegen_staging_dir}/${zircon_serialize_deserialize_component}")

file(WRITE ${zircon_enum_file_name} "#pragma once")
file(WRITE ${zircon_create_component_by_enum_file_name} "
bool zircon_factory::create_component(
	zircon_ecs_context_t* p_context,
	KUN_KOTEK entity_t id,
	eZirconComponentType component_type_id,
	KUN_KOTEK KUN_KTK KUN_JSON value& serialized_component)
{
	bool result{};

	if (this->is_valid_entity(p_context, id))
	{
		switch (component_type_id)
		{
")
file(WRITE ${zircon_get_component_name_by_enum} "
const char* zircon_factory::get_component_name_by_enum(eZirconComponentType component_type) const noexcept {
	switch (component_type) {
")

file(WRITE ${zircon_create_component_by_name} "
	auto hash_component_name = KUN_KOTEK KUN_KTK hash<KUN_KOTEK KUN_KTK cstring_view>{}(component_name);
	bool was_found=false;
")
file(WRITE ${zircon_validate_get_component_type_of_all_components} "
	void zircon_factory::validate_get_component_type_of_all_components() const
	{
	#ifdef KOTEK_DEBUG
")

file(APPEND ${zircon_enum_file_name} "
enum eZirconComponentType : KUN_KOTEK enum_base_t {
")

file(WRITE ${zircon_serialize_deserialize_component}
"
void zircon_deserialize_component(
	const KUN_KOTEK KUN_KTK KUN_JSON value& serialized_data,
	zircon_component_interface* p_result
) noexcept
{
	KOTEK_ASSERT(p_result, \"must be valid\");

	if (p_result)
	{
		switch (static_cast<eZirconComponentType>(p_result->get_component_type()))
		{
")

set(filenames_lists)

foreach (filename IN LISTS to_include_game_ecs_files)
	get_filename_component(clear_filename ${filename} NAME_WE)
	list(APPEND filenames_list ${clear_filename})
endforeach()

foreach (filename IN LISTS to_include_sdk_ecs_files)
	get_filename_component(clear_filename ${filename} NAME_WE)
	list(APPEND filenames_list ${clear_filename})
endforeach()

list(REMOVE_DUPLICATES filenames_list)

foreach (filename IN LISTS filenames_list)
	file(APPEND ${zircon_enum_file_name} "
	k${filename},
	")

	file(APPEND ${zircon_serialize_deserialize_component}
	"
		case eZirconComponentType::k${filename}:
		{
			${filename}* p_casted = static_cast<${filename}*>(p_result);

			(*p_casted) = KUN_KOTEK KUN_JSON value_to<${filename}>(serialized_data);

			break;
		}
	")
	file(APPEND ${zircon_create_component_by_enum_file_name} "
		case eZirconComponentType::k${filename}:
		{
			KOTEK_ASSERT(this->has_component(p_context, id, eZirconComponentType::k${filename}) == false, \"supposed that entity doesn't have a such component ${filename} at all! Are you sure you called a right method?\");

			this->create_component(p_context, id, eZirconComponentType::k${filename});

			auto* p_interface = this->get_component_by_enum(p_context, id, eZirconComponentType::k${filename});
			KOTEK_ASSERT(p_interface, \"must return a valid component\");
			KOTEK_ASSERT(p_interface->get_component_type() == static_cast<KUN_KOTEK uint8_t>(eZirconComponentType::k${filename}), \"impossible something is terribly wrong :O\");

			${filename}& component = static_cast<${filename}&>(*p_interface);

			this->DeserializeComponent(&component, serialized_component);

			result = true;

			break;
		}
	")
	file(APPEND ${zircon_get_component_name_by_enum} "
		case eZirconComponentType::k${filename}:
		{
			return \"${filename}\";
		}
	")

	file(APPEND ${zircon_create_component_by_name} "
		if (hash_component_name == ${filename}::GetComponentNameHash())
		{
			was_found = true;
			this->CreateComponent<${filename}>(id);
		}
	")
	file(APPEND ${zircon_validate_get_component_type_of_all_components} "
		{
			${filename} instance_${filename};
			KOTEK_ASSERT(instance_${filename}.get_component_type() == eZirconComponentType::k${filename}, \"you didn't initialize this component type field correctly check your ctor please!\");
		}
	")
endforeach()

file(APPEND ${zircon_serialize_deserialize_component}
"
		default:
		{
			KOTEK_ASSERT(false, \"unregistered component type!\");
		}
		}
	}
}

KUN_KOTEK KUN_KTK KUN_JSON value zircon_serialize_component(
	zircon_component_interface* p_data
) noexcept
{
	KOTEK_ASSERT(p_data, \"must be valid\");

	if (p_data)
	{
		switch (static_cast<eZirconComponentType>(p_data->get_component_type()))
		{
")

file(APPEND ${zircon_enum_file_name} "
	kunknown
")

file(APPEND ${zircon_enum_file_name} "
};
")

file(APPEND ${zircon_enum_file_name}
"
inline constexpr const char* zircon_translate_component_type_enum_to_string(eZirconComponentType type) 
{
	switch (type)
	{
")

foreach (filename IN LISTS filenames_list)
	file(APPEND ${zircon_enum_file_name}
	"
	case eZirconComponentType::k${filename}:
	{
		return \"${filename}\";
	}
	"
	)

	file(APPEND ${zircon_serialize_deserialize_component}
	"
	case eZirconComponentType::k${filename}:
	{
		${filename}* p_casted = reinterpret_cast<${filename}*>(p_data);
		return KUN_KOTEK KUN_JSON value_from(*p_casted);
	}
	")
endforeach()

file(APPEND ${zircon_serialize_deserialize_component}
"
		default:
		{
			KOTEK_ASSERT(false, \"unregistered component type!\");
			return KUN_KOTEK KUN_JSON value();
		}
		}
	}
	return KUN_KOTEK KUN_JSON value();
}

KUN_KOTEK KUN_KTK KUN_JSON value zircon_serialize_component(
	zircon_component_interface* p_data,
	unsigned char* p_raw_memory,
	KUN_KOTEK size_t memory_size
) noexcept
{
	KOTEK_ASSERT(p_data, \"must be valid\");

	if (p_data)
	{
		switch (static_cast<eZirconComponentType>(p_data->get_component_type()))
		{
")

foreach (filename IN LISTS filenames_list)
	file(APPEND ${zircon_serialize_deserialize_component}
	"
	case eZirconComponentType::k${filename}:
	{
		KOTEK_ASSERT(p_raw_memory, \"you passed an invalid part of memory!\");
		KUN_KOTEK KUN_JSON static_resource res(p_raw_memory, memory_size);
		KUN_KOTEK KUN_JSON storage_ptr ptr(&res);
		${filename}* p_casted = reinterpret_cast<${filename}*>(p_data);
		return KUN_KOTEK KUN_JSON value_from(*p_casted, ptr);
	}
	")
endforeach()

file(APPEND ${zircon_serialize_deserialize_component}
"
		default:
		{
			KOTEK_ASSERT(false, \"unregistered component type\");
			return KUN_KOTEK KUN_JSON value();
		}
		}
	}
	return KUN_KOTEK KUN_JSON value();
}
")

file(APPEND ${zircon_enum_file_name}
"
	case eZirconComponentType::kunknown:
	{
		return \"zircon_component_unknown\";
	}
	default:
	{
		return \"ZIRCON_COMPONENT_TYPE_UNDEFINED_ENUM\";
	}
	}
}
")

file(APPEND ${zircon_create_component_by_enum_file_name} "
		}
	}

	return result;
}
")
file(APPEND ${zircon_get_component_name_by_enum} "
	default:
	{
		KOTEK_ASSERT(false, \"Unsupported component type, did you register that in your enum aka did you create files? Because enum is autogenerated by CMake\");
		return \"UNSUPPORTED_COMPONENT_ENUM\";
	}

}
}
")

file(APPEND ${zircon_create_component_by_name} "
	KOTEK_ASSERT(was_found,
		\"can't be you forgot to update this if \"
		\"statement (in case where you added a new \"
		\"component)\");
")

file(APPEND ${zircon_validate_get_component_type_of_all_components} "
#endif
}
")

configure_file("${zircon_enum_file_name}" "${CMAKE_CURRENT_SOURCE_DIR}/zircon_ecs_auto_enum_components.h" COPYONLY)
configure_file("${zircon_create_component_by_enum_file_name}" "${CMAKE_CURRENT_SOURCE_DIR}/zircon_factory_create_component.cpp" COPYONLY)
configure_file("${zircon_get_component_name_by_enum}" "${CMAKE_CURRENT_SOURCE_DIR}/zircon_factory_get_component_name_by_enum.cpp" COPYONLY)
configure_file("${zircon_create_component_by_name}" "${CMAKE_CURRENT_SOURCE_DIR}/zircon_factory_create_component_by_name.cpp" COPYONLY)
configure_file("${zircon_validate_get_component_type_of_all_components}" "${CMAKE_CURRENT_SOURCE_DIR}/zircon_validate_get_component_type_of_all_components.cpp" COPYONLY)
configure_file("${zircon_serialize_deserialize_component}" "${CMAKE_CURRENT_SOURCE_DIR}/zircon_serialize_deserialize_component.cpp" COPYONLY)

set(zircon_enum_file_name "zircon_ecs_auto_enum_components.h")
set(zircon_create_component_by_enum_file_name "zircon_factory_create_component.cpp")
set(zircon_get_component_name_by_enum "zircon_factory_get_component_name_by_enum.cpp")
set(zircon_create_component_by_name "zircon_factory_create_component_by_name.cpp")
set(zircon_validate_get_component_type_of_all_components "zircon_validate_get_component_type_of_all_components.cpp")
set(zircon_serialize_deserialize_component "zircon_serialize_deserialize_component.cpp")

#execute_process(
#	COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/component_fields_generator/generate_zircon.py --src ${CMAKE_CURRENT_SOURCE_DIR} --kotek_src ${CMAKE_CURRENT_SOURCE_DIR}/../../kotek/engine/kotek.core.defines_dependent.ecs/include/ --output ${CMAKE_CURRENT_SOURCE_DIR}/${zircon_generate_header_component_fields}
#    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
#    RESULT_VARIABLE generate_fields_component_header_result
#    ERROR_VARIABLE error_output
#)

set(zircon_generator_toolchain_args -G "${CMAKE_GENERATOR}")
if (CMAKE_GENERATOR_PLATFORM)
    list(APPEND zircon_generator_toolchain_args -A "${CMAKE_GENERATOR_PLATFORM}")
endif()
if (CMAKE_GENERATOR_TOOLSET)
    list(APPEND zircon_generator_toolchain_args -T "${CMAKE_GENERATOR_TOOLSET}")
endif()
if (KOTEK_WINDOWS_XP)
    list(APPEND zircon_generator_toolchain_args
        "-DKOTEK_USE_CPP_STANDARD=17" "-DKOTEK_WINDOWS_XP=ON")
endif()

execute_process(
    COMMAND ${CMAKE_COMMAND}
        ${zircon_generator_toolchain_args}
        -S ${CMAKE_SOURCE_DIR}/src/tools/cpp_generators/ecs_fields_generator
        -B ${CMAKE_BINARY_DIR}/zircon_tools
        -DKOTEK_DEPS_FOLDER=${KOTEK_DEPS_FOLDER}
        -DKOTEK_DEPS_FOLDER_ENABLE=${KOTEK_DEPS_FOLDER_ENABLE}
        -DKOTEK_ENGINE_ROOT_FOLDER_NAME=${KOTEK_ENGINE_ROOT_FOLDER_NAME}
        -DKOTEK_NUGET_PLATFORM_NAME=${KOTEK_NUGET_PLATFORM_NAME}
        -DKOTEK_NUGET_COMPILER_NAME=${KOTEK_NUGET_COMPILER_NAME}
        -DKOTEK_NUGET_ARCH_BIT_NUMBER=${KOTEK_NUGET_ARCH_BIT_NUMBER}
)



# Determine current build configuration
if(CMAKE_CONFIGURATION_TYPES)
    # Multi-config generator (Visual Studio, Xcode, etc.)
    # We can't know the active config at configure time, so we'll use the first available
    list(GET CMAKE_CONFIGURATION_TYPES 0 current_config)
    message(STATUS "Multi-config generator detected, using first configuration: ${current_config}")
else()
    # Single-config generator (Make, Ninja, etc.)
    set(current_config "${CMAKE_BUILD_TYPE}")
    if(NOT current_config)
        set(current_config "Release")  # Default if not specified
    endif()
    message(STATUS "Build configuration: ${current_config}")
endif()

# execute_process runs during configure, where generator expressions are not
# evaluated. Keep the multi-config path explicit here; custom commands below
# still use ZIRCON_GENERATOR_EXECUTABLE with $<CONFIG> at build time.
if (CMAKE_CONFIGURATION_TYPES)
	set(zircon_generator_configure_executable "${CMAKE_BINARY_DIR}/zircon_tools/${current_config}/zircon_generator")
else()
	set(zircon_generator_configure_executable "${ZIRCON_GENERATOR_EXECUTABLE}")
endif()

message(STATUS "building zircon_tools for current configuration: ${current_config}")


execute_process(
	COMMAND ${CMAKE_COMMAND}
		--build ${CMAKE_BINARY_DIR}/zircon_tools
		--config ${current_config}
	COMMAND_ERROR_IS_FATAL ANY
)

execute_process(
	COMMAND "${zircon_generator_configure_executable}" --type 0 --src ${CMAKE_CURRENT_SOURCE_DIR} --kotek_src ${CMAKE_CURRENT_SOURCE_DIR}/../../kotek/src/kotek.core.defines_dependent.ecs/include/ --output ${CMAKE_CURRENT_SOURCE_DIR}/${zircon_generate_header_component_fields}
	COMMAND_ERROR_IS_FATAL ANY
)

execute_process(
	COMMAND "${zircon_generator_configure_executable}" --type 2 ${CMAKE_SOURCE_DIR}/src/render/bgfx/passes/no_streaming
	COMMAND_ERROR_IS_FATAL ANY
)

file(LOCK "${CMAKE_SOURCE_DIR}/data_user/zircon_ecs_codegen.lock" RELEASE)

kotek_add_library(${PROJECT_NAME}
	${to_include_sdk_ecs_files}
	${to_include_game_ecs_files}
	${to_include_module_files}
	${to_include_game_factory_files}
	"zircon_component_interface.h"
	"zircon_component_interface.cpp"
	# the CSG core (task Z25 A1) — header-only templates + the scalar
	# configuration; NOT in the codegen lists (they name no component)
	"zircon_csg_defs.h"
	"zircon_csg_evaluate.h"
	${zircon_enum_file_name}
	${zircon_generate_header_component_fields}
	## we don't include some files because they're used in project with #include directive so they compile with project implicitly
)


# Add custom command to generate header

#add_custom_command(
#    TARGET ${PROJECT_NAME}
#	PRE_BUILD
#    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/../tools/component_fields_generator/generate_zircon.py --src ${CMAKE_CURRENT_SOURCE_DIR} --kotek_src ${CMAKE_CURRENT_SOURCE_DIR}/../../kotek/engine/kotek.core.defines_dependent.ecs/include/ --output ${zircon_generate_header_component_fields}
#	COMMAND_ECHO STDOUT
#    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
#    COMMENT "Generating zircon component fields header"
#    VERBATIM
#)

#add_custom_command(
#	TARGET ${PROJECT_NAME}
#	PRE_BUILD 
#	COMMAND ${CMAKE_BINARY_DIR}
 #   WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  #  COMMENT "Generating zircon component fields header"
  #  VERBATIM
#)

add_custom_command(
	TARGET ${PROJECT_NAME}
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
	COMMAND "${ZIRCON_GENERATOR_EXECUTABLE}" --type 0 --src ${CMAKE_CURRENT_SOURCE_DIR} --kotek_src ${CMAKE_CURRENT_SOURCE_DIR}/../../kotek/src/kotek.core.defines_dependent.ecs/include/ --output ${CMAKE_CURRENT_SOURCE_DIR}/${zircon_generate_header_component_fields}
    COMMENT "Building zircon_generator"
)

# TODO: add if when game.ktk builds as shared

set_target_properties(${PROJECT_NAME} PROPERTIES FOLDER "engine/ecs")

if (UNIX)
    set_property(TARGET ${PROJECT_NAME} PROPERTY POSITION_INDEPENDENT_CODE ON)
endif()

source_group("Game/Components" FILES 
	${to_include_game_ecs_files}
	"zircon_component_interface.h"
	"zircon_component_interface.cpp"
	"zircon_csg_defs.h"
	"zircon_csg_evaluate.h"
	${zircon_enum_file_name}
)
source_group("Game/Factory" FILES ${to_include_game_factory_files})
source_group("SDK/Components" FILES ${to_include_sdk_ecs_files})
source_group("Module" FILES ${to_include_module_files})

kotek_target_precompile_headers(${PROJECT_NAME} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:<kotek.pch/pch.h>>")

kotek_target_link_libraries(${PROJECT_NAME} PUBLIC zircon.core)