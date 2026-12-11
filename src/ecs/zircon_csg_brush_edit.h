#pragma once

#include "zircon_csg_evaluate.h"

// Bounded convex-brush editing used by the editor's mesh tools. Operations
// edit the PLANE SET and rebuild exact polygon topology; they do not fake a
// preview by scaling a primitive or by adding an unrelated cube. A clip adds
// the cutting plane (and therefore its cap), a face extrude offsets that
// face's plane, and an edge bevel adds a chamfer plane. Every result remains
// a closed convex brush that the existing evaluator/bake can consume.
namespace zircon_csg_detail
{
	inline double zircon_csg_edit_dot3(
		const double left[3], const double right[3]) noexcept
	{
		return left[0] * right[0] + left[1] * right[1] + left[2] * right[2];
	}

	inline void zircon_csg_edit_cross3(
		const double left[3], const double right[3], double out[3]) noexcept
	{
		out[0] = left[1] * right[2] - left[2] * right[1];
		out[1] = left[2] * right[0] - left[0] * right[2];
		out[2] = left[0] * right[1] - left[1] * right[0];
	}

	inline bool zircon_csg_edit_normalize3(double io[3]) noexcept
	{
		const double length_squared = zircon_csg_edit_dot3(io, io);
		if (length_squared < 1e-16 || KUN_KOTEK KUN_KTK isfinite(length_squared) == false)
			return false;
		const double inverse_length = 1.0 / KUN_KOTEK KUN_KTK sqrt(length_squared);
		io[0] *= inverse_length;
		io[1] *= inverse_length;
		io[2] *= inverse_length;
		return true;
	}
}

