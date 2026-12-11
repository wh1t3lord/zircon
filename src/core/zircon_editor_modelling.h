#pragma once

#include <cmath>

// Editor-only modelling/navigation state. The session owns exactly one POD
// instance; UI and render passes access it through the narrow ui-state
// interface (Z9). Every enum is byte-sized and every bounded view count is a
// named constant — no renderer or UI-backend types cross the boundary.
#define ZIRCON_DEF_EDITOR_VIEWPORT_COUNT 4
#define ZIRCON_DEF_EDITOR_TOOLBAR_HEIGHT_PIXELS 34.0f
#define ZIRCON_DEF_EDITOR_DEFAULT_GRID_SPACING_METERS 1.0f
#define ZIRCON_DEF_EDITOR_MIN_GRID_SPACING_METERS 0.001f
#define ZIRCON_DEF_EDITOR_DEFAULT_ORTHOGRAPHIC_EXTENT_METERS 16.0f

// queue-major view ids keep every viewport of pass N before every viewport of
// pass N+1; the imgui pass remains the last, full-screen view. The render
// backend casts this numeric id to its own view-id type.
inline KUN_KOTEK uint32_t zircon_editor_view_id(
	KUN_KOTEK uint32_t pass_id_in_queue, KUN_KOTEK uint8_t viewport_index) noexcept
{
	return pass_id_in_queue * ZIRCON_DEF_EDITOR_VIEWPORT_COUNT +
		(viewport_index < ZIRCON_DEF_EDITOR_VIEWPORT_COUNT ? viewport_index : 0);
}

enum class eZirconEditorToolRegime : KUN_KOTEK uint8_t
{
	kObject = 0,
	kCsg
};

enum class eZirconEditorSelectionMode : KUN_KOTEK uint8_t
{
	kObject = 0,
	kVertex,
	kEdge,
	kFace
};

enum class eZirconEditorViewportLayout : KUN_KOTEK uint8_t
{
	kSingle = 0,
	kQuad
};

enum class eZirconEditorViewportKind : KUN_KOTEK uint8_t
{
	kPerspective = 0,
	kTop,
	kBottom,
	kFront,
	kBack,
	kLeft,
	kRight,
	kCount
};

enum class eZirconEditorMeshOperation : KUN_KOTEK uint8_t
{
	kNone = 0,
	kExtrude,
	kBevel,
	kBridge,
	kClip,
	kDeleteFace,
	kCap,
	kHollow
};

struct zircon_editor_modelling_state_t
{
	KUN_KOTEK uint8_t m_regime{static_cast<KUN_KOTEK uint8_t>(
		eZirconEditorToolRegime::kObject)};
	KUN_KOTEK uint8_t m_selection_mode{static_cast<KUN_KOTEK uint8_t>(
		eZirconEditorSelectionMode::kObject)};
	KUN_KOTEK uint8_t m_viewport_layout{static_cast<KUN_KOTEK uint8_t>(
		eZirconEditorViewportLayout::kSingle)};
	KUN_KOTEK uint8_t m_active_viewport{static_cast<KUN_KOTEK uint8_t>(
		eZirconEditorViewportKind::kPerspective)};
	KUN_KOTEK uint8_t m_active_operation{static_cast<KUN_KOTEK uint8_t>(
		eZirconEditorMeshOperation::kNone)};
	KUN_KOTEK uint8_t m_clip_keep_side{0};
	bool m_is_snap_enabled{false};
	bool m_is_grid_visible{true};
	bool m_is_backface_visible{false};
	bool m_is_triangulation_visible{false};
	bool m_is_non_planar_visible{true};
	bool m_is_clip_active{false};
	bool m_is_operation_workspace_requested{false};
	float m_grid_spacing{ZIRCON_DEF_EDITOR_DEFAULT_GRID_SPACING_METERS};
	float m_orthographic_extent{
		ZIRCON_DEF_EDITOR_DEFAULT_ORTHOGRAPHIC_EXTENT_METERS};
	float m_operation_distance{1.0f};

	zircon_editor_modelling_state_t()
	{
		m_clip_normal[0] = 0.0f;
		m_clip_normal[1] = 1.0f;
		m_clip_normal[2] = 0.0f;
		m_clip_point[0] = 0.0f;
		m_clip_point[1] = 0.0f;
		m_clip_point[2] = 0.0f;
	}

	float m_clip_normal[3];
	float m_clip_point[3];
	KUN_KOTEK uint64_t m_selected_primitive_id{KUN_KOTEK KUN_KTK kInvalidECSEntity.id};
	KUN_KOTEK uint32_t m_selected_vertex{0};
	KUN_KOTEK uint32_t m_selected_edge{0};
	KUN_KOTEK uint32_t m_selected_face{0};
	KUN_KOTEK uint32_t m_selected_face_b{1};
};

