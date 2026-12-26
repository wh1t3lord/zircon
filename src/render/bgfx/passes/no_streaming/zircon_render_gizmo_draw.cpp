#include "zircon_render_gizmo_draw.h"

#include <cmath>

namespace
{
	KOTEK_CPP_KEYWORD_CONSTEXPR float zircon_gizmo_pi = 3.14159265358979323846f;

	void axis_vector(KUN_KOTEK uint8_t axis, float* p_out) noexcept
	{
		p_out[0] = axis == 0 ? 1.0f : 0.0f;
		p_out[1] = axis == 1 ? 1.0f : 0.0f;
		p_out[2] = axis == 2 ? 1.0f : 0.0f;
	}
	void cross(const float* p_a, const float* p_b, float* p_out) noexcept
	{
		p_out[0] = p_a[1] * p_b[2] - p_a[2] * p_b[1];
		p_out[1] = p_a[2] * p_b[0] - p_a[0] * p_b[2];
		p_out[2] = p_a[0] * p_b[1] - p_a[1] * p_b[0];
	}
	float length(const float* p_v) noexcept
	{
		return KUN_KOTEK KUN_KTK sqrt(
			p_v[0] * p_v[0] + p_v[1] * p_v[1] + p_v[2] * p_v[2]);
	}
	void normalize(float* p_v) noexcept
	{
		const float magnitude = length(p_v);
		if (magnitude <= 1e-8f)
			return;
		p_v[0] /= magnitude;
		p_v[1] /= magnitude;
		p_v[2] /= magnitude;
	}

	void build_cylinder(no_streaming::zircon_gizmo_vertex_t* p_out_vertices,
		KUN_KOTEK uint16_t* p_out_indices, KUN_KOTEK uint16_t base_vertex,
		float cylinder_length, float radius) noexcept
	{
		for (KUN_KOTEK uint32_t segment = 0;
			 segment < zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS; ++segment)
		{
			const float angle = 2.0f * zircon_gizmo_pi * segment /
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS;
			const float y = KUN_KOTEK KUN_KTK cos(angle) * radius;
			const float z = KUN_KOTEK KUN_KTK sin(angle) * radius;
			p_out_vertices[segment].m_position[0] = 0.0f;
			p_out_vertices[segment].m_position[1] = y;
			p_out_vertices[segment].m_position[2] = z;
			p_out_vertices[zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + segment]
				.m_position[0] = cylinder_length;
			p_out_vertices[zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + segment]
				.m_position[1] = y;
			p_out_vertices[zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + segment]
				.m_position[2] = z;
		}
		auto& center = p_out_vertices[2 * zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS];
		center.m_position[0] = 0.0f;
		center.m_position[1] = 0.0f;
		center.m_position[2] = 0.0f;

		KUN_KOTEK uint32_t cursor = 0;
		for (KUN_KOTEK uint16_t segment = 0;
			 segment < zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS; ++segment)
		{
			const KUN_KOTEK uint16_t next = static_cast<KUN_KOTEK uint16_t>(
				(segment + 1) % zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS);
			p_out_indices[cursor++] = base_vertex + segment;
			p_out_indices[cursor++] = base_vertex +
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + segment;
			p_out_indices[cursor++] = base_vertex +
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + next;
			p_out_indices[cursor++] = base_vertex + segment;
			p_out_indices[cursor++] = base_vertex +
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + next;
			p_out_indices[cursor++] = base_vertex + next;
			p_out_indices[cursor++] = base_vertex +
				2 * zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS;
			p_out_indices[cursor++] = base_vertex + next;
			p_out_indices[cursor++] = base_vertex + segment;
		}
	}