template <typename Scalar>
inline bool zircon_csg_rebuild_brush_from_planes(
	const zircon_csg_plane_t<Scalar>* p_planes, KUN_KOTEK uint32_t plane_count,
	KUN_KOTEK uint16_t material_id,
	zircon_csg_brush_t<Scalar>& out_brush) noexcept
{
	using traits_t = zircon_csg_scalar_traits<Scalar>;

	if (p_planes == nullptr || plane_count < 4 ||
		plane_count > ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH)
	{
		return false;
	}

	out_brush.m_planes.clear();
	out_brush.m_vertices.clear();
	out_brush.m_faces.clear();
	out_brush.m_material_id = material_id;

	for (KUN_KOTEK uint32_t index = 0; index < plane_count; ++index)
		out_brush.m_planes.push_back(p_planes[index]);

	// Triple-plane intersections produce every candidate corner. The inside
	// test rejects points outside the convex intersection; a small weld pass
	// deduplicates vertices shared by more than three planes.
	for (KUN_KOTEK uint32_t first = 0; first < plane_count; ++first)
	{
		for (KUN_KOTEK uint32_t second = first + 1; second < plane_count; ++second)
		{
			for (KUN_KOTEK uint32_t third = second + 1; third < plane_count; ++third)
			{
				const KUN_KOTEK uint32_t plane_indices[3] = {first, second, third};
				double normals[3][3];
				double distances[3];

				for (KUN_KOTEK uint8_t index = 0; index < 3; ++index)
				{
					const auto& plane = p_planes[plane_indices[index]];
					for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
					{
						normals[index][axis] =
							traits_t::to_double(plane.m_normal.m[axis]);
					}
					distances[index] = traits_t::to_double(plane.m_dist);
				}

				double cross_second_third[3];
				double cross_third_first[3];
				double cross_first_second[3];
				zircon_csg_detail::zircon_csg_edit_cross3(
					normals[1], normals[2], cross_second_third);
				zircon_csg_detail::zircon_csg_edit_cross3(
					normals[2], normals[0], cross_third_first);
				zircon_csg_detail::zircon_csg_edit_cross3(
					normals[0], normals[1], cross_first_second);

				const double determinant = zircon_csg_detail::zircon_csg_edit_dot3(
					normals[0], cross_second_third);

				if (KUN_KOTEK KUN_KTK fabs(determinant) < 1e-8)
					continue;

				double point[3] = {0.0, 0.0, 0.0};
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					point[axis] = (cross_second_third[axis] * distances[0] +
						cross_third_first[axis] * distances[1] +
						cross_first_second[axis] * distances[2]) /
						determinant;
				}

				bool is_inside = KUN_KOTEK KUN_KTK isfinite(point[0]) &&
					KUN_KOTEK KUN_KTK isfinite(point[1]) && KUN_KOTEK KUN_KTK isfinite(point[2]);

				for (KUN_KOTEK uint32_t plane_index = 0;
					 is_inside && plane_index < plane_count; ++plane_index)
				{
					const auto& plane = p_planes[plane_index];
					const double distance =
						traits_t::to_double(plane.m_normal.m[0]) * point[0] +
						traits_t::to_double(plane.m_normal.m[1]) * point[1] +
						traits_t::to_double(plane.m_normal.m[2]) * point[2] -
						traits_t::to_double(plane.m_dist);
					is_inside = distance <= 1e-5;
				}

				if (is_inside == false)
					continue;

				bool is_duplicate = false;
				for (const auto& existing : out_brush.m_vertices)
				{
					const double dx = traits_t::to_double(existing.m[0]) - point[0];
					const double dy = traits_t::to_double(existing.m[1]) - point[1];
					const double dz = traits_t::to_double(existing.m[2]) - point[2];
					if (dx * dx + dy * dy + dz * dz <= 1e-10)
					{
						is_duplicate = true;
						break;
					}
				}

				if (is_duplicate == false &&
					out_brush.m_vertices.size() < out_brush.m_vertices.capacity())
				{
					out_brush.m_vertices.push_back(zircon_csg_make_vec3(
						traits_t::from_double(point[0]),
						traits_t::from_double(point[1]),
						traits_t::from_double(point[2])));
				}
			}
		}
	}

	if (out_brush.m_vertices.size() < 4)
		return false;

	for (KUN_KOTEK uint32_t plane_index = 0; plane_index < plane_count;
		 ++plane_index)
	{
		const auto& plane = p_planes[plane_index];
		double normal[3] = {traits_t::to_double(plane.m_normal.m[0]),
			traits_t::to_double(plane.m_normal.m[1]),
			traits_t::to_double(plane.m_normal.m[2])};
		const double plane_distance = traits_t::to_double(plane.m_dist);

		KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
			ZIRCON_DEF_CSG_MAX_VERTICES_PER_BRUSH>
			ring;
		double centroid[3] = {0.0, 0.0, 0.0};

		for (KUN_KOTEK uint32_t vertex_index = 0;
			 vertex_index < out_brush.m_vertices.size(); ++vertex_index)
		{
			const auto& vertex = out_brush.m_vertices[vertex_index];
			const double distance = normal[0] * traits_t::to_double(vertex.m[0]) +
				normal[1] * traits_t::to_double(vertex.m[1]) +
				normal[2] * traits_t::to_double(vertex.m[2]) - plane_distance;

			if (KUN_KOTEK KUN_KTK fabs(distance) <= 1e-4)
			{
				ring.push_back(vertex_index);
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
					centroid[axis] += traits_t::to_double(vertex.m[axis]);
			}
		}

		if (ring.size() < 3)
			continue;

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			centroid[axis] /= static_cast<double>(ring.size());

		// A stable basis and a small insertion sort avoid KUN_KOTEK KUN_KTK sort and any
		// allocator. Brush rings are small and deterministic.
		KUN_KOTEK uint8_t basis_axis = 0;
		if (KUN_KOTEK KUN_KTK fabs(normal[1]) <= KUN_KOTEK KUN_KTK fabs(normal[0]) &&
			KUN_KOTEK KUN_KTK fabs(normal[1]) <= KUN_KOTEK KUN_KTK fabs(normal[2]))
		{
			basis_axis = 1;
		}
		else if (KUN_KOTEK KUN_KTK fabs(normal[2]) <= KUN_KOTEK KUN_KTK fabs(normal[0]) &&
			KUN_KOTEK KUN_KTK fabs(normal[2]) <= KUN_KOTEK KUN_KTK fabs(normal[1]))
		{
			basis_axis = 2;
		}

		double axis[3] = {0.0, 0.0, 0.0};
		axis[basis_axis] = 1.0;
		double tangent[3];
		double bitangent[3];
		zircon_csg_detail::zircon_csg_edit_cross3(normal, axis, tangent);

		if (zircon_csg_detail::zircon_csg_edit_normalize3(tangent) == false)
			continue;

		zircon_csg_detail::zircon_csg_edit_cross3(normal, tangent, bitangent);
		zircon_csg_detail::zircon_csg_edit_normalize3(bitangent);

		double angles[ZIRCON_DEF_CSG_MAX_VERTICES_PER_BRUSH]{};
		for (KUN_KOTEK uint32_t ring_index = 0; ring_index < ring.size(); ++ring_index)
		{
			const auto& vertex = out_brush.m_vertices[ring[ring_index]];
			const double delta[3] = {
				traits_t::to_double(vertex.m[0]) - centroid[0],
				traits_t::to_double(vertex.m[1]) - centroid[1],
				traits_t::to_double(vertex.m[2]) - centroid[2]};
			angles[ring_index] = KUN_KOTEK KUN_KTK atan2(
				zircon_csg_detail::zircon_csg_edit_dot3(delta, bitangent),
				zircon_csg_detail::zircon_csg_edit_dot3(delta, tangent));
		}

		for (KUN_KOTEK uint32_t index = 1; index < ring.size(); ++index)
		{
			const KUN_KOTEK uint32_t vertex_id = ring[index];
			const double angle = angles[index];
			KUN_KOTEK uint32_t insertion = index;

			while (insertion > 0 && angles[insertion - 1] > angle)
			{
				ring[insertion] = ring[insertion - 1];
				angles[insertion] = angles[insertion - 1];
				--insertion;
			}

			ring[insertion] = vertex_id;
			angles[insertion] = angle;
		}

		// Newell's normal makes the winding contract explicit: front faces
		// point OUT of the solid, like every pristine brush.
		double ring_normal[3] = {0.0, 0.0, 0.0};
		for (KUN_KOTEK uint32_t index = 0; index < ring.size(); ++index)
		{
			const auto& current = out_brush.m_vertices[ring[index]];
			const auto& next = out_brush.m_vertices[ring[(index + 1) % ring.size()]];
			const double cx = traits_t::to_double(current.m[0]);
			const double cy = traits_t::to_double(current.m[1]);
			const double cz = traits_t::to_double(current.m[2]);
			const double nx = traits_t::to_double(next.m[0]);
			const double ny = traits_t::to_double(next.m[1]);
			const double nz = traits_t::to_double(next.m[2]);
			ring_normal[0] += (cy - ny) * (cz + nz);
			ring_normal[1] += (cz - nz) * (cx + nx);
			ring_normal[2] += (cx - nx) * (cy + ny);
		}

		if (zircon_csg_detail::zircon_csg_edit_dot3(ring_normal, normal) < 0.0)
		{
			for (KUN_KOTEK uint32_t index = 0; index < ring.size() / 2; ++index)
			{
				const KUN_KOTEK uint32_t temporary = ring[index];
				ring[index] = ring[ring.size() - 1 - index];
				ring[ring.size() - 1 - index] = temporary;
			}
		}

		if (out_brush.m_faces.size() >= out_brush.m_faces.capacity() ||
			out_brush.m_vertices.size() + ring.size() >
				out_brush.m_vertices.capacity())
		{
			return false;
		}

		const KUN_KOTEK uint16_t vertex_start =
			static_cast<KUN_KOTEK uint16_t>(out_brush.m_vertices.size());
		for (KUN_KOTEK uint32_t vertex_id : ring)
			out_brush.m_vertices.push_back(out_brush.m_vertices[vertex_id]);

		out_brush.m_faces.push_back(zircon_csg_face_t{vertex_start,
			static_cast<KUN_KOTEK uint8_t>(ring.size()),
			static_cast<KUN_KOTEK uint8_t>(plane_index)});
	}

	return out_brush.m_faces.size() >= 4;
}

