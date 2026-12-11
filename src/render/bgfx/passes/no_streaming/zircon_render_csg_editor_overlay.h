#pragma once

#include "zircon_render_csg_editor_pool.h"
#include "../../../../core/zircon_editor_modelling.h"

// CPU-built, capacity-bounded overlay geometry for the editor's selection and
// clipping previews. The pass mirrors these arrays into two dynamic buffers;
// no allocation, ImGui call or backend type exists here, so clipping geometry
// and edge cases are headless-testable.
#define zircon_DEF_RENDER_CSG_EDITOR_OVERLAY_MAX_VERTICES 32768
#define zircon_DEF_RENDER_CSG_EDITOR_OVERLAY_MAX_INDICES 49152

struct zircon_csg_editor_overlay_geometry_t
{
	KUN_KOTEK static_vector_t<zircon_model_static_vertex_t,
		zircon_DEF_RENDER_CSG_EDITOR_OVERLAY_MAX_VERTICES>
		m_vertices;
	KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
		zircon_DEF_RENDER_CSG_EDITOR_OVERLAY_MAX_INDICES>
		m_indices;

	void clear(void) noexcept
	{
		m_vertices.clear();
		m_indices.clear();
	}

	bool append_triangle(const float first[3], const float second[3],
		const float third[3]) noexcept
	{
		if (m_vertices.size() + 3 > m_vertices.capacity() ||
			m_indices.size() + 3 > m_indices.capacity())
		{
			return false;
		}

		const float* points[3] = {first, second, third};
		for (KUN_KOTEK uint8_t index = 0; index < 3; ++index)
		{
			zircon_model_static_vertex_t vertex{};
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			{
				vertex.m_position[axis] = points[index][axis];
				vertex.m_normal[axis] = 0.0f;
			}
			vertex.m_normal[1] = 1.0f;
			vertex.m_color_abgr = 0xffffffffu;
			m_indices.push_back(static_cast<KUN_KOTEK uint32_t>(m_vertices.size()));
			m_vertices.push_back(vertex);
		}
		return true;
	}

	bool append_ribbon(const float first[3], const float second[3],
		const float view_direction[3], float half_width) noexcept
	{
		float direction[3] = {second[0] - first[0], second[1] - first[1],
			second[2] - first[2]};
		float side[3] = {direction[1] * view_direction[2] -
				direction[2] * view_direction[1],
			direction[2] * view_direction[0] - direction[0] * view_direction[2],
			direction[0] * view_direction[1] - direction[1] * view_direction[0]};
		const float length_squared = side[0] * side[0] + side[1] * side[1] +
			side[2] * side[2];

		if (length_squared < 1e-12f || half_width <= 0.0f)
			return false;

		const float scale = half_width / KUN_KOTEK KUN_KTK sqrt(length_squared);
		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			side[axis] *= scale;

		const float a[3] = {first[0] - side[0], first[1] - side[1],
			first[2] - side[2]};
		const float b[3] = {second[0] - side[0], second[1] - side[1],
			second[2] - side[2]};
		const float c[3] = {second[0] + side[0], second[1] + side[1],
			second[2] + side[2]};
		const float d[3] = {first[0] + side[0], first[1] + side[1],
			first[2] + side[2]};
		return append_triangle(a, b, c) && append_triangle(a, c, d);
	}

	bool append_square(const float center[3], const float right[3],
		const float up[3], float half_extent) noexcept
	{
		float corners[4][3];
		for (KUN_KOTEK uint8_t corner = 0; corner < 4; ++corner)
		{
			const float right_sign = (corner == 0 || corner == 3) ? -1.0f : 1.0f;
			const float up_sign = corner < 2 ? -1.0f : 1.0f;
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			{
				corners[corner][axis] = center[axis] +
					right[axis] * right_sign * half_extent +
					up[axis] * up_sign * half_extent;
			}
		}
		return append_triangle(corners[0], corners[1], corners[2]) &&
			append_triangle(corners[0], corners[2], corners[3]);
	}

