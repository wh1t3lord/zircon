#include "zircon_renderer_sokol.h"

#if defined(KOTEK_USE_RENDER_SOKOL)

#include "../../core/zircon_config.h"
#include "../../core/zircon_editor_modelling.h"
#include "../../editor/session/zircon_session_editor.h"
#include "../../editor/session/zircon_session_editor_manager.h"
#include "../../game/session/zircon_session_game.h"
#include "../../game/session/zircon_session_game_manager.h"
#include "../../ecs/zircon_factory.h"
#include "../../ecs/zircon_component_sdk_camera.h"
#include "../../ecs/zircon_component_camera.h"
#include "../../ecs/zircon_component_geometry.h"
#include "../../ecs/zircon_component_transform.h"
#include "../../world/zircon_world.h"
#include "zircon_render_sokol_grid_shader.h"
#include "zircon_render_sokol_model_shader.h"
#include "zircon_render_sokol_csg_shader.h"
#include "zircon_render_sokol_gizmo_shader.h"

#include <kotek.core.math/include/kotek_std_math_functions_matrix.h>

#include <cmath>
#include <cstring>

namespace
{
	const KUN_KOTEK uint8_t k_invalid_graph_id = static_cast<KUN_KOTEK uint8_t>(-1);

	void write_identity(float* p_matrix)
	{
		if (!p_matrix)
			return;
		for (KUN_KOTEK uint8_t row = 0; row < 4; ++row)
		{
			for (KUN_KOTEK uint8_t column = 0; column < 4; ++column)
				p_matrix[row * 4 + column] = row == column ? 1.0f : 0.0f;
		}
	}

	void copy_matrix(const float* p_source, float* p_destination)
	{
		if (!p_source || !p_destination)
			return;
		for (KUN_KOTEK uint8_t element = 0; element < 16; ++element)
			p_destination[element] = p_source[element];
	}

	bool sokol_homogeneous_depth(void) noexcept
	{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
		return true;
#else
		return false;
#endif
	}

	void build_orbit_matrices(float* p_out_view, float* p_out_projection,
		float aspect_ratio, bool homogeneous_depth)
	{
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f view =
			KUN_KOTEK KUN_KTK KUN_MATH look_at(
				KUN_KOTEK KUN_KTK KUN_MATH vector3f(4.0f, 3.0f, 4.0f),
				KUN_KOTEK KUN_KTK KUN_MATH vector3f(0.0f, 0.0f, 0.0f),
				KUN_KOTEK KUN_KTK KUN_MATH vector3f(0.0f, 1.0f, 0.0f));
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f projection =
			KUN_KOTEK KUN_KTK KUN_MATH perspective(
				KUN_KOTEK KUN_KTK KUN_MATH convert_to_radians(60.0f),
				aspect_ratio, 0.1f, 100.0f);
		copy_matrix(view.data(), p_out_view);
		copy_matrix(projection.data(), p_out_projection);
		if (!homogeneous_depth)
		{
			p_out_projection[10] = (p_out_projection[10] - 1.0f) * 0.5f;
			p_out_projection[14] *= 0.5f;
		}
	}

	void build_orthographic_matrices(eZirconEditorViewportKind kind,
		float extent, float aspect_ratio, bool homogeneous_depth,
		float* p_out_view, float* p_out_projection)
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
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f view =
			KUN_KOTEK KUN_KTK KUN_MATH look_at(
				KUN_KOTEK KUN_KTK KUN_MATH vector3f(eye[0], eye[1], eye[2]),
				KUN_KOTEK KUN_KTK KUN_MATH vector3f(0.0f, 0.0f, 0.0f),
				KUN_KOTEK KUN_KTK KUN_MATH vector3f(up[0], up[1], up[2]));
		copy_matrix(view.data(), p_out_view);
		write_identity(p_out_projection);
		p_out_projection[0] = 1.0f / (safe_extent * aspect_ratio);
		p_out_projection[5] = 1.0f / safe_extent;
		const float near_plane = 0.01f;
		const float far_plane = distance * 3.0f;
		const float depth_range = far_plane - near_plane;
		if (homogeneous_depth)
		{
			p_out_projection[10] = -2.0f / depth_range;
			p_out_projection[14] = -(far_plane + near_plane) / depth_range;
		}
		else
		{
			p_out_projection[10] = -1.0f / depth_range;
			p_out_projection[14] = -near_plane / depth_range;
		}
	}

	void build_inverse_view_projection(const float* p_view,
		const float* p_projection, float* p_out_inverse)
	{
		// Column-vector transform: clip = projection * view * world.
		// Compose in exactly that order before inverting (verified by the
		// screen-center ray test against the (4,3,4)->origin orbit).
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f view_projection;
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f projection;
		copy_matrix(p_projection, view_projection.data());
		copy_matrix(p_view, projection.data());
		view_projection *= projection;
		const KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f inverse =
			KUN_KOTEK KUN_KTK KUN_MATH get_math_inverse(view_projection);
		copy_matrix(inverse.data(), p_out_inverse);
	}

	void compose_view_projection(const float* p_view, const float* p_projection,
		float* p_out_view_projection)
	{
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f result;
		KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f view_matrix;
		copy_matrix(p_projection, result.data());
		copy_matrix(p_view, view_matrix.data());
		result *= view_matrix;
		copy_matrix(result.data(), p_out_view_projection);
	}

	bool resolve_editor_viewport_view_projection(
		const zircon_editor_modelling_state_t& state,
		KUN_KOTEK uint8_t viewport, KUN_KOTEK uint16_t width,
		KUN_KOTEK uint16_t height, const float* p_perspective_view,
		const float* p_perspective_projection, float* p_out_view,
		float* p_out_projection)
	{
		if (!width || !height || !p_perspective_view || !p_perspective_projection ||
			!p_out_view || !p_out_projection)
			return false;
		const eZirconEditorViewportKind kind =
			zircon_editor_viewport_kind(state, viewport);
		if (kind == eZirconEditorViewportKind::kPerspective)
		{
			copy_matrix(p_perspective_view, p_out_view);
			copy_matrix(p_perspective_projection, p_out_projection);
		}
		else
		{
			build_orthographic_matrices(kind, state.m_orthographic_extent,
				static_cast<float>(width) / static_cast<float>(height),
				sokol_homogeneous_depth(), p_out_view, p_out_projection);
		}
		return true;
	}

	void compute_camera_position(const float* p_view, float* p_out_position)
	{
		p_out_position[0] = -(p_view[0] * p_view[12] + p_view[1] * p_view[13] +
			p_view[2] * p_view[14]);
		p_out_position[1] = -(p_view[4] * p_view[12] + p_view[5] * p_view[13] +
			p_view[6] * p_view[14]);
		p_out_position[2] = -(p_view[8] * p_view[12] + p_view[9] * p_view[13] +
			p_view[10] * p_view[14]);
	}

	void build_model_matrix(const zircon_component_transform& transform,
		float* p_out_model)
	{
		const auto& position = transform.get_position();
		const auto& rotation = transform.get_rotation();
		const auto& scale = transform.get_scale();
		const float x = rotation.x(), y = rotation.y(), z = rotation.z(), w = rotation.w();
		const float xx = x * x, yy = y * y, zz = z * z;
		const float xy = x * y, xz = x * z, yz = y * z;
		const float wx = w * x, wy = w * y, wz = w * z;
		const float linear[9] = {
			1.0f - 2.0f * (yy + zz), 2.0f * (xy + wz), 2.0f * (xz - wy),
			2.0f * (xy - wz), 1.0f - 2.0f * (xx + zz), 2.0f * (yz + wx),
			2.0f * (xz + wy), 2.0f * (yz - wx), 1.0f - 2.0f * (xx + yy)};
		write_identity(p_out_model);
		for (KUN_KOTEK uint8_t column = 0; column < 3; ++column)
		{
			const float factor = column == 0 ? scale.x() : column == 1 ? scale.y() : scale.z();
			for (KUN_KOTEK uint8_t row = 0; row < 3; ++row)
				p_out_model[column * 4 + row] = linear[column * 3 + row] * factor;
		}
		p_out_model[12] = position.x();
		p_out_model[13] = position.y();
		p_out_model[14] = position.z();
	}

	bool is_matrix_usable(const float* p_matrix)
	{
		if (!p_matrix)
			return false;
		bool any_non_zero = false;
		for (KUN_KOTEK uint8_t element = 0; element < 16; ++element)
		{
			if (!KUN_KOTEK KUN_KTK isfinite(p_matrix[element]))
				return false;
			any_non_zero |= p_matrix[element] != 0.0f;
		}
		return any_non_zero;
	}
}

