#pragma once

// Backend-free gizmo draw contract shared by bgfx and Sokol. Interaction,
// picking and drag commit logic remain in the editor pass/UI layers.
#define zircon_DEF_RENDER_PASS_GIZMO_SCREEN_EXTENT_PIXELS 110.0f
#define zircon_DEF_RENDER_PASS_GIZMO_ARROW_SHAFT_LENGTH 0.75f
#define zircon_DEF_RENDER_PASS_GIZMO_ARROW_SHAFT_RADIUS 0.035f
#define zircon_DEF_RENDER_PASS_GIZMO_ARROW_TIP_RADIUS 0.09f
#define zircon_DEF_RENDER_PASS_GIZMO_CENTER_HALF_SIZE 0.07f
#define zircon_DEF_RENDER_PASS_GIZMO_QUAD_MIN 0.35f
#define zircon_DEF_RENDER_PASS_GIZMO_QUAD_MAX 0.65f
#define zircon_DEF_RENDER_PASS_GIZMO_QUAD_ALPHA 0.35f
#define zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_RADIUS 0.025f
#define zircon_DEF_RENDER_PASS_GIZMO_COLOR_HOVER_BOOST 1.35f
#define zircon_DEF_RENDER_PASS_GIZMO_COLOR_ACTIVE_BOOST 1.70f
#define zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS 24
#define zircon_DEF_RENDER_PASS_GIZMO_RING_RADIAL_SEGMENTS 32
#define zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS 4

#define zircon_DEF_RENDER_GIZMO_CYLINDER_VERTEX_COUNT \
	(2 * zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + 1)
#define zircon_DEF_RENDER_GIZMO_CYLINDER_INDEX_COUNT \
	(9 * zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS)
#define zircon_DEF_RENDER_GIZMO_CONE_VERTEX_COUNT \
	(zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS + 2)
#define zircon_DEF_RENDER_GIZMO_CONE_INDEX_COUNT \
	(6 * zircon_DEF_RENDER_PASS_GIZMO_CIRCLE_SEGMENTS)
#define zircon_DEF_RENDER_GIZMO_CUBE_VERTEX_COUNT 8
#define zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT 36
#define zircon_DEF_RENDER_GIZMO_RING_VERTEX_COUNT \
	(zircon_DEF_RENDER_PASS_GIZMO_RING_RADIAL_SEGMENTS * \
		zircon_DEF_RENDER_PASS_GIZMO_RING_TUBE_SEGMENTS)
#define zircon_DEF_RENDER_GIZMO_RING_INDEX_COUNT \
	(zircon_DEF_RENDER_GIZMO_RING_VERTEX_COUNT * 6)
#define zircon_DEF_RENDER_GIZMO_QUAD_VERTEX_COUNT 4
#define zircon_DEF_RENDER_GIZMO_QUAD_INDEX_COUNT 6
#define zircon_DEF_RENDER_GIZMO_TOTAL_VERTEX_COUNT \
	(zircon_DEF_RENDER_GIZMO_CYLINDER_VERTEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CONE_VERTEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CYLINDER_VERTEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CUBE_VERTEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_RING_VERTEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CUBE_VERTEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_QUAD_VERTEX_COUNT)
#define zircon_DEF_RENDER_GIZMO_TOTAL_INDEX_COUNT \
	(zircon_DEF_RENDER_GIZMO_CYLINDER_INDEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CONE_INDEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CYLINDER_INDEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_RING_INDEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_CUBE_INDEX_COUNT + \
		zircon_DEF_RENDER_GIZMO_QUAD_INDEX_COUNT)

namespace no_streaming
{
	enum class eZirconRenderPassGizmoMode : KUN_KOTEK uint8_t
	{
		kTranslate = 0,
		kRotate,
		kScale
	};
	enum class eZirconRenderPassGizmoHandleClass : KUN_KOTEK uint8_t
	{
		kCenter = 0,
		kPlane,
		kAxis
	};
	enum class eZirconRenderPassGizmoMeshSection : KUN_KOTEK uint8_t
	{
		kArrow = 0,
		kScaleAxis,
		kRing,
		kCube,
		kQuad,
		kCount
	};

	KOTEK_CPP_KEYWORD_CONSTEXPR KUN_KOTEK uint8_t zircon_kGizmoAxisNone = 3;

	using zircon_gizmo_build_model_fn = void (*)(
		KUN_KOTEK uint8_t axis_a, KUN_KOTEK uint8_t axis_b,
		const float* p_gizmo_origin, float gizmo_scale,
		float* p_out_model) noexcept;