	void build_cone(no_streaming::zircon_gizmo_vertex_t* p_out_vertices,
		KUN_KOTEK uint16_t* p_out_indices, KUN_KOTEK uint16_t base_vertex,
		float base_x, float apex_x, float radius) noexcept
	{
		for (KUN_KOTEK uint32_t segment = 0;
			 segment < zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS; ++segment)
		{
			const float angle = 2.0f * zircon_gizmo_pi * segment /
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS;
			p_out_vertices[segment].m_position[0] = base_x;
			p_out_vertices[segment].m_position[1] =
				KUN_KOTEK KUN_KTK cos(angle) * radius;
			p_out_vertices[segment].m_position[2] =
				KUN_KOTEK KUN_KTK sin(angle) * radius;
		}
		auto& apex = p_out_vertices[zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS];
		apex.m_position[0] = apex_x;
		apex.m_position[1] = 0.0f;
		apex.m_position[2] = 0.0f;
		auto& center = p_out_vertices[zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + 1];
		center.m_position[0] = base_x;
		center.m_position[1] = 0.0f;
		center.m_position[2] = 0.0f;

		KUN_KOTEK uint32_t cursor = 0;
		for (KUN_KOTEK uint16_t segment = 0;
			 segment < zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS; ++segment)
		{
			const KUN_KOTEK uint16_t next = static_cast<KUN_KOTEK uint16_t>(
				(segment + 1) % zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS);
			p_out_indices[cursor++] = base_vertex + segment;
			p_out_indices[cursor++] = base_vertex +
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS;
			p_out_indices[cursor++] = base_vertex + next;
			p_out_indices[cursor++] = base_vertex +
				zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + 1;
			p_out_indices[cursor++] = base_vertex + next;
			p_out_indices[cursor++] = base_vertex + segment;
		}
	}

	void build_cube(no_streaming::zircon_gizmo_vertex_t* p_out_vertices,
		KUN_KOTEK uint16_t* p_out_indices, KUN_KOTEK uint16_t base_vertex,
		float center_x, float half_size) noexcept
	{
		for (KUN_KOTEK uint8_t corner = 0; corner < 8; ++corner)
		{
			p_out_vertices[corner].m_position[0] =
				center_x + ((corner & 1) ? half_size : -half_size);
			p_out_vertices[corner].m_position[1] =
				(corner & 2) ? half_size : -half_size;
			p_out_vertices[corner].m_position[2] =
				(corner & 4) ? half_size : -half_size;
		}
		const KUN_KOTEK uint16_t cube_indices[zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT] = {
			0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6,
			0, 1, 5, 0, 5, 4, 2, 6, 7, 2, 7, 3,
			0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5};
		for (KUN_KOTEK uint32_t index = 0;
			 index < zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT; ++index)
			p_out_indices[index] = base_vertex + cube_indices[index];
	}

	void build_ring(no_streaming::zircon_gizmo_vertex_t* p_out_vertices,
		KUN_KOTEK uint16_t* p_out_indices, KUN_KOTEK uint16_t base_vertex,
		float tube_radius) noexcept
	{
		for (KUN_KOTEK uint32_t radial = 0;
			 radial < zircon_DEF_RENDER_PASS_GIZMO_RING_RADIAL_SEGMENTS; ++radial)
		{
			const float angle_radial = 2.0f * zircon_gizmo_pi * radial /
				zircon_DEF_RENDER_PASS_GIZMO_RING_RADIAL_SEGMENTS;
			const float cos_radial = KUN_KOTEK KUN_KTK cos(angle_radial);
			const float sin_radial = KUN_KOTEK KUN_KTK sin(angle_radial);
			for (KUN_KOTEK uint32_t tube = 0;
				 tube < zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS; ++tube)
			{
				const float angle_tube = 2.0f * zircon_gizmo_pi * tube /
					zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS;
				const float radius = 1.0f + tube_radius *
					KUN_KOTEK KUN_KTK cos(angle_tube);
				auto& vertex = p_out_vertices[
					radial * zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS + tube];
				vertex.m_position[0] = radius * cos_radial;
				vertex.m_position[1] = radius * sin_radial;
				vertex.m_position[2] = tube_radius *
					KUN_KOTEK KUN_KTK sin(angle_tube);
			}
		}

		KUN_KOTEK uint32_t cursor = 0;
		for (KUN_KOTEK uint16_t radial = 0;
			 radial < zircon_DEF_RENDER_PASS_GIZMO_RING_RADIAL_SEGMENTS; ++radial)
		{
			const KUN_KOTEK uint16_t radial_next = static_cast<KUN_KOTEK uint16_t>(
				(radial + 1) % zircon_DEF_RENDER_PASS_GIZMO_RING_RADIAL_SEGMENTS);
			for (KUN_KOTEK uint16_t tube = 0;
				 tube < zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS; ++tube)
			{
				const KUN_KOTEK uint16_t tube_next = static_cast<KUN_KOTEK uint16_t>(
					(tube + 1) % zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS);
				const KUN_KOTEK uint16_t v00 = base_vertex + radial *
					zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS + tube;
				const KUN_KOTEK uint16_t v01 = base_vertex + radial *
					zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS + tube_next;
				const KUN_KOTEK uint16_t v10 = base_vertex + radial_next *
					zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS + tube;
				const KUN_KOTEK uint16_t v11 = base_vertex + radial_next *
					zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS + tube_next;
				p_out_indices[cursor++] = v00;
				p_out_indices[cursor++] = v10;
				p_out_indices[cursor++] = v11;
				p_out_indices[cursor++] = v00;
				p_out_indices[cursor++] = v11;
				p_out_indices[cursor++] = v01;
			}
		}
	}
}