bool zircon_is_render_pass_essential(const char* p_pass_name) noexcept
{
	if (!p_pass_name)
		return false;
	return KUN_KOTEK KUN_KTK strstr(p_pass_name, "present") != nullptr ||
		KUN_KOTEK KUN_KTK strstr(p_pass_name, "imgui") != nullptr;
}

void zircon_set_render_pass_enabled_with_recovery(
	zircon_render_graph_simplified_bgfx_info_t& info,
	KUN_KOTEK uint8_t pass_index, bool enabled) noexcept
{
	if (pass_index >= info.pass_enabled.size())
		return;
	info.pass_enabled[pass_index] = enabled;
	info.pass_restore_on_escape[pass_index] =
		!enabled &&
		zircon_is_render_pass_essential(info.pass_names[pass_index].c_str());
}

KUN_KOTEK uint8_t zircon_restore_essential_render_passes(
	zircon_render_graph_simplified_bgfx_info_t* p_infos,
	KUN_KOTEK uint8_t info_count) noexcept
{
	KUN_KOTEK uint8_t restored = 0;
	if (!p_infos)
		return restored;

	for (KUN_KOTEK uint8_t graph = 0; graph < info_count; ++graph)
	{
		zircon_render_graph_simplified_bgfx_info_t& info = p_infos[graph];
		for (KUN_KOTEK uint8_t pass = 0; pass < info.pass_enabled.size(); ++pass)
		{
			if (info.pass_restore_on_escape[pass] && !info.pass_enabled[pass])
			{
				info.pass_enabled[pass] = true;
				info.pass_restore_on_escape[pass] = false;
				++restored;
			}
		}
	}
	return restored;
}

void zircon_build_default_orbit_view_projection(float* p_out_view,
	float* p_out_projection, float aspect_ratio, bool homogeneous_depth) noexcept
{
	KOTEK_ASSERT(p_out_view, "must be valid storage");
	KOTEK_ASSERT(p_out_projection, "must be valid storage");
	KOTEK_ASSERT(aspect_ratio > 0.0f, "must be positive");
	if (!p_out_view || !p_out_projection || aspect_ratio <= 0.0f)
		return;
	build_orbit_matrices(p_out_view, p_out_projection, aspect_ratio,
		homogeneous_depth);
}

void zircon_legacy_compose_inverse_view_projection(const float* p_view,
	const float* p_projection, float* p_out_inverse) noexcept
{
	build_inverse_view_projection(p_view, p_projection, p_out_inverse);
}

bool zircon_legacy_compute_world_ray(const float* p_inverse_view_projection,
	float ndc_x, float ndc_y, float* p_out_near, float* p_out_far) noexcept
{
	if (!p_inverse_view_projection || !p_out_near || !p_out_far)
		return false;
	const float depths[2] = {-1.0f, 1.0f};
	float* p_outputs[2] = {p_out_near, p_out_far};
	for (KUN_KOTEK uint8_t point = 0; point < 2; ++point)
	{
		const float clip_z = depths[point];
		float* p_out = p_outputs[point];
		const float w = p_inverse_view_projection[3] * ndc_x +
			p_inverse_view_projection[7] * ndc_y +
			p_inverse_view_projection[11] * clip_z + p_inverse_view_projection[15];
		if (KUN_KOTEK KUN_KTK fabs(w) < 1e-8f)
			return false;
		for (KUN_KOTEK uint8_t component = 0; component < 3; ++component)
		{
			p_out[component] =
				(p_inverse_view_projection[component] * ndc_x +
					p_inverse_view_projection[4 + component] * ndc_y +
					p_inverse_view_projection[8 + component] * clip_z +
					p_inverse_view_projection[12 + component]) / w;
		}
	}
	return true;
}

void zircon_legacy_compute_camera_position(
	const float* p_view, float* p_out_position) noexcept
{
	compute_camera_position(p_view, p_out_position);
}

zircon_renderer_bgfx::zircon_renderer_bgfx(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) :
	m_p_main_manager{p_main_manager}, m_p_session_game_manager{},
	m_p_session_editor_manager{}, m_current_render_graph_id{k_invalid_graph_id},
	m_p_sokol_device{static_cast<KUN_KOTEK KUN_RENDER sokol::ktkRenderDevice*>(
		p_main_manager ? p_main_manager->getRenderDevice() : nullptr)}
{
	this->m_render_graphs.reserve(ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT);
	if (this->m_p_sokol_device)
		this->m_p_sokol_device->Ensure_SokolContext();
}

zircon_renderer_bgfx::~zircon_renderer_bgfx(void) {}

void zircon_renderer_bgfx::Initialize(KUN_KOTEK KUN_CORE ktkWindowConsole* p_console,
	KUN_KOTEK KUN_CORE ktkConsole* p_con,
	zircon_session_game_manager* p_manager_game_session,
	zircon_session_editor_manager* p_manager_editor_session)
{
	(void)p_console;
	(void)p_con;
	this->m_p_session_game_manager = p_manager_game_session;
	this->m_p_session_editor_manager = p_manager_editor_session;
}

void zircon_renderer_bgfx::Shutdown(void)
{
	this->shutdown_editor_ui();
	if (this->m_p_sokol_device)
		this->m_p_sokol_device->Release_SokolContext();
	this->m_csg_pool.clear();
	this->m_csg_pool_initialized = false;
	this->m_csg_line_indices.clear();
	this->m_render_graphs.clear();
	this->m_current_render_graph_id = k_invalid_graph_id;
}

void zircon_renderer_bgfx::draw()
{
	if (this->m_p_main_manager)
	{
		KUN_KOTEK KUN_CORE ktkIInput* p_input = this->m_p_main_manager->Get_Input();
		if (p_input)
		{
			const auto key = KUN_KOTEK KUN_CORE eInputAllKeys::kCK_KEY_ESCAPE;
			if (p_input->Is_KeyPressed(p_input->Get_ControllerTypeByKey(key), key))
			{
				zircon_restore_essential_render_passes(this->m_render_graphs.data(),
					static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size()));
			}
		}
	}

	zircon_render_graph_simplified_bgfx_info_t* p_info =
		this->find_graph(this->m_current_render_graph_id);
	if (p_info && p_info->is_game_session)
		this->draw_game_scene();
	else
		this->draw_editor_ui();
	if (p_info)
		p_info->presented = true;
}

void zircon_renderer_bgfx::Resize() {}

const char* zircon_sokol_get_backend_name(void) noexcept
{
#if defined(KOTEK_USE_RENDER_SOKOL_GL)
	return "SOKOL_GLCORE33";
#else
	return "SOKOL_D3D11";
#endif
}