inline KUN_KOTEK uint8_t zircon_editor_active_viewport_count(
	const zircon_editor_modelling_state_t& state) noexcept
{
	return state.m_viewport_layout ==
			static_cast<KUN_KOTEK uint8_t>(eZirconEditorViewportLayout::kQuad)
		? ZIRCON_DEF_EDITOR_VIEWPORT_COUNT
		: 1;
}

inline eZirconEditorViewportKind zircon_editor_viewport_kind(
	const zircon_editor_modelling_state_t& state,
	KUN_KOTEK uint8_t viewport_index) noexcept
{
	if (state.m_viewport_layout !=
		static_cast<KUN_KOTEK uint8_t>(eZirconEditorViewportLayout::kQuad))
	{
		return state.m_active_viewport <
				static_cast<KUN_KOTEK uint8_t>(eZirconEditorViewportKind::kCount)
			? static_cast<eZirconEditorViewportKind>(state.m_active_viewport)
			: eZirconEditorViewportKind::kPerspective;
	}

	const eZirconEditorViewportKind quad_kinds
		[ZIRCON_DEF_EDITOR_VIEWPORT_COUNT] = {
			eZirconEditorViewportKind::kPerspective,
			eZirconEditorViewportKind::kTop,
			eZirconEditorViewportKind::kFront,
			eZirconEditorViewportKind::kRight};

	return viewport_index < ZIRCON_DEF_EDITOR_VIEWPORT_COUNT
		? quad_kinds[viewport_index]
		: eZirconEditorViewportKind::kPerspective;
}

inline bool zircon_editor_viewport_rect(
	const zircon_editor_modelling_state_t& state,
	KUN_KOTEK uint8_t viewport_index, KUN_KOTEK uint16_t width,
	KUN_KOTEK uint16_t height, KUN_KOTEK uint16_t& out_x, KUN_KOTEK uint16_t& out_y,
	KUN_KOTEK uint16_t& out_width, KUN_KOTEK uint16_t& out_height) noexcept
{
	if (width == 0 || height == 0 ||
		viewport_index >= zircon_editor_active_viewport_count(state))
	{
		return false;
	}

	if (state.m_viewport_layout !=
		static_cast<KUN_KOTEK uint8_t>(eZirconEditorViewportLayout::kQuad))
	{
		out_x = 0;
		out_y = 0;
		out_width = width;
		out_height = height;
		return true;
	}

	const KUN_KOTEK uint16_t half_width = width / 2;
	const KUN_KOTEK uint16_t half_height = height / 2;
	out_x = (viewport_index & 1) ? half_width : 0;
	out_y = (viewport_index & 2) ? half_height : 0;
	out_width = (viewport_index & 1) ? width - half_width : half_width;
	out_height = (viewport_index & 2) ? height - half_height : half_height;
	return out_width != 0 && out_height != 0;
}

inline float zircon_editor_snap_value(float value, float step) noexcept
{
	if (step < ZIRCON_DEF_EDITOR_MIN_GRID_SPACING_METERS ||
		KUN_KOTEK KUN_KTK isfinite(value) == false)
	{
		return value;
	}

	return KUN_KOTEK KUN_KTK floor(value / step + 0.5f) * step;
}

inline float zircon_editor_clip_signed_distance(
	const zircon_editor_modelling_state_t& state,
	const float point[3]) noexcept
{
	return state.m_clip_normal[0] * (point[0] - state.m_clip_point[0]) +
		state.m_clip_normal[1] * (point[1] - state.m_clip_point[1]) +
		state.m_clip_normal[2] * (point[2] - state.m_clip_point[2]);
}

inline bool zircon_editor_plane_from_points(const float point_a[3],
	const float point_b[3], const float point_c[3], float out_normal[3],
	float out_distance[3]) noexcept
{
	const float edge_ab[3] = {point_b[0] - point_a[0],
		point_b[1] - point_a[1], point_b[2] - point_a[2]};
	const float edge_ac[3] = {point_c[0] - point_a[0],
		point_c[1] - point_a[1], point_c[2] - point_a[2]};

	out_normal[0] = edge_ab[1] * edge_ac[2] - edge_ab[2] * edge_ac[1];
	out_normal[1] = edge_ab[2] * edge_ac[0] - edge_ab[0] * edge_ac[2];
	out_normal[2] = edge_ab[0] * edge_ac[1] - edge_ab[1] * edge_ac[0];

	const float length_squared = out_normal[0] * out_normal[0] +
		out_normal[1] * out_normal[1] + out_normal[2] * out_normal[2];

	if (length_squared < 1e-12f || KUN_KOTEK KUN_KTK isfinite(length_squared) == false)
		return false;

	const float inverse_length = 1.0f / KUN_KOTEK KUN_KTK sqrt(length_squared);
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
	{
		out_normal[axis] *= inverse_length;
		out_distance[axis] = point_a[axis];
	}
	return true;
}