template <typename Scalar>
inline bool zircon_csg_clip_brush(const zircon_csg_brush_t<Scalar>& source,
	const double normal[3], const double point[3], bool keep_positive,
	zircon_csg_brush_t<Scalar>& out_brush) noexcept
{
	if (source.m_planes.size() >= source.m_planes.capacity() ||
		source.m_faces.empty())
	{
		return false;
	}

	double clip_normal[3] = {normal[0], normal[1], normal[2]};
	if (zircon_csg_detail::zircon_csg_edit_normalize3(clip_normal) == false)
		return false;

	if (keep_positive)
	{
		clip_normal[0] = -clip_normal[0];
		clip_normal[1] = -clip_normal[1];
		clip_normal[2] = -clip_normal[2];
	}

	using traits_t = zircon_csg_scalar_traits<Scalar>;
	zircon_csg_plane_t<Scalar> clip_plane;
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
	{
		clip_plane.m_normal.m[axis] = traits_t::from_double(clip_normal[axis]);
	}
	clip_plane.m_dist = traits_t::from_double(
		clip_normal[0] * point[0] + clip_normal[1] * point[1] +
		clip_normal[2] * point[2]);

	zircon_csg_plane_t<Scalar> planes[ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH];
	for (const auto& plane : source.m_planes)
		planes[&plane - source.m_planes.data()] = plane;
	planes[source.m_planes.size()] = clip_plane;

	return zircon_csg_rebuild_brush_from_planes(planes,
		source.m_planes.size() + 1, source.m_material_id, out_brush);
}