	void zircon_gizmo_build_model_along_axis(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept;
	void zircon_gizmo_build_model_ring(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept;
	void zircon_gizmo_build_model_center(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept;
	void zircon_gizmo_build_model_quad(KUN_KOTEK uint8_t axis_a,
		KUN_KOTEK uint8_t axis_b, const float* p_gizmo_origin,
		float gizmo_scale, float* p_out_model) noexcept;

	struct zircon_gizmo_vertex_t
	{
		float m_position[3];
	};
	struct zircon_gizmo_mesh_section_range_t
	{
		KUN_KOTEK uint32_t m_index_offset;
		KUN_KOTEK uint32_t m_index_count;
	};
	struct zircon_gizmo_draw_handle_t
	{
		eZirconRenderPassGizmoMode m_mode;
		eZirconRenderPassGizmoHandleClass m_class;
		eZirconRenderPassGizmoMeshSection m_mesh_section;
		KUN_KOTEK uint8_t m_axis_a;
		KUN_KOTEK uint8_t m_axis_b;
		zircon_gizmo_build_model_fn m_pfn_build_model;
	};
	struct zircon_gizmo_mesh_data_t
	{
		KUN_KOTEK array_t<zircon_gizmo_vertex_t,
			zircon_DEF_RENDER_GIZMO_TOTAL_VERTEX_COUNT>
			m_vertices;
		KUN_KOTEK array_t<KUN_KOTEK uint16_t,
			zircon_DEF_RENDER_GIZMO_TOTAL_INDEX_COUNT>
			m_indices;
		zircon_gizmo_mesh_section_range_t
			m_sections[static_cast<KUN_KOTEK uint8_t>(
				eZirconRenderPassGizmoMeshSection::kCount)];
	};

	void zircon_gizmo_build_draw_mesh(zircon_gizmo_mesh_data_t& out_mesh) noexcept;
	const zircon_gizmo_draw_handle_t* zircon_gizmo_get_draw_handles(void) noexcept;
	KOTEK_CPP_KEYWORD_CONSTEXPR KUN_KOTEK uint8_t zircon_gizmo_draw_handle_count = 14;
	float zircon_gizmo_compute_screen_scale(const float* p_camera_position,
		const float* p_gizmo_origin, float projection_one_over_tan_fovy,
		float viewport_height_pixels) noexcept;
}

// One authoritative handle list. The bgfx interaction table appends its
// intersect/apply functions; the Sokol draw executor consumes the same rows.
#define ZIRCON_GIZMO_DRAW_HANDLE_LIST(X) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kArrow, 0, zircon_kGizmoAxisNone, zircon_gizmo_build_model_along_axis) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kArrow, 1, zircon_kGizmoAxisNone, zircon_gizmo_build_model_along_axis) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kArrow, 2, zircon_kGizmoAxisNone, zircon_gizmo_build_model_along_axis) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kPlane, eZirconRenderPassGizmoMeshSection::kQuad, 0, 1, zircon_gizmo_build_model_quad) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kPlane, eZirconRenderPassGizmoMeshSection::kQuad, 1, 2, zircon_gizmo_build_model_quad) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kPlane, eZirconRenderPassGizmoMeshSection::kQuad, 0, 2, zircon_gizmo_build_model_quad) \
	X(eZirconRenderPassGizmoMode::kTranslate, eZirconRenderPassGizmoHandleClass::kCenter, eZirconRenderPassGizmoMeshSection::kCube, zircon_kGizmoAxisNone, zircon_kGizmoAxisNone, zircon_gizmo_build_model_center) \
	X(eZirconRenderPassGizmoMode::kRotate, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kRing, 0, zircon_kGizmoAxisNone, zircon_gizmo_build_model_ring) \
	X(eZirconRenderPassGizmoMode::kRotate, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kRing, 1, zircon_kGizmoAxisNone, zircon_gizmo_build_model_ring) \
	X(eZirconRenderPassGizmoMode::kRotate, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kRing, 2, zircon_kGizmoAxisNone, zircon_gizmo_build_model_ring) \
	X(eZirconRenderPassGizmoMode::kScale, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kScaleAxis, 0, zircon_kGizmoAxisNone, zircon_gizmo_build_model_along_axis) \
	X(eZirconRenderPassGizmoMode::kScale, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kScaleAxis, 1, zircon_kGizmoAxisNone, zircon_gizmo_build_model_along_axis) \
	X(eZirconRenderPassGizmoMode::kScale, eZirconRenderPassGizmoHandleClass::kAxis, eZirconRenderPassGizmoMeshSection::kScaleAxis, 2, zircon_kGizmoAxisNone, zircon_gizmo_build_model_along_axis) \
	X(eZirconRenderPassGizmoMode::kScale, eZirconRenderPassGizmoHandleClass::kCenter, eZirconRenderPassGizmoMeshSection::kCube, zircon_kGizmoAxisNone, zircon_kGizmoAxisNone, zircon_gizmo_build_model_center)
