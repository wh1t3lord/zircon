#pragma once

// zircon_component_csg_primitive — one CSG PRIMITIVE per entity (task
// Z25 A1): the type enum (kBox evaluated exactly; kWedge the exact
// 5-plane ramp; kCylinder box-approximated this phase — see
// zircon_csg_evaluate.h), the dimensions in the CONFIGURED precision
// (zircon_csg_scalar_t), a material id, the operation flags (bit 0 =
// subtractive; additive/union is the default) and the per-primitive
// transform (position + rotation quat in the scalar; scale stays on
// the dimensions, not on the entity transform — the plan's ECS shape).
// The compound (zircon_component_csg) references these by entity id.
//
// json boundary: the scalars serialize as DOUBLE arrays (the
// mode-independent representation — exact in every precision mode, see
// the roundtrip argument on zircon_csg_u32f_to_double), so a scene
// written by one precision build loads in another.

#include <kotek.core.defines.static.cpp/include/kotek_core_defines_static_cpp.h>
#include <kotek.core.containers.string/include/kotek_core_containers_string.h>
#include <kotek.core.defines_dependent.ecs/include/kotek_core_defines_dependent_ecs.h>

#include "zircon_component_interface.h"
#include "zircon_csg_defs.h"
#include "zircon_csg_evaluate.h"

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

class zircon_component_csg_primitive
	: public zircon_component_interface
{
public:
	zircon_component_csg_primitive(void);
	~zircon_component_csg_primitive(void);

	KUN_KOTEK uint8_t get_component_type(void
	) const noexcept override;

	bool is_enabled(void) const noexcept;
	void set_enabled(bool status) noexcept;

	eZirconCsgPrimitiveType get_primitive_type(void) const noexcept;
	void set_primitive_type(eZirconCsgPrimitiveType type) noexcept;

	KUN_KOTEK uint8_t get_operation_flags(void) const noexcept;
	void set_operation_flags(KUN_KOTEK uint8_t flags) noexcept;
	bool is_subtractive(void) const noexcept;
	void set_subtractive(bool status) noexcept;

	KUN_KOTEK uint16_t get_material_id(void) const noexcept;
	void set_material_id(KUN_KOTEK uint16_t id) noexcept;

	// the scalar accessors (per axis / quat component — the configured
	// precision; the axis/component index is a programmer contract)
	zircon_csg_scalar_t get_dimension(KUN_KOTEK uint8_t axis
	) const noexcept;
	void set_dimension(
		KUN_KOTEK uint8_t axis, zircon_csg_scalar_t value) noexcept;
	void set_dimensions(zircon_csg_scalar_t x, zircon_csg_scalar_t y,
		zircon_csg_scalar_t z) noexcept;

	zircon_csg_scalar_t get_position_axis(KUN_KOTEK uint8_t axis
	) const noexcept;
	void set_position_axis(
		KUN_KOTEK uint8_t axis, zircon_csg_scalar_t value) noexcept;
	void set_position(zircon_csg_scalar_t x, zircon_csg_scalar_t y,
		zircon_csg_scalar_t z) noexcept;

	zircon_csg_scalar_t get_rotation_component(KUN_KOTEK uint8_t component
	) const noexcept;
	void set_rotation_component(
		KUN_KOTEK uint8_t component, zircon_csg_scalar_t value) noexcept;
	void set_rotation(zircon_csg_scalar_t x, zircon_csg_scalar_t y,
		zircon_csg_scalar_t z, zircon_csg_scalar_t w) noexcept;

	// An edited convex brush is stored by value: component copies used by
	// journal deltas never share a pointer or an owning allocation.
	bool use_custom_brush(void) const noexcept
	{
		return this->m_use_custom_brush;
	}
	const zircon_csg_brush_t<zircon_csg_scalar_t>& get_custom_brush(
		void) const noexcept
	{
		return this->m_custom_brush;
	}
	void set_custom_brush(
		const zircon_csg_brush_t<zircon_csg_scalar_t>& brush,
		bool is_enabled = true) noexcept
	{
		this->m_custom_brush = brush;
		this->m_use_custom_brush = is_enabled;
	}
	void clear_custom_brush(void) noexcept
	{
		this->m_custom_brush.m_planes.clear();
		this->m_custom_brush.m_vertices.clear();
		this->m_custom_brush.m_faces.clear();
		this->m_use_custom_brush = false;
	}

	// the ECS -> evaluation-core seam (the only conversion point the
	// core sees; zircon_csg_evaluate.h stays ECS-free)
	void fill_desc(zircon_csg_primitive_desc_t<zircon_csg_scalar_t>&
			out_desc) const noexcept;

private:
	bool m_is_enabled;
	eZirconCsgPrimitiveType m_primitive_type;
	KUN_KOTEK uint8_t m_operation_flags;
	KUN_KOTEK uint16_t m_material_id;
	zircon_csg_scalar_t m_dimensions[3];
	zircon_csg_scalar_t m_position[3];
	zircon_csg_scalar_t m_rotation[4]; // quat x, y, z, w
	bool m_use_custom_brush{false};
	zircon_csg_brush_t<zircon_csg_scalar_t> m_custom_brush;
};