	bool append_plane(const float normal[3], const float point[3],
		float extent) noexcept
	{
		float axis[3] = {0.0f, 0.0f, 0.0f};
		const float absolute[3] = {
			KUN_KOTEK KUN_KTK fabs(normal[0]), KUN_KOTEK KUN_KTK fabs(normal[1]), KUN_KOTEK KUN_KTK fabs(normal[2])};
		KUN_KOTEK uint8_t minimum = 0;
		if (absolute[1] <= absolute[0] && absolute[1] <= absolute[2]) minimum = 1;
		else if (absolute[2] <= absolute[0] && absolute[2] <= absolute[1]) minimum = 2;
		axis[minimum] = 1.0f;

		float tangent[3] = {normal[1] * axis[2] - normal[2] * axis[1],
			normal[2] * axis[0] - normal[0] * axis[2],
			normal[0] * axis[1] - normal[1] * axis[0]};
		float length_squared = tangent[0] * tangent[0] + tangent[1] * tangent[1] +
			tangent[2] * tangent[2];
		if (length_squared < 1e-12f || extent <= 0.0f)
			return false;

		const float inverse_length = 1.0f / KUN_KOTEK KUN_KTK sqrt(length_squared);
		for (KUN_KOTEK uint8_t axis_index = 0; axis_index < 3; ++axis_index)
			tangent[axis_index] *= inverse_length * extent;

		float bitangent[3] = {normal[1] * tangent[2] - normal[2] * tangent[1],
			normal[2] * tangent[0] - normal[0] * tangent[2],
			normal[0] * tangent[1] - normal[1] * tangent[0]};
		float corners[4][3];
		for (KUN_KOTEK uint8_t corner = 0; corner < 4; ++corner)
		{
			const float tangent_sign = (corner == 0 || corner == 3) ? -1.0f : 1.0f;
			const float bitangent_sign = corner < 2 ? -1.0f : 1.0f;
			for (KUN_KOTEK uint8_t axis_index = 0; axis_index < 3; ++axis_index)
			{
				corners[corner][axis_index] = point[axis_index] +
					tangent[axis_index] * tangent_sign +
					bitangent[axis_index] * bitangent_sign;
			}
		}
		return append_triangle(corners[0], corners[1], corners[2]) &&
			append_triangle(corners[0], corners[2], corners[3]);
	}

	bool append_triangle_side(const float first[3], const float second[3],
		const float third[3], const zircon_editor_modelling_state_t& state,
		bool positive_side) noexcept
	{
		const float* input[3] = {first, second, third};
		float polygon[6][3];
		KUN_KOTEK uint8_t output_count = 0;

		for (KUN_KOTEK uint8_t index = 0; index < 3; ++index)
		{
			const float* current = input[index];
			const float* next = input[(index + 1) % 3];
			const float current_distance = zircon_editor_clip_signed_distance(
				state, current);
			const float next_distance = zircon_editor_clip_signed_distance(state, next);
			const bool current_inside = positive_side
				? current_distance >= 0.0f
				: current_distance <= 0.0f;
			const bool next_inside = positive_side
				? next_distance >= 0.0f
				: next_distance <= 0.0f;

			if (current_inside)
			{
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
					polygon[output_count][axis] = current[axis];
				++output_count;
			}

			if (current_inside != next_inside)
			{
				const float denominator = current_distance - next_distance;
				if (KUN_KOTEK KUN_KTK fabs(denominator) < 1e-12f)
					continue;
				const float fraction = current_distance / denominator;
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					polygon[output_count][axis] = current[axis] +
						(next[axis] - current[axis]) * fraction;
				}
				++output_count;
			}
		}

		if (output_count < 3)
			return false;

		for (KUN_KOTEK uint8_t index = 1; index + 1 < output_count; ++index)
		{
			if (append_triangle(polygon[0], polygon[index], polygon[index + 1]) ==
				false)
			{
				return false;
			}
		}
		return true;
	}
};