template <typename Scalar>
inline bool zircon_csg_extrude_brush_face(
	const zircon_csg_brush_t<Scalar>& source, KUN_KOTEK uint32_t face_index,
	double distance, zircon_csg_brush_t<Scalar>& out_brush) noexcept
{
	using traits_t = zircon_csg_scalar_traits<Scalar>;

	if (face_index >= source.m_faces.size() || distance == 0.0 ||
		KUN_KOTEK KUN_KTK isfinite(distance) == false)
	{
		return false;
	}

	zircon_csg_plane_t<Scalar> planes[ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH];
	for (KUN_KOTEK uint32_t index = 0; index < source.m_planes.size(); ++index)
		planes[index] = source.m_planes[index];

	const KUN_KOTEK uint8_t plane_index =
		source.m_faces[face_index].m_plane_index;
	auto& plane = planes[plane_index];
	plane.m_dist = traits_t::from_double(
		traits_t::to_double(plane.m_dist) + distance);

	return zircon_csg_rebuild_brush_from_planes(planes,
		source.m_planes.size(), source.m_material_id, out_brush);
}

template <typename Scalar>
inline bool zircon_csg_bevel_brush_edge(
	const zircon_csg_brush_t<Scalar>& source, KUN_KOTEK uint32_t edge_index,
	double width, zircon_csg_brush_t<Scalar>& out_brush) noexcept
{
	using traits_t = zircon_csg_scalar_traits<Scalar>;

	if (width <= 0.0 || KUN_KOTEK KUN_KTK isfinite(width) == false ||
		source.m_planes.size() >= source.m_planes.capacity())
	{
		return false;
	}

	KUN_KOTEK uint32_t current_edge = 0;
	bool found = false;
	double midpoint[3] = {0.0, 0.0, 0.0};
	double normal[3] = {0.0, 0.0, 0.0};

	for (KUN_KOTEK uint32_t face_index = 0;
		 face_index < source.m_faces.size() && found == false; ++face_index)
	{
		const auto& face = source.m_faces[face_index];
		if (edge_index >= current_edge + face.m_vertex_count)
		{
			current_edge += face.m_vertex_count;
			continue;
		}

		const KUN_KOTEK uint32_t local_edge = edge_index - current_edge;
		const auto& first = source.m_vertices[face.m_vertex_start + local_edge];
		const auto& second = source.m_vertices[
			face.m_vertex_start + (local_edge + 1) % face.m_vertex_count];
		const auto& first_plane = source.m_planes[face.m_plane_index];

		for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		{
			midpoint[axis] = (traits_t::to_double(first.m[axis]) +
				traits_t::to_double(second.m[axis])) * 0.5;
			normal[axis] = traits_t::to_double(first_plane.m_normal.m[axis]);
		}

		// Find the adjacent face sharing both endpoints (order-independent).
		for (KUN_KOTEK uint32_t other_index = 0;
			 other_index < source.m_faces.size(); ++other_index)
		{
			if (other_index == face_index)
				continue;

			const auto& other = source.m_faces[other_index];
			bool has_first = false;
			bool has_second = false;

			for (KUN_KOTEK uint8_t index = 0; index < other.m_vertex_count; ++index)
			{
				const auto& vertex = source.m_vertices[other.m_vertex_start + index];
				bool same_first = true;
				bool same_second = true;
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					const double coordinate = traits_t::to_double(vertex.m[axis]);
					same_first &= KUN_KOTEK KUN_KTK fabs(coordinate -
						traits_t::to_double(first.m[axis])) <= 1e-4;
					same_second &= KUN_KOTEK KUN_KTK fabs(coordinate -
						traits_t::to_double(second.m[axis])) <= 1e-4;
				}
				has_first |= same_first;
				has_second |= same_second;
			}

			if (has_first && has_second)
			{
				const auto& other_plane = source.m_planes[other.m_plane_index];
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					normal[axis] +=
						traits_t::to_double(other_plane.m_normal.m[axis]);
				}
				found = true;
				break;
			}
		}
		break;
	}

	if (found == false ||
		zircon_csg_detail::zircon_csg_edit_normalize3(normal) == false)
	{
		return false;
	}

	zircon_csg_plane_t<Scalar> planes[ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH];
	for (KUN_KOTEK uint32_t index = 0; index < source.m_planes.size(); ++index)
		planes[index] = source.m_planes[index];

	auto& bevel = planes[source.m_planes.size()];
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		bevel.m_normal.m[axis] = traits_t::from_double(normal[axis]);
	bevel.m_dist = traits_t::from_double(
		zircon_csg_detail::zircon_csg_edit_dot3(normal, midpoint) - width);

	return zircon_csg_rebuild_brush_from_planes(planes,
		source.m_planes.size() + 1, source.m_material_id, out_brush);
}