#ifdef KOTEK_USE_NOT_CUSTOM_LIBRARY
inline void tag_invoke(
	const KUN_KOTEK KUN_KTK KUN_JSON value_from_tag&,
	KUN_KOTEK KUN_KTK KUN_JSON value& write_to,
	const zircon_component_csg_primitive& data
)
{
	using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;

	KUN_KOTEK array_t<unsigned char, ZIRCON_DEF_CSG_JSON_STORAGE_SIZE>
		p_storage_memory{};

	KUN_KOTEK KUN_KTK KUN_JSON static_resource storage(
		p_storage_memory.data(), p_storage_memory.size());
	KUN_KOTEK KUN_KTK KUN_JSON object primitive(&storage);

	primitive
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_IS_ENABLED] =
			data.is_enabled();
	primitive
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_PRIMITIVE_TYPE] =
			static_cast<KUN_KOTEK enum_base_t>(data.get_primitive_type());
	primitive
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_OPERATION_FLAGS] =
			data.get_operation_flags();
	primitive
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_MATERIAL_ID] =
			data.get_material_id();

	{
		KUN_KOTEK KUN_KTK KUN_JSON array dimensions(&storage);

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		{
			dimensions.push_back(
				traits_t::to_double(data.get_dimension(axis)));
		}

		primitive
			[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_DIMENSIONS] =
				std::move(dimensions);
	}

	{
		KUN_KOTEK KUN_KTK KUN_JSON array position(&storage);

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		{
			position.push_back(
				traits_t::to_double(data.get_position_axis(axis)));
		}

		primitive
			[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_POSITION] =
				std::move(position);
	}

	{
		KUN_KOTEK KUN_KTK KUN_JSON array rotation(&storage);

		for (KUN_KOTEK uint8_t component = 0; component < 4; ++component)
		{
			rotation.push_back(traits_t::to_double(
				data.get_rotation_component(component)));
		}

		primitive
			[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_ROTATION] =
				std::move(rotation);
	}

	primitive
		[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_USE_CUSTOM_BRUSH] =
			data.use_custom_brush();

	// the object is present in both states: toggling the flag alone is a
	// valid journaled edit and malformed/old input can never force .at() on
	// a missing custom-brush object
	{
		const auto& source = data.get_custom_brush();
		KUN_KOTEK KUN_KTK KUN_JSON object custom(&storage);
		KUN_KOTEK KUN_KTK KUN_JSON array planes(&storage);

		for (const auto& plane : source.m_planes)
		{
			KUN_KOTEK KUN_KTK KUN_JSON array row(&storage);
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				row.push_back(traits_t::to_double(plane.m_normal.m[axis]));
			row.push_back(traits_t::to_double(plane.m_dist));
			planes.push_back(std::move(row));
		}

		KUN_KOTEK KUN_KTK KUN_JSON array vertices(&storage);
		for (const auto& vertex : source.m_vertices)
		{
			KUN_KOTEK KUN_KTK KUN_JSON array row(&storage);
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				row.push_back(traits_t::to_double(vertex.m[axis]));
			vertices.push_back(std::move(row));
		}

		KUN_KOTEK KUN_KTK KUN_JSON array faces(&storage);
		for (const auto& face : source.m_faces)
		{
			KUN_KOTEK KUN_KTK KUN_JSON array row(&storage);
			row.push_back(face.m_vertex_start);
			row.push_back(face.m_vertex_count);
			row.push_back(face.m_plane_index);
			faces.push_back(std::move(row));
		}

		// null is the canonical empty table: it is smaller and, unlike an
		// empty array, cannot be mistaken for a numeric row by generic JSON
		// field editors or malformed user input
		if (planes.empty()) custom["p"] = nullptr;
		else custom["p"] = std::move(planes);
		if (vertices.empty()) custom["v"] = nullptr;
		else custom["v"] = std::move(vertices);
		if (faces.empty()) custom["f"] = nullptr;
		else custom["f"] = std::move(faces);
		custom["m"] = source.m_material_id;
		primitive
			[ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_CUSTOM_BRUSH] =
				std::move(custom);
	}

	write_to = primitive;
}