bool zircon_sokol_uses_homogeneous_depth(void) noexcept
{
	return sokol_homogeneous_depth();
}

const char* zircon_renderer_bgfx::Get_Name(void) const noexcept
{
	return zircon_sokol_get_backend_name();
}

zircon_render_graph_simplified_bgfx_info_t* zircon_renderer_bgfx::find_graph(
	KUN_KOTEK uint8_t id)
{
	return id < this->m_render_graphs.size() && this->m_render_graphs[id].in_use
		? &this->m_render_graphs[id]
		: nullptr;
}

const zircon_render_graph_simplified_bgfx_info_t*
zircon_renderer_bgfx::find_graph(KUN_KOTEK uint8_t id) const
{
	return id < this->m_render_graphs.size() && this->m_render_graphs[id].in_use
		? &this->m_render_graphs[id]
		: nullptr;
}

bool zircon_renderer_bgfx::is_render_graph_presented(KUN_KOTEK uint8_t id) const
{
	const auto* p_info = this->find_graph(id);
	return p_info && p_info->presented;
}

bool zircon_renderer_bgfx::is_render_graph_initialized(KUN_KOTEK uint8_t id) const
{
	const auto* p_info = this->find_graph(id);
	return p_info && p_info->initialized;
}

bool zircon_renderer_bgfx::is_render_graph_for_session_editor(
	KUN_KOTEK uint8_t id) const
{
	const auto* p_info = this->find_graph(id);
	return p_info && !p_info->is_game_session;
}