// Convex bridge of two existing face rings. The result is the closed hull
// of those rings, not an open-mesh tunnel: this is the honest operation the
// current convex-brush representation can support. Supporting planes are
// enumerated from unique input points, then the shared exact ring builder
// reconstructs topology. Inputs above the named cap are rejected, never
// truncated into a different shape.
template <typename Scalar>
inline bool zircon_csg_bridge_faces(const zircon_csg_brush_t<Scalar>& source,
	KUN_KOTEK uint32_t face_index_a, KUN_KOTEK uint32_t face_index_b,
	zircon_csg_brush_t<Scalar>& out_brush) noexcept
{
	using traits_t = zircon_csg_scalar_traits<Scalar>;
	if (face_index_a == face_index_b ||
		face_index_a >= source.m_faces.size() ||
		face_index_b >= source.m_faces.size())
	{
		return false;
	}

	double points[ZIRCON_DEF_CSG_MAX_BRIDGE_INPUT_VERTICES][3];
	KUN_KOTEK uint32_t point_count = 0;
	const KUN_KOTEK uint32_t face_indices[2] = {face_index_a, face_index_b};

	for (KUN_KOTEK uint8_t selection = 0; selection < 2; ++selection)
	{
		const auto& face = source.m_faces[face_indices[selection]];
		if (face.m_vertex_count < 3 ||
			face.m_plane_index >= source.m_planes.size() ||
			face.m_vertex_start + face.m_vertex_count > source.m_vertices.size())
		{
			return false;
		}

		const auto& plane = source.m_planes[face.m_plane_index];
		for (KUN_KOTEK uint8_t ring_index = 0; ring_index < face.m_vertex_count;
			 ++ring_index)
		{
			const auto& vertex =
				source.m_vertices[face.m_vertex_start + ring_index];
			double point[3];
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				point[axis] = traits_t::to_double(vertex.m[axis]);

			const double plane_distance =
				traits_t::to_double(plane.m_normal.m[0]) * point[0] +
				traits_t::to_double(plane.m_normal.m[1]) * point[1] +
				traits_t::to_double(plane.m_normal.m[2]) * point[2] -
				traits_t::to_double(plane.m_dist);
			if (KUN_KOTEK KUN_KTK fabs(plane_distance) > 1e-3)
				return false;

			bool is_duplicate = false;
			for (KUN_KOTEK uint32_t index = 0; index < point_count; ++index)
			{
				const double dx = points[index][0] - point[0];
				const double dy = points[index][1] - point[1];
				const double dz = points[index][2] - point[2];
				if (dx * dx + dy * dy + dz * dz <= 1e-10)
				{
					is_duplicate = true;
					break;
				}
			}

			if (is_duplicate)
				continue;
			if (point_count >= ZIRCON_DEF_CSG_MAX_BRIDGE_INPUT_VERTICES)
				return false;
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				points[point_count][axis] = point[axis];
			++point_count;
		}
	}

	if (point_count < 4)
		return false;

	zircon_csg_plane_t<Scalar> planes[ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH];
	KUN_KOTEK uint32_t plane_count = 0;

	for (KUN_KOTEK uint32_t first = 0; first < point_count; ++first)
	{
		for (KUN_KOTEK uint32_t second = first + 1; second < point_count; ++second)
		{
			for (KUN_KOTEK uint32_t third = second + 1; third < point_count; ++third)
			{
				double edge_a[3];
				double edge_b[3];
				double normal[3];
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					edge_a[axis] = points[second][axis] - points[first][axis];
					edge_b[axis] = points[third][axis] - points[first][axis];
				}
				zircon_csg_detail::zircon_csg_edit_cross3(edge_a, edge_b, normal);
				if (zircon_csg_detail::zircon_csg_edit_normalize3(normal) == false)
					continue;

				double distance = zircon_csg_detail::zircon_csg_edit_dot3(
					normal, points[first]);
				bool has_positive = false;
				bool has_negative = false;
				for (KUN_KOTEK uint32_t index = 0; index < point_count; ++index)
				{
					const double signed_distance =
						zircon_csg_detail::zircon_csg_edit_dot3(
							normal, points[index]) - distance;
					has_positive |= signed_distance > 1e-7;
					has_negative |= signed_distance < -1e-7;
					if (has_positive && has_negative)
						break;
				}

				// a supporting plane keeps every point on its negative side
				if ((has_positive && has_negative) ||
					(!has_positive && !has_negative))
				{
					continue;
				}
				if (has_positive)
				{
					for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
						normal[axis] = -normal[axis];
					distance = -distance;
				}

				bool is_duplicate = false;
				for (KUN_KOTEK uint32_t index = 0; index < plane_count; ++index)
				{
					double existing_normal[3];
					for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
					{
						existing_normal[axis] = traits_t::to_double(
							planes[index].m_normal.m[axis]);
					}
					const double alignment = zircon_csg_detail::
						zircon_csg_edit_dot3(existing_normal, normal);
					if (alignment > 0.9999 &&
						KUN_KOTEK KUN_KTK fabs(traits_t::to_double(planes[index].m_dist) -
							distance) <= 1e-4)
					{
						is_duplicate = true;
						break;
					}
				}

				if (is_duplicate)
					continue;
				if (plane_count >= ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH)
					return false;
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
					planes[plane_count].m_normal.m[axis] =
						traits_t::from_double(normal[axis]);
				planes[plane_count].m_dist = traits_t::from_double(distance);
				++plane_count;
			}
		}
	}

	return zircon_csg_rebuild_brush_from_planes(
		planes, plane_count, source.m_material_id, out_brush);
}