inline zircon_component_csg_primitive tag_invoke(
	const KUN_KOTEK KUN_KTK KUN_JSON value_to_tag<
		zircon_component_csg_primitive>&,
	const KUN_KOTEK KUN_KTK KUN_JSON value& read_from
)
{
	using traits_t = zircon_csg_scalar_traits<zircon_csg_scalar_t>;

	auto primitive = read_from.as_object();

	zircon_component_csg_primitive result;

	result.set_enabled(
		primitive
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_IS_ENABLED
	        )
			.as_bool()
	);
	result.set_primitive_type(static_cast<eZirconCsgPrimitiveType>(
		primitive
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_PRIMITIVE_TYPE
	        )
			.to_number<KUN_KOTEK enum_base_t>()
	));
	result.set_operation_flags(
		primitive
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_OPERATION_FLAGS
	        )
			.to_number<KUN_KOTEK uint8_t>()
	);
	result.set_material_id(
		primitive
			.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_MATERIAL_ID
	        )
			.to_number<KUN_KOTEK uint16_t>()
	);

	{
		const auto& dimensions =
			primitive
				.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_DIMENSIONS
	            )
				.as_array();

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		{
			result.set_dimension(axis,
				traits_t::from_double(
					dimensions[axis].to_number<double>()));
		}
	}

	{
		const auto& position =
			primitive
				.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_POSITION
	            )
				.as_array();

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		{
			result.set_position_axis(axis,
				traits_t::from_double(
					position[axis].to_number<double>()));
		}
	}

	{
		const auto& rotation =
			primitive
				.at(ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_ROTATION
	            )
				.as_array();

		for (KUN_KOTEK uint8_t component = 0; component < 4; ++component)
		{
			result.set_rotation_component(component,
				traits_t::from_double(
					rotation[component].to_number<double>()));
		}
	}

	const auto* p_use_custom = primitive.if_contains(
		ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_USE_CUSTOM_BRUSH);
	const bool use_custom = p_use_custom && p_use_custom->as_bool();
	zircon_csg_brush_t<zircon_csg_scalar_t> brush;

	if (const auto* p_custom = primitive.if_contains(
			ZIRCON_DEF_GAME_ZIRCON_COMPONENT_CSG_PRIMITIVE_FIELD_M_CUSTOM_BRUSH))
	{
		const auto custom = p_custom->as_object();

		if (custom.at("p").is_array())
		{
			for (const auto& row_value : custom.at("p").as_array())
			{
				if (row_value.is_array() == false || row_value.as_array().size() != 4)
					continue;
				const auto& row = row_value.as_array();
				zircon_csg_plane_t<zircon_csg_scalar_t> plane;
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					plane.m_normal.m[axis] = traits_t::from_double(
						row[axis].to_number<double>());
				}
				plane.m_dist = traits_t::from_double(row[3].to_number<double>());
				brush.m_planes.push_back(plane);
			}
		}

		if (custom.at("v").is_array())
		{
			for (const auto& row_value : custom.at("v").as_array())
			{
				if (row_value.is_array() == false || row_value.as_array().size() != 3)
					continue;
				const auto& row = row_value.as_array();
				brush.m_vertices.push_back(zircon_csg_make_vec3(
					traits_t::from_double(row[0].to_number<double>()),
					traits_t::from_double(row[1].to_number<double>()),
					traits_t::from_double(row[2].to_number<double>())));
			}
		}

		if (custom.at("f").is_array())
		{
			for (const auto& row_value : custom.at("f").as_array())
			{
				if (row_value.is_array() == false || row_value.as_array().size() != 3)
					continue;
				const auto& row = row_value.as_array();
				brush.m_faces.push_back(zircon_csg_face_t{
					row[0].to_number<KUN_KOTEK uint16_t>(),
					row[1].to_number<KUN_KOTEK uint8_t>(),
					row[2].to_number<KUN_KOTEK uint8_t>()});
			}
		}

		if (custom.at("m").is_number())
			brush.m_material_id = custom.at("m").to_number<KUN_KOTEK uint16_t>();
	}

	result.set_custom_brush(brush, use_custom);

	return result;
}
#endif