bool zircon_renderer_bgfx::is_render_graph_for_session_game(
	KUN_KOTEK uint8_t id) const
{
	const auto* p_info = this->find_graph(id);
	return p_info && p_info->is_game_session;
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::create_render_graph(
	KUN_KOTEK uint8_t session_id, bool is_game_session,
	KUN_KOTEK static_vector_t<KUN_KOTEK KUN_RENDER
		bgfx::ktkRenderGraphSimplifiedRenderPass*,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>& passes,
	const KUN_KOTEK static_vector_t<KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>& names)
{
	(void)passes;
	for (KUN_KOTEK uint8_t id = 0; id < ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT;
		 ++id)
	{
		if (id < this->m_render_graphs.size() && this->m_render_graphs[id].in_use)
			continue;

		zircon_render_graph_simplified_bgfx_info_t info;
		info.in_use = true;
		info.is_game_session = is_game_session;
		info.session_id = session_id;
		info.pass_names = names;
		info.pass_enabled.resize(names.size(), true);
		info.pass_restore_on_escape.resize(names.size(), false);
		if (id == this->m_render_graphs.size())
			this->m_render_graphs.push_back(info);
		else
			this->m_render_graphs[id] = info;
		this->m_current_render_graph_id = id;
		return id;
	}
	return k_invalid_graph_id;
}

void zircon_renderer_bgfx::initialize_render_graph(KUN_KOTEK uint8_t id,
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
	KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_render_resource_manager,
	zircon_session_game_manager* p_manager_game_session,
	zircon_session_editor_manager* p_manager_editor_session)
{
	(void)p_render_resource_manager;
	this->m_p_main_manager = p_main_manager;
	this->m_p_session_game_manager = p_manager_game_session;
	this->m_p_session_editor_manager = p_manager_editor_session;
	if (auto* p_info = this->find_graph(id))
		p_info->initialized = true;
}

void zircon_renderer_bgfx::set_current_render_graph(KUN_KOTEK uint8_t id)
{
	if (this->find_graph(id))
		this->m_current_render_graph_id = id;
}

void zircon_renderer_bgfx::set_render_pass_create_callback(
	zircon_render_pass_create_seam_pfn_t pfn_create, void* p_owner) noexcept
{
	this->m_pfn_create_render_pass = pfn_create;
	this->m_p_pass_seam_owner = p_owner;
}

void zircon_renderer_bgfx::set_render_pass_destroy_callback(
	zircon_render_pass_destroy_seam_pfn_t pfn_destroy, void* p_owner) noexcept
{
	this->m_pfn_destroy_render_pass = pfn_destroy;
	this->m_p_pass_seam_owner = p_owner;
}

void zircon_renderer_bgfx::initialize_pass_library(bool prefer_shared_library,
	zircon_render_pass_create_pfn_t p_static_create,
	zircon_render_pass_destroy_pfn_t p_static_destroy,
	zircon_passlib_get_count_pfn_t p_static_get_count,
	zircon_passlib_get_name_pfn_t p_static_get_name) noexcept
{
	(void)prefer_shared_library;
	(void)p_static_create;
	(void)p_static_destroy;
	(void)p_static_get_count;
	(void)p_static_get_name;
}

KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
zircon_renderer_bgfx::create_render_pass(const char* p_pass_name) noexcept
{
	if (this->m_pfn_create_render_pass)
		return this->m_pfn_create_render_pass(this->m_p_pass_seam_owner, p_pass_name);
	// Metadata-only graphs never dereference this placeholder.
	return reinterpret_cast<KUN_KOTEK KUN_RENDER bgfx::
		ktkRenderGraphSimplifiedRenderPass*>(static_cast<uintptr_t>(1));
}

void zircon_renderer_bgfx::request_pass_library_reload(void) noexcept
{
	this->m_reload_status = eZirconRenderPassLibraryStatus::kReloadFailed;
	this->m_reload_message = "hot reload is unavailable in the v120 software backend";
}

KUN_KOTEK uint32_t zircon_renderer_bgfx::get_pass_library_registry_generation(
	void) const noexcept
{
	return 0;
}

bool zircon_renderer_bgfx::get_pass_library_registry(
	const char* const*& out_p_editor_pass_names,
	KUN_KOTEK uint8_t& out_editor_pass_count,
	const char* const*& out_p_game_pass_names,
	KUN_KOTEK uint8_t& out_game_pass_count) const noexcept
{
	out_p_editor_pass_names = nullptr;
	out_editor_pass_count = 0;
	out_p_game_pass_names = nullptr;
	out_game_pass_count = 0;
	return false;
}

bool zircon_renderer_bgfx::get_pass_library_status(
	eZirconRenderPassLibraryStatus& out_status,
	const char*& out_p_message) const noexcept
{
	out_status = this->m_reload_status;
	out_p_message = this->m_reload_message.c_str();
	return true;
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::get_render_graph_count(void) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size());
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::get_render_graph_id_for_session_kind(
	bool is_game_session) const noexcept
{
	for (KUN_KOTEK uint8_t id = 0; id < this->m_render_graphs.size(); ++id)
	{
		if (this->m_render_graphs[id].in_use &&
			this->m_render_graphs[id].is_game_session == is_game_session)
			return id;
	}
	return k_invalid_graph_id;
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::get_render_graph_pass_count(
	KUN_KOTEK uint8_t id) const noexcept
{
	const auto* p_info = this->find_graph(id);
	return p_info ? static_cast<KUN_KOTEK uint8_t>(p_info->pass_names.size()) : 0;
}

const char* zircon_renderer_bgfx::get_render_graph_pass_name(
	KUN_KOTEK uint8_t id, KUN_KOTEK uint8_t pass_index) const noexcept
{
	const auto* p_info = this->find_graph(id);
	return p_info && pass_index < p_info->pass_names.size()
		? p_info->pass_names[pass_index].c_str()
		: "";
}

bool zircon_renderer_bgfx::is_render_graph_pass_enabled(
	KUN_KOTEK uint8_t id, KUN_KOTEK uint8_t pass_index) const noexcept
{
	const auto* p_info = this->find_graph(id);
	return p_info && pass_index < p_info->pass_enabled.size() &&
		p_info->pass_enabled[pass_index];
}

void zircon_renderer_bgfx::set_render_pass_enabled(KUN_KOTEK uint8_t id,
	KUN_KOTEK uint8_t pass_index, bool enabled) noexcept
{
	if (auto* p_info = this->find_graph(id))
		zircon_set_render_pass_enabled_with_recovery(*p_info, pass_index, enabled);
}

void zircon_renderer_bgfx::request_render_pass_add(
	KUN_KOTEK uint8_t id, const char* p_pass_name) noexcept
{
	auto* p_info = this->find_graph(id);
	if (!p_info || !p_pass_name || p_info->pass_names.full())
		return;
	p_info->pass_names.emplace_back(p_pass_name);
	p_info->pass_enabled.push_back(true);
	p_info->pass_restore_on_escape.push_back(
		zircon_is_render_pass_essential(p_pass_name));
}

void zircon_renderer_bgfx::request_render_pass_remove(
	KUN_KOTEK uint8_t id, KUN_KOTEK uint8_t pass_index) noexcept
{
	auto* p_info = this->find_graph(id);
	if (!p_info || pass_index >= p_info->pass_names.size())
		return;
	p_info->pass_names.erase(p_info->pass_names.begin() + pass_index);
	p_info->pass_enabled.erase(p_info->pass_enabled.begin() + pass_index);
	p_info->pass_restore_on_escape.erase(
		p_info->pass_restore_on_escape.begin() + pass_index);
}

void zircon_renderer_bgfx::request_render_pass_move(KUN_KOTEK uint8_t id,
	KUN_KOTEK uint8_t pass_index, bool move_up) noexcept
{
	auto* p_info = this->find_graph(id);
	if (!p_info || pass_index >= p_info->pass_names.size())
		return;
	const KUN_KOTEK uint8_t other = move_up ? pass_index - 1 : pass_index + 1;
	if ((move_up && pass_index == 0) || other >= p_info->pass_names.size())
		return;

	auto name = p_info->pass_names[pass_index];
	p_info->pass_names[pass_index] = p_info->pass_names[other];
	p_info->pass_names[other] = name;
	const bool enabled = p_info->pass_enabled[pass_index];
	p_info->pass_enabled[pass_index] = p_info->pass_enabled[other];
	p_info->pass_enabled[other] = enabled;
	const bool recovery = p_info->pass_restore_on_escape[pass_index];
	p_info->pass_restore_on_escape[pass_index] =
		p_info->pass_restore_on_escape[other];
	p_info->pass_restore_on_escape[other] = recovery;
}

bool zircon_renderer_bgfx::get_editor_gpu_stats(
	zircon_editor_gpu_stats_t& out_stats) const noexcept
{
	if (this->m_p_main_manager == nullptr ||
		this->m_p_main_manager->GetRenderResourceManager() == nullptr)
	{
		out_stats = zircon_editor_gpu_stats_t{};
		return false;
	}
	return this->m_p_main_manager->GetRenderResourceManager()->Get_GpuStats(out_stats);
}

void zircon_renderer_bgfx::build_default_orbit_view_projection(
	float* p_out_view, float* p_out_projection, float aspect_ratio) const noexcept
{
	zircon_build_default_orbit_view_projection(
		p_out_view, p_out_projection, aspect_ratio, sokol_homogeneous_depth());
}

bool zircon_renderer_bgfx::is_render_pass_enabled(
	const char* p_name_part) const noexcept
{
	const auto* p_info = this->find_graph(this->m_current_render_graph_id);
	if (!p_info || !p_name_part)
		return false;
	for (KUN_KOTEK uint8_t index = 0; index < p_info->pass_names.size(); ++index)
	{
		if (p_info->pass_enabled[index] &&
			KUN_KOTEK KUN_KTK strstr(p_info->pass_names[index].c_str(), p_name_part))
			return true;
	}
	return false;
}

void zircon_renderer_bgfx::draw_game_scene(void) noexcept
{
	if (!this->m_p_sokol_device || !this->m_p_sokol_device->Is_Initialized())
		return;
	// Play pauses editor-window drawing, not the UI-test timeline. Give the
	// harness its probe-only game frames here so tests can verify the compiled
	// world and request the return to the editor AFTER real game draws.
	if (this->m_p_session_editor_manager && this->m_p_main_manager)
	{
		zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
			this->m_p_session_editor_manager->get_current_session_id());
		zircon_ui_test_harness* p_harness = p_session ? p_session->get_ui_test_harness()
			: nullptr;
		if (p_harness && p_harness->is_active())
			p_harness->on_frame_pre_draw(this->m_p_main_manager->Get_ImguiWrapper(),
				p_session, this->m_p_main_manager);
	}
	this->m_p_sokol_device->Begin_DefaultPass();
	this->draw_scene_models(false);
	if (!this->m_game_model_draw_logged &&
		this->m_p_sokol_device->Get_Model_DrawCountThisFrame() > 0)
	{
		KOTEK_MESSAGE("[sokol]: game model pass submitted {} draw(s) in one frame",
			this->m_p_sokol_device->Get_Model_DrawCountThisFrame());
		this->m_game_model_draw_logged = true;
	}
	// The game model pass is installed by the same executor as the editor grid;
	// present always commits and displays even for an empty scene.
	this->m_p_sokol_device->End_DefaultPass();
}

bool zircon_renderer_bgfx::resolve_editor_camera(
	float* p_out_view, float* p_out_projection) noexcept
{
	if (!p_out_view || !p_out_projection || !this->m_p_session_editor_manager)
		return false;
	zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
		this->m_p_session_editor_manager->get_current_session_id());
	zircon_world* p_world = p_session ? p_session->get_world() : nullptr;
	if (!p_world || !p_world->is_initialized())
		return false;
	zircon_factory* p_factory = p_world->get_factory();
	zircon_ecs_context_t* p_context = p_world->get_ecs_context();
	if (!p_factory || !p_context)
		return false;

	KUN_KOTEK entity_t entity_ids[zircon_DEF_RENDERER_LEGACY_MAX_ENTITY_SCAN_COUNT];
	const KUN_KOTEK uint32_t entity_count = p_factory->get_all_entities(
		p_context, p_world->get_entity_count_max_limit(), entity_ids,
		zircon_DEF_RENDERER_LEGACY_MAX_ENTITY_SCAN_COUNT);
	for (KUN_KOTEK uint32_t index = 0; index < entity_count; ++index)
	{
		if (!p_factory->has_component(p_context, entity_ids[index],
			eZirconComponentType::kzircon_component_sdk_camera))
			continue;
		zircon_component_sdk_camera* p_sdk_camera =
			static_cast<zircon_component_sdk_camera*>(
				p_factory->get_component_by_enum(p_context, entity_ids[index],
					eZirconComponentType::kzircon_component_sdk_camera));
		if (!p_sdk_camera)
			continue;
		const zircon_component_camera& camera = p_sdk_camera->get_camera();
		const float* p_camera_view =
			KUN_KOTEK KUN_KTK KUN_MATH value_ptr(camera.get_view());
		const float* p_camera_projection =
			KUN_KOTEK KUN_KTK KUN_MATH value_ptr(camera.get_projection());
		if (!is_matrix_usable(p_camera_view) || !is_matrix_usable(p_camera_projection))
			continue;
		copy_matrix(p_camera_view, p_out_view);
		copy_matrix(p_camera_projection, p_out_projection);
		return true;
	}
	return false;
}