// Move every boundary plane inward by the requested wall thickness. The
// resulting closed brush is meant to be INSTALLED AS A SUBTRACTIVE primitive;
// unioning it would fill rather than hollow. Excessive thickness or a
// degenerate result is rejected by the same exact plane-rebuild contract.
template <typename Scalar>
inline bool zircon_csg_make_inset_brush(const zircon_csg_brush_t<Scalar>& source,
	double wall_thickness, zircon_csg_brush_t<Scalar>& out_brush) noexcept
{
	using traits_t = zircon_csg_scalar_traits<Scalar>;
	if (wall_thickness <= 0.0 || KUN_KOTEK KUN_KTK isfinite(wall_thickness) == false ||
		source.m_planes.size() < 4 || source.m_faces.empty())
	{
		return false;
	}

	zircon_csg_plane_t<Scalar> planes[ZIRCON_DEF_CSG_MAX_PLANES_PER_BRUSH];
	for (KUN_KOTEK uint32_t index = 0; index < source.m_planes.size(); ++index)
	{
		planes[index] = source.m_planes[index];
		planes[index].m_dist = traits_t::from_double(
			traits_t::to_double(planes[index].m_dist) - wall_thickness);
	}

	return zircon_csg_rebuild_brush_from_planes(planes,
		source.m_planes.size(), source.m_material_id, out_brush);
}

template <typename Scalar>
inline double zircon_csg_brush_signed_volume(
	const zircon_csg_brush_t<Scalar>& brush) noexcept
{
	using traits_t = zircon_csg_scalar_traits<Scalar>;
	double volume = 0.0;

	for (const auto& face : brush.m_faces)
	{
		const auto& origin = brush.m_vertices[face.m_vertex_start];
		for (KUN_KOTEK uint8_t index = 1; index + 1 < face.m_vertex_count; ++index)
		{
			const auto& second = brush.m_vertices[face.m_vertex_start + index];
			const auto& third = brush.m_vertices[face.m_vertex_start + index + 1];
			const double a[3] = {traits_t::to_double(origin.m[0]),
				traits_t::to_double(origin.m[1]), traits_t::to_double(origin.m[2])};
			const double b[3] = {traits_t::to_double(second.m[0]),
				traits_t::to_double(second.m[1]), traits_t::to_double(second.m[2])};
			const double c[3] = {traits_t::to_double(third.m[0]),
				traits_t::to_double(third.m[1]), traits_t::to_double(third.m[2])};
			double cross[3];
			zircon_csg_detail::zircon_csg_edit_cross3(b, c, cross);
			volume += zircon_csg_detail::zircon_csg_edit_dot3(a, cross);
		}
	}

	return volume / 6.0;
}