namespace no_streaming
{
	void zircon_gizmo_build_model_along_axis(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept
	{
		KOTEK_ASSERT(axis_a < 3, "the along-axis builders need an axis");
		KOTEK_ASSERT(p_gizmo_origin, "must be valid");
		KOTEK_ASSERT(p_out_model, "must be valid storage");
		(void)axis_b;
		float axis[3];
		axis_vector(axis_a, axis);
		const float reference[3] = {axis_a == 1 ? 1.0f : 0.0f,
			axis_a == 1 ? 0.0f : 1.0f, 0.0f};
		float second[3];
		cross(axis, reference, second);
		normalize(second);
		float third[3];
		cross(axis, second, third);
		for (int component = 0; component < 3; ++component)
		{
			p_out_model[component] = axis[component] * gizmo_scale;
			p_out_model[4 + component] = second[component] * gizmo_scale;
			p_out_model[8 + component] = third[component] * gizmo_scale;
			p_out_model[12 + component] = p_gizmo_origin[component];
		}
		p_out_model[3] = 0.0f;
		p_out_model[7] = 0.0f;
		p_out_model[11] = 0.0f;
		p_out_model[15] = 1.0f;
	}

	void zircon_gizmo_build_model_ring(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept
	{
		KOTEK_ASSERT(axis_a < 3, "the ring builder needs an axis");
		KOTEK_ASSERT(p_gizmo_origin, "must be valid");
		KOTEK_ASSERT(p_out_model, "must be valid storage");
		(void)axis_b;
		float axis[3];
		axis_vector(axis_a, axis);
		const float reference[3] = {axis_a == 1 ? 1.0f : 0.0f,
			axis_a == 1 ? 0.0f : 1.0f, 0.0f};
		float second[3];
		cross(axis, reference, second);
		normalize(second);
		float first[3];
		cross(second, axis, first);
		for (int component = 0; component < 3; ++component)
		{
			p_out_model[component] = first[component] * gizmo_scale;
			p_out_model[4 + component] = second[component] * gizmo_scale;
			p_out_model[8 + component] = axis[component] * gizmo_scale;
			p_out_model[12 + component] = p_gizmo_origin[component];
		}
		p_out_model[3] = 0.0f;
		p_out_model[7] = 0.0f;
		p_out_model[11] = 0.0f;
		p_out_model[15] = 1.0f;
	}

	void zircon_gizmo_build_model_center(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept
	{
		KOTEK_ASSERT(p_gizmo_origin, "must be valid");
		KOTEK_ASSERT(p_out_model, "must be valid storage");
		(void)axis_a;
		(void)axis_b;
		for (int element = 0; element < 16; ++element)
			p_out_model[element] = 0.0f;
		p_out_model[0] = gizmo_scale;
		p_out_model[5] = gizmo_scale;
		p_out_model[10] = gizmo_scale;
		p_out_model[12] = p_gizmo_origin[0];
		p_out_model[13] = p_gizmo_origin[1];
		p_out_model[14] = p_gizmo_origin[2];
		p_out_model[15] = 1.0f;
	}

	void zircon_gizmo_build_model_quad(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept
	{
		KOTEK_ASSERT(axis_a < 3 && axis_b < 3, "the quad builder needs two axes");
		KOTEK_ASSERT(p_gizmo_origin, "must be valid");
		KOTEK_ASSERT(p_out_model, "must be valid storage");
		float axis_a_vector[3];
		float axis_b_vector[3];
		axis_vector(axis_a, axis_a_vector);
		axis_vector(axis_b, axis_b_vector);
		float normal[3];
		cross(axis_a_vector, axis_b_vector, normal);
		for (int component = 0; component < 3; ++component)
		{
			p_out_model[component] = axis_a_vector[component] * gizmo_scale;
			p_out_model[4 + component] = axis_b_vector[component] * gizmo_scale;
			p_out_model[8 + component] = normal[component] * gizmo_scale;
			p_out_model[12 + component] = p_gizmo_origin[component];
		}
		p_out_model[3] = 0.0f;
		p_out_model[7] = 0.0f;
		p_out_model[11] = 0.0f;
		p_out_model[15] = 1.0f;
	}

	float zircon_gizmo_compute_screen_scale(const float* p_camera_position,
		const float* p_gizmo_origin, float projection_one_over_tan_fovy,
		float viewport_height_pixels) noexcept
	{
		KOTEK_ASSERT(p_camera_position, "must be valid");
		KOTEK_ASSERT(p_gizmo_origin, "must be valid");
		if (!p_camera_position || !p_gizmo_origin)
			return 1.0f;
		if (projection_one_over_tan_fovy <= 1e-6f)
			projection_one_over_tan_fovy = 1.7320508f;
		if (viewport_height_pixels < 1.0f)
			viewport_height_pixels = 1.0f;
		const float delta[3] = {p_gizmo_origin[0] - p_camera_position[0],
			p_gizmo_origin[1] - p_camera_position[1],
			p_gizmo_origin[2] - p_camera_position[2]};
		const float distance = length(delta);
		const float world_height = 2.0f * distance / projection_one_over_tan_fovy;
		return world_height *
			(zircon_DEF_RENDER_PASS_GIZMO_SCREEN_EXTENT_PIXELS / viewport_height_pixels);
	}
}

namespace no_streaming
{
	void zircon_gizmo_build_draw_mesh(zircon_gizmo_mesh_data_t& out_mesh) noexcept
	{
		KUN_KOTEK uint32_t vertex_cursor = 0;
		KUN_KOTEK uint32_t index_cursor = 0;
		for (KUN_KOTEK uint8_t section_index = 0;
			 section_index < static_cast<KUN_KOTEK uint8_t>(
				eZirconRenderPassGizmoMeshSection::kCount); ++section_index)
		{
			const auto section = static_cast<eZirconRenderPassGizmoMeshSection>(section_index);
			const KUN_KOTEK uint32_t section_index_offset = index_cursor;
			auto* p_vertices = out_mesh.m_vertices.data() + vertex_cursor;
			auto* p_indices = out_mesh.m_indices.data() + index_cursor;
			const auto base_vertex = static_cast<KUN_KOTEK uint16_t>(vertex_cursor);
			switch (section)
			{
			case eZirconRenderPassGizmoMeshSection::kArrow:
				build_cylinder(p_vertices, p_indices, base_vertex,
					zircon_DEF_RENDER_PASS_GIZMO_ARROW_SHAFT_LENGTH,
					zircon_DEF_RENDER_PASS_GIZMO_ARROW_SHAFT_RADIUS);
				vertex_cursor += zircon_DEF_RENDER_GIZMO_CYLINDER_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_CYLINDER_INDEX_COUNT;
				build_cone(out_mesh.m_vertices.data() + vertex_cursor,
					out_mesh.m_indices.data() + index_cursor,
					static_cast<KUN_KOTEK uint16_t>(vertex_cursor),
					zircon_DEF_RENDER_PASS_GIZMO_ARROW_SHAFT_LENGTH, 1.0f,
					zircon_DEF_RENDER_PASS_GIZMO_ARROW_TIP_RADIUS);
				vertex_cursor += zircon_DEF_RENDER_GIZMO_CONE_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_CONE_INDEX_COUNT;
				break;
			case eZirconRenderPassGizmoMeshSection::kScaleAxis:
				build_cylinder(p_vertices, p_indices, base_vertex, 1.0f,
					zircon_DEF_RENDER_PASS_GIZMO_ARROW_SHAFT_RADIUS);
				vertex_cursor += zircon_DEF_RENDER_GIZMO_CYLINDER_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_CYLINDER_INDEX_COUNT;
				build_cube(out_mesh.m_vertices.data() + vertex_cursor,
					out_mesh.m_indices.data() + index_cursor,
					static_cast<KUN_KOTEK uint16_t>(vertex_cursor), 1.0f,
					zircon_DEF_RENDER_PASS_GIZMO_CENTER_HALF_SIZE);
				vertex_cursor += zircon_DEF_RENDER_GIZMO_CUBE_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT;
				break;
			case eZirconRenderPassGizmoMeshSection::kRing:
				build_ring(p_vertices, p_indices, base_vertex,
					zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_RADIUS);
				vertex_cursor += zircon_DEF_RENDER_GIZMO_RING_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_RING_INDEX_COUNT;
				break;
			case eZirconRenderPassGizmoMeshSection::kCube:
				build_cube(p_vertices, p_indices, base_vertex, 0.0f,
					zircon_DEF_RENDER_PASS_GIZMO_CENTER_HALF_SIZE);
				vertex_cursor += zircon_DEF_RENDER_GIZMO_CUBE_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT;
				break;
			case eZirconRenderPassGizmoMeshSection::kQuad:
				p_vertices[0].m_position[0] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MIN;
				p_vertices[0].m_position[1] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MIN;
				p_vertices[0].m_position[2] = 0.0f;
				p_vertices[1].m_position[0] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MAX;
				p_vertices[1].m_position[1] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MIN;
				p_vertices[1].m_position[2] = 0.0f;
				p_vertices[2].m_position[0] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MAX;
				p_vertices[2].m_position[1] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MAX;
				p_vertices[2].m_position[2] = 0.0f;
				p_vertices[3].m_position[0] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MIN;
				p_vertices[3].m_position[1] = zircon_DEF_RENDER_PASS_GIZMO_QUAD_MAX;
				p_vertices[3].m_position[2] = 0.0f;
				p_indices[0] = base_vertex + 0;
				p_indices[1] = base_vertex + 1;
				p_indices[2] = base_vertex + 2;
				p_indices[3] = base_vertex + 0;
				p_indices[4] = base_vertex + 2;
				p_indices[5] = base_vertex + 3;
				vertex_cursor += zircon_DEF_RENDER_GIZMO_QUAD_VERTEX_COUNT;
				index_cursor += zircon_DEF_RENDER_GIZMO_QUAD_INDEX_COUNT;
				break;
			default:
				KOTEK_ASSERT(false, "unhandled gizmo mesh section");
				break;
			}
			out_mesh.m_sections[section_index].m_index_offset = section_index_offset;
			out_mesh.m_sections[section_index].m_index_count =
				index_cursor - section_index_offset;
		}
		KOTEK_ASSERT(vertex_cursor == zircon_DEF_RENDER_GIZMO_TOTAL_VERTEX_COUNT,
			"gizmo vertex count mismatch");
		KOTEK_ASSERT(index_cursor == zircon_DEF_RENDER_GIZMO_TOTAL_INDEX_COUNT,
			"gizmo index count mismatch");
	}

	const zircon_gizmo_draw_handle_t* zircon_gizmo_get_draw_handles(void) noexcept
	{
		static const zircon_gizmo_draw_handle_t handles[zircon_gizmo_draw_handle_count] = {
#define ZIRCON_GIZMO_DRAW_HANDLE_ENTRY(mode, klass, section, axis_a, axis_b, builder) \
	{mode, klass, section, axis_a, axis_b, &builder},
			ZIRCON_GIZMO_DRAW_HANDLE_LIST(ZIRCON_GIZMO_DRAW_HANDLE_ENTRY)
#undef ZIRCON_GIZMO_DRAW_HANDLE_ENTRY
		};
		return handles;
	}
}