void zircon_renderer_bgfx::draw_scene_models(bool editor_session) noexcept
{
	if (!this->m_p_sokol_device || !this->is_render_pass_enabled("model_static"))
		return;
	const auto vertex_shader = zircon_sokol_model_vs();
	const auto fragment_shader = zircon_sokol_phong_fs();
	if (!this->m_p_sokol_device->Is_Model_Ready() &&
		!this->m_p_sokol_device->Initialize_Model(vertex_shader.m_data,
			vertex_shader.m_size, fragment_shader.m_data, fragment_shader.m_size))
	{
		if (!this->m_model_resource_warning)
		{
			KOTEK_MESSAGE_WARNING("[sokol]: model pipeline creation failed");
			this->m_model_resource_warning = true;
		}
		return;
	}

	zircon_world* p_world = nullptr;
	if (editor_session)
	{
		if (!this->m_p_session_editor_manager)
			return;
		zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
			this->m_p_session_editor_manager->get_current_session_id());
		p_world = p_session ? p_session->get_world() : nullptr;
	}
	else if (this->m_p_session_game_manager)
	{
		for (KUN_KOTEK uint8_t id = 0;
			id < ZIRCON_DEF_SESSION_GAME_MANAGER_MAX_SESSION_COUNT; ++id)
		{
			zircon_session_game* p_session = this->m_p_session_game_manager->get_session(id);
			if (p_session)
			{
				p_world = p_session->get_world();
				break;
			}
		}
	}
	if (!p_world || !p_world->is_initialized())
		return;
	zircon_factory* p_factory = p_world->get_factory();
	zircon_ecs_context_t* p_context = p_world->get_ecs_context();
	if (!p_factory || !p_context)
		return;

	const int window_width = this->m_p_sokol_device->GetWidth();
	const int window_height = this->m_p_sokol_device->GetHeight();
	if (window_width <= 0 || window_height <= 0)
		return;
	float view[16];
	float projection[16];
	bool has_camera = false;
	if (editor_session)
		has_camera = this->resolve_editor_camera(view, projection);

	KUN_KOTEK entity_t entity_ids[zircon_DEF_RENDERER_LEGACY_MAX_ENTITY_SCAN_COUNT];
	const KUN_KOTEK uint32_t entity_count = p_factory->get_all_entities(
		p_context, p_world->get_entity_count_max_limit(), entity_ids,
		zircon_DEF_RENDERER_LEGACY_MAX_ENTITY_SCAN_COUNT);
	if (!has_camera)
	{
		for (KUN_KOTEK uint32_t index = 0; index < entity_count; ++index)
		{
			if (!p_factory->has_component(p_context, entity_ids[index],
				eZirconComponentType::kzircon_component_camera))
				continue;
			zircon_component_camera* p_camera = static_cast<zircon_component_camera*>(
				p_factory->get_component_by_enum(p_context, entity_ids[index],
					eZirconComponentType::kzircon_component_camera));
			if (!p_camera || !p_camera->is_enabled())
				continue;
			copy_matrix(KUN_KOTEK KUN_KTK KUN_MATH value_ptr(p_camera->get_view()), view);
			copy_matrix(KUN_KOTEK KUN_KTK KUN_MATH value_ptr(p_camera->get_projection()),
				projection);
			has_camera = true;
			break;
		}
	}
	if (!has_camera)
	{
		zircon_build_default_orbit_view_projection(view, projection,
			static_cast<float>(window_width) / static_cast<float>(window_height),
			sokol_homogeneous_depth());
	}
	zircon_editor_modelling_state_t fallback_state{};
	const zircon_editor_modelling_state_t* p_state = &fallback_state;
	if (editor_session)
	{
		zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
			this->m_p_session_editor_manager->get_current_session_id());
		if (p_session && p_session->get_ui_state())
			p_state = &p_session->get_ui_state()->get_modelling_state();
	}
	const KUN_KOTEK uint8_t viewport_count = editor_session
		? zircon_editor_active_viewport_count(*p_state) : 1;
	for (KUN_KOTEK uint8_t viewport = 0; viewport < viewport_count; ++viewport)
	{
		KUN_KOTEK uint16_t x = 0, y = 0, width = 0, height = 0;
		if (editor_session)
		{
			if (!zircon_editor_viewport_rect(*p_state, viewport,
				static_cast<KUN_KOTEK uint16_t>(window_width),
				static_cast<KUN_KOTEK uint16_t>(window_height), x, y, width, height))
				continue;
		}
		else
		{
			width = static_cast<KUN_KOTEK uint16_t>(window_width);
			height = static_cast<KUN_KOTEK uint16_t>(window_height);
		}
		if (width == 0 || height == 0)
			continue;

		float viewport_view[16];
		float viewport_projection[16];
		if (!resolve_editor_viewport_view_projection(*p_state, viewport, width,
			height, view, projection, viewport_view, viewport_projection))
			continue;
		float view_projection[16];
		compose_view_projection(viewport_view, viewport_projection, view_projection);
		float camera_position[3];
		compute_camera_position(viewport_view, camera_position);

		for (KUN_KOTEK uint32_t index = 0; index < entity_count; ++index)
		{
			const KUN_KOTEK entity_t entity = entity_ids[index];
			if (!p_factory->has_component(p_context, entity,
				eZirconComponentType::kzircon_component_geometry) ||
				!p_factory->has_component(p_context, entity,
					eZirconComponentType::kzircon_component_transform))
				continue;
			zircon_component_geometry* p_geometry =
				static_cast<zircon_component_geometry*>(
					p_factory->get_component_by_enum(p_context, entity,
						eZirconComponentType::kzircon_component_geometry));
			zircon_component_transform* p_transform =
				static_cast<zircon_component_transform*>(
					p_factory->get_component_by_enum(p_context, entity,
						eZirconComponentType::kzircon_component_transform));
			if (!p_geometry || !p_transform || !p_geometry->is_enabled() ||
				!p_geometry->is_visible() || !p_transform->is_enabled() ||
				p_geometry->get_mesh_name()[0] != '\0' ||
				p_geometry->get_geometry_type() != KUN_KOTEK KUN_CORE eStaticGeometryType::kBox)
				continue;

			KUN_KOTEK KUN_RENDER sokol::ktkRenderSokolModelParams params{};
			copy_matrix(view_projection, params.m_view_projection);
			build_model_matrix(*p_transform, params.m_model);
			params.m_light_direction[0] = 0.5f;
			params.m_light_direction[1] = -0.8f;
			params.m_light_direction[2] = 0.35f;
			params.m_light_direction[3] = 0.0f;
			const float light_length = KUN_KOTEK KUN_KTK sqrt(0.5f * 0.5f +
				0.8f * 0.8f + 0.35f * 0.35f);
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				params.m_light_direction[axis] /= light_length;
			params.m_light_color[0] = 1.0f;
			params.m_light_color[1] = 0.95f;
			params.m_light_color[2] = 0.85f;
			params.m_light_color[3] = 1.0f;
			params.m_ambient[0] = 0.15f;
			params.m_ambient[1] = 0.15f;
			params.m_ambient[2] = 0.15f;
			params.m_ambient[3] = 1.0f;
			params.m_camera_position[0] = camera_position[0];
			params.m_camera_position[1] = camera_position[1];
			params.m_camera_position[2] = camera_position[2];
			params.m_camera_position[3] = 1.0f;
			this->m_p_sokol_device->Draw_Model(params, x, y, width, height);
		}
	}
	this->m_p_sokol_device->Reset_Viewport();
}

