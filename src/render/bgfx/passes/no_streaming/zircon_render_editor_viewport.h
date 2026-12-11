#pragma once

#include "../../../../core/zircon_editor_modelling.h"

// bgfx-side viewport helpers. The backend-free state and rectangle/layout
// proofs live in zircon.core; this header only builds the cameras and applies
// the resolved view to bgfx. All editor passes use queue-major view ids, so
// their submits retain the render-graph pass order in single AND quad modes.
inline void zircon_render_editor_build_orthographic_view_projection(
	eZirconEditorViewportKind kind, float extent, float aspect_ratio,
	bool homogeneous_depth, float* p_out_view,
	float* p_out_projection) noexcept
{
	const float safe_extent = extent > 0.001f ? extent : 16.0f;
	const float distance = safe_extent * 1.5f;
	float eye[3] = {distance, distance * 0.5f, distance};
	float up[3] = {0.0f, 1.0f, 0.0f};

	switch (kind)
	{
	case eZirconEditorViewportKind::kTop:
		eye[0] = 0.0f; eye[1] = distance; eye[2] = 0.0f;
		up[1] = 0.0f; up[2] = -1.0f;
		break;
	case eZirconEditorViewportKind::kBottom:
		eye[0] = 0.0f; eye[1] = -distance; eye[2] = 0.0f;
		up[1] = 0.0f; up[2] = 1.0f;
		break;
	case eZirconEditorViewportKind::kFront:
		eye[0] = 0.0f; eye[1] = 0.0f; eye[2] = -distance;
		break;
	case eZirconEditorViewportKind::kBack:
		eye[0] = 0.0f; eye[1] = 0.0f; eye[2] = distance;
		up[0] = 0.0f; up[1] = 1.0f; up[2] = 0.0f;
		break;
	case eZirconEditorViewportKind::kLeft:
		eye[0] = -distance; eye[1] = 0.0f; eye[2] = 0.0f;
		break;
	case eZirconEditorViewportKind::kRight:
		eye[0] = distance; eye[1] = 0.0f; eye[2] = 0.0f;
		break;
	default:
		break;
	}

	bx::mtxLookAt(p_out_view, bx::Vec3(eye[0], eye[1], eye[2]),
		bx::Vec3(0.0f, 0.0f, 0.0f), bx::Vec3(up[0], up[1], up[2]));
	bx::mtxOrtho(p_out_projection,
		-safe_extent * aspect_ratio, safe_extent * aspect_ratio,
		-safe_extent, safe_extent, 0.01f, distance * 3.0f, 0.0f,
		homogeneous_depth);
}

// bx::mtxLookAt defaults to Left handedness: its third basis is camera
// forward (at - eye), not backwards. Matrices are column-major for the
// shader's mul(matrix, vector), so each world-space basis is strided by four.
inline void zircon_render_editor_view_basis(const float* p_view,
	float* p_out_right, float* p_out_up, float* p_out_forward) noexcept
{
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
	{
		p_out_right[axis] = p_view[axis * 4];
		p_out_up[axis] = p_view[axis * 4 + 1];
		p_out_forward[axis] = p_view[axis * 4 + 2];
	}
}

inline bool zircon_render_editor_resolve_view_projection(
	const zircon_editor_modelling_state_t& state,
	KUN_KOTEK uint8_t viewport_index, KUN_KOTEK uint16_t viewport_width,
	KUN_KOTEK uint16_t viewport_height, const float perspective_view[16],
	const float perspective_projection[16], float* p_out_view,
	float* p_out_projection, bool homogeneous_depth) noexcept
{
	if (viewport_width == 0 || viewport_height == 0 ||
		perspective_view == nullptr || perspective_projection == nullptr ||
		p_out_view == nullptr || p_out_projection == nullptr)
	{
		return false;
	}

	const eZirconEditorViewportKind kind =
		zircon_editor_viewport_kind(state, viewport_index);

	if (kind == eZirconEditorViewportKind::kPerspective)
	{
		for (KUN_KOTEK uint8_t element = 0; element < 16; ++element)
		{
			p_out_view[element] = perspective_view[element];
			p_out_projection[element] = perspective_projection[element];
		}
		return true;
	}

	const float aspect_ratio = static_cast<float>(viewport_width) /
		static_cast<float>(viewport_height);
	zircon_render_editor_build_orthographic_view_projection(kind,
		state.m_orthographic_extent, aspect_ratio, homogeneous_depth,
		p_out_view, p_out_projection);
	return true;
}

inline bool zircon_render_editor_set_view(
	KUN_KOTEK uint32_t pass_id_in_queue,
	const zircon_editor_modelling_state_t& state,
	KUN_KOTEK uint8_t viewport_index, KUN_KOTEK uint16_t window_width,
	KUN_KOTEK uint16_t window_height, const float* p_view,
	const float* p_projection, const char* p_name) noexcept
{
	KUN_KOTEK uint16_t x = 0;
	KUN_KOTEK uint16_t y = 0;
	KUN_KOTEK uint16_t width = 0;
	KUN_KOTEK uint16_t height = 0;

	if (zircon_editor_viewport_rect(state, viewport_index, window_width,
			window_height, x, y, width, height) == false)
	{
		return false;
	}

	const bgfx::ViewId view_id = static_cast<bgfx::ViewId>(
		zircon_editor_view_id(pass_id_in_queue, viewport_index));
	bgfx::setViewName(view_id, p_name);
	bgfx::setViewRect(view_id, x, y, width, height);
	bgfx::setViewTransform(view_id, p_view, p_projection);
	return true;
}
