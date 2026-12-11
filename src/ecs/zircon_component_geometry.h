#pragma once

#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>

#include "zircon_component_interface.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

// capacity of the glTF mesh source name (task Z3 P2c): a file name
// resolved under data_game/models/ — empty means the primitive
// (procedural box) path, set means the glTF-lite loader's output
#define zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH 64

class zircon_component_geometry
	: public zircon_component_interface
{
public:
	zircon_component_geometry(void);
	~zircon_component_geometry(void);

	KUN_KOTEK uint8_t get_component_type(void
	) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

	KUN_KOTEK size_t get_vertex_count(void) const noexcept;
	void set_vertex_count(KUN_KOTEK size_t count) noexcept;

	KUN_KOTEK size_t get_index_count(void) const noexcept;
	void set_index_count(KUN_KOTEK size_t count) noexcept;

	const char* get_path(void) const noexcept;
	void set_path(const KUN_KOTEK cstring_t& path) noexcept;

	bool is_visible(void) const noexcept;
	void set_visible(bool status) noexcept;

	KUN_KOTEK size_t get_render_vertex_buffer_offset(void
	) const noexcept;
	KUN_KOTEK size_t get_render_index_buffer_offset(void
	) const noexcept;

	void set_render_vertex_buffer_offset(KUN_KOTEK size_t offset
	) noexcept;
	void set_render_index_buffer_offset(KUN_KOTEK size_t offset
	) noexcept;

	// make things better just using universal approach and not
	// using direct handles of any GAPI that's why it is uint8_t
	// (not like uint32_t in GL or VK or DX)
	KUN_KOTEK uint8_t get_render_vertex_buffer_id(void
	) const noexcept;
	KUN_KOTEK uint8_t get_render_index_buffer_id(void
	) const noexcept;

	KUN_KOTEK KUN_CORE eStaticGeometryType
	get_geometry_type() const noexcept;
	void set_geometry_type(KUN_KOTEK KUN_CORE eStaticGeometryType type
	) noexcept;

	// the glTF mesh source (P2c): empty = the primitive path
	// (get_geometry_type() decides the procedural shape), set = a
	// model file name resolved under data_game/models/ and decoded by
	// the glTF-lite loader (zircon.core)
	const char* get_mesh_name(void) const noexcept;
	void set_mesh_name(const char* p_mesh_name) noexcept;

private:
	bool m_is_enabled;
	bool m_is_use_model;
	bool m_is_visible;
	KUN_KOTEK uint8_t m_render_internal_vertex_buffer_id;
	KUN_KOTEK uint8_t m_render_internal_index_buffer_id;

	KUN_KOTEK KUN_CORE eStaticGeometryType m_geometry_type;
	const char* m_p_geometry_name;
	KUN_KOTEK size_t m_render_internal_vertex_buffer_offset;
	KUN_KOTEK size_t m_render_internal_index_buffer_offset;
	KUN_KOTEK static_cstring_t<
		zircon_DEF_COMPONENT_GEOMETRY_MESH_NAME_MAX_LENGTH>
		m_mesh_name;

	// making for release much much tight for memory
	// release means without editor
#ifdef KOTEK_USE_SDK_IMGUI
	KUN_KOTEK size_t m_vertex_count;
	KUN_KOTEK size_t m_index_count;
	KUN_KOTEK cstring_t m_path;
#endif
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(
	const KUN_KOTEK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_JSON value& write_to,
	const zircon_component_geometry& data
)
{
	unsigned char p_storage_memory[4096];

	KUN_KOTEK KUN_JSON static_resource storage(p_storage_memory);
	KUN_KOTEK KUN_JSON object geometry(&storage);

	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_IS_ENABLED] =
			data.is_enabled();
	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_IS_VISIBLE] =
			data.is_visible();
	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_GEOMETRY_TYPE] =
			static_cast<KUN_KOTEK enum_base_t>(
				data.get_geometry_type()
			);
	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_MESH_NAME] =
			data.get_mesh_name();

	#ifdef KOTEK_USE_SDK_IMGUI
	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_VERTEX_COUNT] =
			data.get_vertex_count();
	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_INDEX_COUNT] =
			data.get_index_count();
	geometry
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_PATH] =
			data.get_path();
	#endif

	write_to = geometry;
}

inline zircon_component_geometry tag_invoke(
	const KUN_KOTEK KUN_JSON value_to_tag<zircon_component_geometry>&,
	const KUN_KOTEK KUN_JSON value& read_from
)
{
	auto geometry = read_from.as_object();

	zircon_component_geometry result;

	result.set_enabled(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_IS_ENABLED
	        )
			.as_bool()
	);
	result.set_visible(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_IS_VISIBLE
	        )
			.as_bool()
	);
	result.set_geometry_type(static_cast<
							 KUN_KOTEK KUN_CORE eStaticGeometryType>(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_GEOMETRY_TYPE
	        )
			.to_number<KUN_KOTEK enum_base_t>()
	));
	result.set_mesh_name(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_MESH_NAME
	        )
			.as_string()
			.c_str()
	);

	#ifdef KOTEK_USE_SDK_IMGUI
	result.set_vertex_count(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_VERTEX_COUNT
	        )
			.to_number<KUN_KOTEK size_t>()
	);
	result.set_index_count(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_INDEX_COUNT
	        )
			.to_number<KUN_KOTEK size_t>()
	);
	result.set_path(
		geometry
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_GEOMETRY_FIELD_M_PATH
	        )
			.as_string()
			.c_str()
	);
	#endif

	return result;
}
#endif