void zircon_renderer_bgfx::upload_csg_pool(void) noexcept
{
	static_assert(sizeof(zircon_model_static_vertex_t) ==
		sizeof(KUN_KOTEK KUN_RENDER sokol::ktkRenderSokolPackedVertex),
		"the shared CSG vertex layout must match the Sokol wrapper");
	zircon_csg_editor_pool_dirty_span_t spans
		[zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_DIRTY_SPANS];
	const KUN_KOTEK uint32_t span_count = this->m_csg_pool.take_dirty_spans(
		spans, zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_DIRTY_SPANS);
	bool updated = true;
	for (KUN_KOTEK uint32_t index = 0; index < span_count; ++index)
	{
		const auto& span = spans[index];
		if (span.m_is_index_pool)
		{
			updated = this->m_p_sokol_device->Update_Csg_Indices(span.m_offset,
				this->m_csg_pool.get_index_shadow() + span.m_offset, span.m_count) && updated;
		}
		else
		{
			updated = this->m_p_sokol_device->Update_Csg_Vertices(span.m_offset,
				this->m_csg_pool.get_vertex_shadow() + span.m_offset, span.m_count) && updated;
		}
	}
	if (!updated && !this->m_csg_resource_warning)
	{
		KOTEK_MESSAGE_WARNING("[sokol]: a CSG dirty-span upload failed");
		this->m_csg_resource_warning = true;
	}
	if (!span_count)
		return;

	this->m_csg_line_indices.clear();
	const KUN_KOTEK uint32_t* p_indices = this->m_csg_pool.get_index_shadow();
	const KUN_KOTEK uint32_t index_count = this->m_csg_pool.get_index_high_water();
	this->m_csg_line_indices.reserve(index_count * 2);
	for (KUN_KOTEK uint32_t triangle = 0; triangle + 2 < index_count; triangle += 3)
	{
		const KUN_KOTEK uint32_t a = p_indices[triangle];
		const KUN_KOTEK uint32_t b = p_indices[triangle + 1];
		const KUN_KOTEK uint32_t c = p_indices[triangle + 2];
		this->m_csg_line_indices.push_back(a);
		this->m_csg_line_indices.push_back(b);
		this->m_csg_line_indices.push_back(b);
		this->m_csg_line_indices.push_back(c);
		this->m_csg_line_indices.push_back(c);
		this->m_csg_line_indices.push_back(a);
	}
	if (!this->m_csg_line_indices.empty())
	{
		this->m_p_sokol_device->Update_Csg_LineIndices(0,
			this->m_csg_line_indices.data(),
			static_cast<KUN_KOTEK uint32_t>(this->m_csg_line_indices.size()));
	}
}

void zircon_renderer_bgfx::draw_scene_csg(void) noexcept
{
	if (!this->m_p_sokol_device || !this->m_p_session_editor_manager ||
		!this->is_render_pass_enabled("editor_csg") || this->m_csg_resource_warning)
		return;
	if (!this->m_csg_pool_initialized)
	{
		this->m_csg_pool.initialize();
		this->m_csg_pool_initialized = true;
	}
	const auto csg_vertex_shader = zircon_sokol_csg_vs();
	const auto phong_fragment_shader = zircon_sokol_phong_fs();
	const auto unlit_vertex_shader = zircon_sokol_gizmo_vs();
	const auto unlit_fragment_shader = zircon_sokol_gizmo_fs();
	if (!this->m_p_sokol_device->Is_Csg_Ready() &&
		!this->m_p_sokol_device->Initialize_Csg(csg_vertex_shader.m_data,
			csg_vertex_shader.m_size, phong_fragment_shader.m_data,
			phong_fragment_shader.m_size, unlit_vertex_shader.m_data,
			unlit_vertex_shader.m_size, unlit_fragment_shader.m_data,
			unlit_fragment_shader.m_size,
			zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_VERTICES,
			zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_INDICES,
			zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_INDICES * 2))
	{
		if (!this->m_csg_resource_warning)
		{
			KOTEK_MESSAGE_WARNING("[sokol]: CSG pipeline creation failed");
			this->m_csg_resource_warning = true;
		}
		return;
	}

	zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
		this->m_p_session_editor_manager->get_current_session_id());
	zircon_world* p_world = p_session ? p_session->get_world() : nullptr;
	if (!p_world)
		return;
	zircon_csg_editor_merge_completed_rebuilds(
		p_session, this->m_csg_pool, this->m_csg_sync_scratch);
	zircon_csg_editor_reconcile_pool_with_world(p_world, this->m_csg_pool);
	this->upload_csg_pool();
	const KUN_KOTEK uint32_t index_count = this->m_csg_pool.get_index_high_water();
	if (!this->m_csg_pool.get_live_compound_count() || !index_count)
		return;

	const int window_width = this->m_p_sokol_device->GetWidth();
	const int window_height = this->m_p_sokol_device->GetHeight();
	if (window_width <= 0 || window_height <= 0)
		return;
	float perspective_view[16];
	float perspective_projection[16];
	if (!this->resolve_editor_camera(perspective_view, perspective_projection))
	{
		zircon_build_default_orbit_view_projection(perspective_view,
			perspective_projection,
			static_cast<float>(window_width) / static_cast<float>(window_height),
			sokol_homogeneous_depth());
	}
	zircon_editor_modelling_state_t fallback_state{};
	const zircon_editor_modelling_state_t* p_state =
		p_session->get_ui_state() ? &p_session->get_ui_state()->get_modelling_state()
			: &fallback_state;
	KUN_KOTEK KUN_RENDER sokol::ktkRenderSokolCsgParams params{};
	params.m_light_direction[0] = 0.5f;
	params.m_light_direction[1] = -0.8f;
	params.m_light_direction[2] = 0.35f;
	params.m_light_direction[3] = 0.0f;
	const float light_length = KUN_KOTEK KUN_KTK sqrt(
		0.5f * 0.5f + 0.8f * 0.8f + 0.35f * 0.35f);
	for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
		params.m_light_direction[axis] /= light_length;
	params.m_light_color[0] = 1.0f;
	params.m_light_color[1] = 0.95f;
	params.m_light_color[2] = 0.85f;
	params.m_light_color[3] = 1.0f;
	params.m_ambient[0] = 0.15f;
	params.m_ambient[1] = 0.15f;
	params.m_ambient[2] = 0.15f;
	params.m_ambient[3] = 1.0f;

	for (KUN_KOTEK uint8_t viewport = 0;
		 viewport < zircon_editor_active_viewport_count(*p_state); ++viewport)
	{
		KUN_KOTEK uint16_t x = 0, y = 0, width = 0, height = 0;
		if (!zircon_editor_viewport_rect(*p_state, viewport,
			static_cast<KUN_KOTEK uint16_t>(window_width),
			static_cast<KUN_KOTEK uint16_t>(window_height), x, y, width, height))
			continue;
		float view[16];
		float projection[16];
		if (!resolve_editor_viewport_view_projection(*p_state, viewport, width,
			height, perspective_view, perspective_projection, view, projection))
			continue;
		compose_view_projection(view, projection, params.m_view_projection);
		compute_camera_position(view, params.m_camera_position);
		params.m_camera_position[3] = 1.0f;
		this->m_p_sokol_device->Draw_Csg(params, index_count,
			static_cast<KUN_KOTEK uint32_t>(this->m_csg_line_indices.size()),
			p_state->m_is_backface_visible, p_state->m_is_triangulation_visible,
			x, y, width, height);
	}
	this->m_p_sokol_device->Reset_Viewport();
}

void zircon_renderer_bgfx::draw_scene_gizmo(void) noexcept
{
	if (!this->m_p_sokol_device || !this->m_p_session_editor_manager ||
		!this->is_render_pass_enabled("editor_gizmo_own") ||
		this->m_gizmo_resource_warning)
		return;
	zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
		this->m_p_session_editor_manager->get_current_session_id());
	zircon_world* p_world = p_session ? p_session->get_world() : nullptr;
	if (!p_world || !p_session->get_ui_state())
		return;
	zircon_factory* p_factory = p_world->get_factory();
	zircon_ecs_context_t* p_context = p_world->get_ecs_context();
	if (!p_factory || !p_context)
		return;
	const KUN_KOTEK entity_t selected = p_session->get_ui_state()->get_selected_entity();
	if (!p_factory->is_valid_entity(p_context, selected))
		return;
	auto* p_transform = static_cast<zircon_component_transform*>(
		p_factory->get_component_by_enum(p_context, selected,
			eZirconComponentType::kzircon_component_transform));
	if (!p_transform)
		return;

	if (!this->m_gizmo_mesh_initialized)
	{
		no_streaming::zircon_gizmo_build_draw_mesh(this->m_gizmo_mesh);
		this->m_gizmo_mesh_initialized = true;
	}
	const auto vertex_shader = zircon_sokol_gizmo_vs();
	const auto fragment_shader = zircon_sokol_gizmo_fs();
	if (!this->m_p_sokol_device->Is_Gizmo_Ready() &&
		!this->m_p_sokol_device->Initialize_Gizmo(vertex_shader.m_data,
			vertex_shader.m_size, fragment_shader.m_data, fragment_shader.m_size,
			this->m_gizmo_mesh.m_vertices.data(),
			static_cast<KUN_KOTEK uint32_t>(this->m_gizmo_mesh.m_vertices.size()),
			this->m_gizmo_mesh.m_indices.data(),
			static_cast<KUN_KOTEK uint32_t>(this->m_gizmo_mesh.m_indices.size())))
	{
		if (!this->m_gizmo_resource_warning)
		{
			KOTEK_MESSAGE_WARNING("[sokol]: gizmo pipeline creation failed");
			this->m_gizmo_resource_warning = true;
		}
		return;
	}

	const int window_width = this->m_p_sokol_device->GetWidth();
	const int window_height = this->m_p_sokol_device->GetHeight();
	if (window_width <= 0 || window_height <= 0)
		return;
	float perspective_view[16];
	float perspective_projection[16];
	if (!this->resolve_editor_camera(perspective_view, perspective_projection))
	{
		zircon_build_default_orbit_view_projection(perspective_view,
			perspective_projection,
			static_cast<float>(window_width) / static_cast<float>(window_height),
			sokol_homogeneous_depth());
	}
	const auto& position = p_transform->get_position();
	const float origin[3] = {position.x(), position.y(), position.z()};
	const auto& overlay = p_session->get_ui_state()->get_gizmo_overlay_state();
	if (overlay.m_mode <= static_cast<KUN_KOTEK uint8_t>(
			no_streaming::eZirconRenderPassGizmoMode::kScale))
		this->m_gizmo_mode = static_cast<no_streaming::eZirconRenderPassGizmoMode>(
			overlay.m_mode);
	zircon_editor_modelling_state_t fallback_state{};
	const zircon_editor_modelling_state_t* p_state =
		&p_session->get_ui_state()->get_modelling_state();
	(void)fallback_state;
	KOTEK_CPP_KEYWORD_CONSTEXPR float axis_colors[3][3] = {
		{0.86f, 0.22f, 0.22f}, {0.25f, 0.75f, 0.25f}, {0.25f, 0.45f, 0.95f}};
	KOTEK_CPP_KEYWORD_CONSTEXPR float center_color[3] = {0.95f, 0.85f, 0.30f};
	const auto* p_handles = no_streaming::zircon_gizmo_get_draw_handles();

	for (KUN_KOTEK uint8_t viewport = 0;
		 viewport < zircon_editor_active_viewport_count(*p_state); ++viewport)
	{
		KUN_KOTEK uint16_t x = 0, y = 0, width = 0, height = 0;
		if (!zircon_editor_viewport_rect(*p_state, viewport,
			static_cast<KUN_KOTEK uint16_t>(window_width),
			static_cast<KUN_KOTEK uint16_t>(window_height), x, y, width, height))
			continue;
		float view[16];
		float projection[16];
		if (!resolve_editor_viewport_view_projection(*p_state, viewport, width,
			height, perspective_view, perspective_projection, view, projection))
			continue;
		float camera_position[3];
		compute_camera_position(view, camera_position);
		const float gizmo_scale = no_streaming::zircon_gizmo_compute_screen_scale(
			camera_position, origin, projection[5], static_cast<float>(height));
		float view_projection[16];
		compose_view_projection(view, projection, view_projection);

		for (KUN_KOTEK uint8_t handle_index = 0;
			 handle_index < no_streaming::zircon_gizmo_draw_handle_count; ++handle_index)
		{
			const auto& handle = p_handles[handle_index];
			if (handle.m_mode != this->m_gizmo_mode)
				continue;
			float model[16];
			handle.m_pfn_build_model(handle.m_axis_a, handle.m_axis_b,
				origin, gizmo_scale, model);
			const float* p_base_color = center_color;
			if (handle.m_class == no_streaming::eZirconRenderPassGizmoHandleClass::kPlane)
			{
				KUN_KOTEK uint8_t normal_axis = 0;
				for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
				{
					if (axis != handle.m_axis_a && axis != handle.m_axis_b)
					{
						normal_axis = axis;
						break;
					}
				}
				p_base_color = axis_colors[normal_axis];
			}
			else if (handle.m_axis_a != no_streaming::zircon_kGizmoAxisNone)
				p_base_color = axis_colors[handle.m_axis_a];

			KUN_KOTEK KUN_RENDER sokol::ktkRenderSokolUnlitParams params{};
			KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f mvp;
			KUN_KOTEK KUN_KTK KUN_MATH matrix4x4f model_matrix;
			copy_matrix(view_projection, mvp.data());
			copy_matrix(model, model_matrix.data());
			mvp *= model_matrix;
			copy_matrix(mvp.data(), params.m_model_view_projection);
			params.m_color[0] = p_base_color[0];
			params.m_color[1] = p_base_color[1];
			params.m_color[2] = p_base_color[2];
			params.m_color[3] = handle.m_class ==
				no_streaming::eZirconRenderPassGizmoHandleClass::kPlane
				? zircon_DEF_RENDER_PASS_GIZMO_QUAD_ALPHA : 1.0f;
			const auto& section = this->m_gizmo_mesh.m_sections[
				static_cast<KUN_KOTEK uint8_t>(handle.m_mesh_section)];
			this->m_p_sokol_device->Draw_Gizmo(params, section.m_index_offset,
				section.m_index_count, x, y, width, height);
		}
	}
	this->m_p_sokol_device->Reset_Viewport();
}

void zircon_renderer_bgfx::draw_scene_grid(void) noexcept
{
	if (!this->m_p_sokol_device || !this->m_p_session_editor_manager ||
		!this->is_render_pass_enabled("editor_grid"))
		return;
	const auto vertex_shader = zircon_sokol_grid_vs();
	const auto fragment_shader = zircon_sokol_grid_fs();
	if (!this->m_p_sokol_device->Is_Grid_Ready() &&
		!this->m_p_sokol_device->Initialize_Grid(vertex_shader.m_data,
			vertex_shader.m_size, fragment_shader.m_data, fragment_shader.m_size))
	{
		if (!this->m_grid_resource_warning)
		{
			KOTEK_MESSAGE_WARNING("[sokol]: grid pipeline creation failed");
			this->m_grid_resource_warning = true;
		}
		return;
	}

	zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
		this->m_p_session_editor_manager->get_current_session_id());
	zircon_editor_modelling_state_t fallback_state{};
	const zircon_editor_modelling_state_t* p_state =
		p_session && p_session->get_ui_state()
			? &p_session->get_ui_state()->get_modelling_state() : &fallback_state;
	if (!p_state->m_is_grid_visible)
		return;
	const int window_width = this->m_p_sokol_device->GetWidth();
	const int window_height = this->m_p_sokol_device->GetHeight();
	if (window_width <= 0 || window_height <= 0)
		return;

	float perspective_view[16];
	float perspective_projection[16];
	if (!this->resolve_editor_camera(perspective_view, perspective_projection))
	{
		zircon_build_default_orbit_view_projection(perspective_view,
			perspective_projection,
			static_cast<float>(window_width) / static_cast<float>(window_height),
			sokol_homogeneous_depth());
	}

	for (KUN_KOTEK uint8_t viewport = 0;
		viewport < zircon_editor_active_viewport_count(*p_state); ++viewport)
	{
		KUN_KOTEK uint16_t x = 0, y = 0, width = 0, height = 0;
		if (!zircon_editor_viewport_rect(*p_state, viewport,
			static_cast<KUN_KOTEK uint16_t>(window_width),
			static_cast<KUN_KOTEK uint16_t>(window_height), x, y, width, height) ||
			width == 0 || height == 0)
			continue;

		const eZirconEditorViewportKind kind =
			zircon_editor_viewport_kind(*p_state, viewport);
		KUN_KOTEK KUN_RENDER sokol::ktkRenderSokolGridParams params{};
		if (kind == eZirconEditorViewportKind::kPerspective)
		{
			copy_matrix(perspective_view, params.m_inverse_view_projection);
			float view[16];
			float projection[16];
			copy_matrix(perspective_view, view);
			copy_matrix(perspective_projection, projection);
			build_inverse_view_projection(view, projection,
				params.m_inverse_view_projection);
		}
		else
		{
			float view[16];
			float projection[16];
			const float aspect = static_cast<float>(width) / static_cast<float>(height);
			build_orthographic_matrices(kind, p_state->m_orthographic_extent,
				aspect, sokol_homogeneous_depth(), view, projection);
			build_inverse_view_projection(view, projection,
				params.m_inverse_view_projection);
			const float extent_x = p_state->m_orthographic_extent * aspect;
			const float extent_y = p_state->m_orthographic_extent;
			for (KUN_KOTEK uint8_t axis = 0; axis < 3; ++axis)
			{
				params.m_right[axis] = view[axis * 4] * extent_x;
				params.m_up[axis] = view[axis * 4 + 1] * extent_y;
				params.m_forward[axis] = -view[axis * 4 + 2];
			}
			params.m_projection[0] = 1.0f;
			params.m_projection[1] = extent_x;
			params.m_projection[2] = extent_y;
			params.m_projection[3] =
				(kind == eZirconEditorViewportKind::kFront ||
					kind == eZirconEditorViewportKind::kBack) ? 1.0f :
				((kind == eZirconEditorViewportKind::kLeft ||
					kind == eZirconEditorViewportKind::kRight) ? 2.0f : 0.0f);
			// Keep the perspective matrices independent from orthographic rays.
			float camera_view[16];
			copy_matrix(view, camera_view);
			compute_camera_position(camera_view, params.m_camera_position);
			params.m_camera_position[3] = 1.0f;
			this->m_p_sokol_device->Draw_Grid(params, x, y, width, height);
			continue;
		}
		compute_camera_position(perspective_view, params.m_camera_position);
		params.m_camera_position[3] = 1.0f;
		this->m_p_sokol_device->Draw_Grid(params, x, y, width, height);
	}
	this->m_p_sokol_device->Reset_Viewport();
}

void zircon_renderer_bgfx::draw_editor_ui(void) noexcept
{
	if (!this->m_p_main_manager || !this->m_p_session_editor_manager ||
		!this->m_p_sokol_device || !this->m_p_sokol_device->Is_Initialized())
		return;

	auto* p_wrapper = this->m_p_main_manager->Get_ImguiWrapper();
	zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
		this->m_p_session_editor_manager->get_current_session_id());
	if (!p_wrapper || !p_session)
		return;

	if (!this->m_imgui_initialized)
	{
		p_wrapper->DebugCheckVersionAndDataLayout(IMGUI_VERSION, sizeof(ImGuiIO),
			sizeof(ImGuiStyle), sizeof(ImVec2), sizeof(ImVec4), sizeof(ImDrawVert),
			sizeof(ImDrawIdx));
		this->m_p_main_manager->GetFileSystem()->Make_Path(this->m_imgui_ini_path,
			KUN_KOTEK KUN_CORE eFolderIndex::kFolderIndex_DataUser_SDK_Settings);
		this->m_imgui_ini_path += "/imgui.ini";
		this->m_p_sokol_device->Setup_Imgui(this->m_imgui_ini_path.c_str());
		// simgui creates the context in the render device's module. Share that
		// exact context with the wrapper's module instead of leaving two
		// module-local GImGui pointers out of sync (static framework + game.ktk).
		ImGuiContext* p_context = static_cast<ImGuiContext*>(
			this->m_p_sokol_device->Get_ImguiContext());
		if (!p_context)
			return;
		p_wrapper->SetCurrentContext(p_context);
		p_wrapper->Get_ContextManager()->AdoptDefaultContext(p_context);
		p_wrapper->GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		if (!p_wrapper->ImGui_InitForOther(
				this->m_p_main_manager->GetGameManager()->GetWindowHandle(), true))
		{
			this->m_p_sokol_device->Shutdown_Imgui();
			return;
		}
		this->m_imgui_initialized = true;
	}

	this->m_p_sokol_device->Begin_DefaultPass();
	this->draw_scene_grid();
	this->draw_scene_models(true);
	this->draw_scene_csg();
	this->draw_scene_gizmo();
	if (this->is_render_pass_enabled("editor_imgui"))
	{
		p_wrapper->ImGui_NewFramePlatform();
		this->m_p_sokol_device->NewFrame_Imgui();

		if (p_wrapper->IsKeyPressed(ImGuiKey_Escape, false))
		{
			const char* p_consumer = nullptr;
			p_session->get_cancel_arbiter()->handle_cancel(&p_consumer);
		}

		zircon_ui_test_harness* p_harness = p_session->get_ui_test_harness();
		if (p_harness && p_harness->is_active())
			p_harness->on_frame_pre_draw(p_wrapper, p_session, this->m_p_main_manager);

		for (KUN_KOTEK uint8_t index = 0;
			 index < p_session->get_imgui_ui_element_count(); ++index)
		{
			auto* p_element = p_session->get_imgui_ui_element_at(index);
			if (p_element)
				p_element->Draw(this->m_p_main_manager);
		}
		this->m_p_sokol_device->Render_Imgui();
	}
	this->m_p_sokol_device->End_DefaultPass();
}

void zircon_renderer_bgfx::shutdown_editor_ui(void) noexcept
{
	if (!this->m_imgui_initialized || !this->m_p_main_manager)
		return;
	auto* p_wrapper = this->m_p_main_manager->Get_ImguiWrapper();
	if (p_wrapper)
		p_wrapper->ImGui_ShutdownPlatform();
	if (this->m_p_sokol_device)
		this->m_p_sokol_device->Shutdown_Imgui();
	if (p_wrapper)
	{
		p_wrapper->SetCurrentContext(nullptr);
		p_wrapper->Get_ContextManager()->AdoptDefaultContext(nullptr);
	}
	this->m_imgui_initialized = false;
}

#endif // KOTEK_USE_RENDER_SOKOL
