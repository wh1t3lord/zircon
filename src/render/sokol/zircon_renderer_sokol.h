#pragma once

#include "../../core/zircon_editor_renderer_interface.h"
// Backend-neutral CSG/gizmo contracts shared with the bgfx executor.
#include "../bgfx/passes/no_streaming/zircon_render_csg_editor_sync.h"
#include "../bgfx/passes/no_streaming/zircon_render_gizmo_draw.h"
#include <kotek.render.sokol/include/kotek_render_device.h>

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
class ktkIRenderResourceManager;
class ktkWindowConsole;
class ktkConsole;
KOTEK_END_NAMESPACE_CORE

KOTEK_BEGIN_NAMESPACE_RENDER
KOTEK_BEGIN_NAMESPACE_RENDER_BGFX
class ktkRenderGraphSimplifiedRenderPass;
KOTEK_END_NAMESPACE_RENDER_BGFX
KOTEK_END_NAMESPACE_RENDER
KOTEK_END_NAMESPACE_KOTEK

class zircon_session_editor_manager;
class zircon_session_game_manager;

#define ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT 2
#define zircon_DEF_RENDERER_LEGACY_MAX_ENTITY_SCAN_COUNT 256

using zircon_render_pass_create_pfn_t =
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* (*)(
		const char* p_pass_name);
using zircon_render_pass_destroy_pfn_t = void (*)(
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* p_pass);
using zircon_passlib_get_count_pfn_t = unsigned (*)(void);
using zircon_passlib_get_name_pfn_t = const char* (*)(unsigned);
using zircon_render_pass_create_seam_pfn_t =
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* (*)(
		void* p_owner, const char* p_pass_name);
using zircon_render_pass_destroy_seam_pfn_t = void (*)(void* p_owner,
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* p_pass);

struct zircon_render_graph_simplified_bgfx_info_t
{
	bool in_use{};
	bool is_game_session{};
	bool initialized{};
	bool presented{};
	KUN_KOTEK uint8_t session_id{};
	bool rebuild_pending{};
	KUN_KOTEK static_vector_t<KUN_KOTEK static_cstring_t<
		ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT> pass_names;
	KUN_KOTEK static_vector_t<bool,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT> pass_enabled;
	KUN_KOTEK static_vector_t<bool,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
		pass_restore_on_escape;
};

bool zircon_is_render_pass_essential(const char* p_pass_name) noexcept;
void zircon_set_render_pass_enabled_with_recovery(
	zircon_render_graph_simplified_bgfx_info_t& info,
	KUN_KOTEK uint8_t pass_index, bool enabled) noexcept;
KUN_KOTEK uint8_t zircon_restore_essential_render_passes(
	zircon_render_graph_simplified_bgfx_info_t* p_infos,
	KUN_KOTEK uint8_t info_count) noexcept;
void zircon_build_default_orbit_view_projection(float* p_out_view,
	float* p_out_projection, float aspect_ratio,
	bool homogeneous_depth) noexcept;
const char* zircon_sokol_get_backend_name(void) noexcept;
bool zircon_sokol_uses_homogeneous_depth(void) noexcept;
void zircon_legacy_compose_inverse_view_projection(const float* p_view,
	const float* p_projection, float* p_out_inverse) noexcept;
bool zircon_legacy_compute_world_ray(const float* p_inverse_view_projection,
	float ndc_x, float ndc_y, float* p_out_near, float* p_out_far) noexcept;
void zircon_legacy_compute_camera_position(
	const float* p_view, float* p_out_position) noexcept;

// Native-v120 no-dependency renderer. It owns graph metadata and drives the
// real editor UI, but does not expose bgfx/NRI types or require their SDKs.
class zircon_renderer_bgfx
	: public KUN_KOTEK KUN_CORE ktkIRenderer,
	  public zircon_editor_renderer_interface
{
public:
	zircon_renderer_bgfx(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);
	~zircon_renderer_bgfx(void);

	void Initialize(KUN_KOTEK KUN_CORE ktkWindowConsole* p_console,
		KUN_KOTEK KUN_CORE ktkConsole* p_con,
		zircon_session_game_manager* p_session_game_manager,
		zircon_session_editor_manager* p_session_editor_manager);
	void Shutdown(void) override;
	void draw() override;
	void Resize() override;
	const char* Get_Name(void) const noexcept override;

	bool is_render_graph_presented(KUN_KOTEK uint8_t render_graph_id) const;
	bool is_render_graph_initialized(KUN_KOTEK uint8_t render_graph_id) const;
	bool is_render_graph_for_session_editor(KUN_KOTEK uint8_t id) const;
	bool is_render_graph_for_session_game(KUN_KOTEK uint8_t id) const;
	KUN_KOTEK uint8_t create_render_graph(KUN_KOTEK uint8_t session_id,
		bool is_game_session,
		KUN_KOTEK static_vector_t<KUN_KOTEK KUN_RENDER
			bgfx::ktkRenderGraphSimplifiedRenderPass*,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>& passes,
		const KUN_KOTEK static_vector_t<KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>& names);
	void initialize_render_graph(KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_render_resource_manager,
		zircon_session_game_manager* p_manager_game_session,
		zircon_session_editor_manager* p_manager_editor_session);
	void set_current_render_graph(KUN_KOTEK uint8_t render_graph_id);
	void set_render_pass_create_callback(
		zircon_render_pass_create_seam_pfn_t pfn_create, void* p_owner) noexcept;
	void set_render_pass_destroy_callback(
		zircon_render_pass_destroy_seam_pfn_t pfn_destroy, void* p_owner) noexcept;
	void initialize_pass_library(bool prefer_shared_library,
		zircon_render_pass_create_pfn_t p_static_create,
		zircon_render_pass_destroy_pfn_t p_static_destroy,
		zircon_passlib_get_count_pfn_t p_static_get_count,
		zircon_passlib_get_name_pfn_t p_static_get_name) noexcept;
	KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
	create_render_pass(const char* p_pass_name) noexcept;
	void request_pass_library_reload(void) noexcept;

	KUN_KOTEK uint32_t get_pass_library_registry_generation(
		void) const noexcept override;
	bool get_pass_library_registry(const char* const*& out_p_editor_pass_names,
		KUN_KOTEK uint8_t& out_editor_pass_count,
		const char* const*& out_p_game_pass_names,
		KUN_KOTEK uint8_t& out_game_pass_count) const noexcept override;
	bool get_pass_library_status(eZirconRenderPassLibraryStatus& out_status,
		const char*& out_p_message) const noexcept override;
	KUN_KOTEK uint8_t get_render_graph_count(void) const noexcept override;
	KUN_KOTEK uint8_t get_render_graph_id_for_session_kind(
		bool is_game_session) const noexcept override;
	KUN_KOTEK uint8_t get_render_graph_pass_count(
		KUN_KOTEK uint8_t render_graph_id) const noexcept override;
	const char* get_render_graph_pass_name(KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK uint8_t pass_index) const noexcept override;
	bool is_render_graph_pass_enabled(KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK uint8_t pass_index) const noexcept override;
	void set_render_pass_enabled(KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK uint8_t pass_index, bool enabled) noexcept override;
	void request_render_pass_add(KUN_KOTEK uint8_t render_graph_id,
		const char* p_pass_name) noexcept override;
	void request_render_pass_remove(KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK uint8_t pass_index) noexcept override;
	void request_render_pass_move(KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK uint8_t pass_index, bool move_up) noexcept override;
	bool get_editor_gpu_stats(
		zircon_editor_gpu_stats_t& out_stats) const noexcept override;
	void build_default_orbit_view_projection(float* p_out_view,
		float* p_out_projection, float aspect_ratio) const noexcept override;

private:
	zircon_render_graph_simplified_bgfx_info_t* find_graph(KUN_KOTEK uint8_t id);
	const zircon_render_graph_simplified_bgfx_info_t* find_graph(
		KUN_KOTEK uint8_t id) const;
	void draw_editor_ui(void) noexcept;
	void draw_game_scene(void) noexcept;
	void draw_scene_grid(void) noexcept;
	void draw_scene_models(bool editor_session) noexcept;
	void draw_scene_csg(void) noexcept;
	void upload_csg_pool(void) noexcept;
	void draw_scene_gizmo(void) noexcept;
	bool resolve_editor_camera(float* p_out_view, float* p_out_projection) noexcept;
	bool is_render_pass_enabled(const char* p_name_part) const noexcept;
	void shutdown_editor_ui(void) noexcept;

private:
	KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager;
	zircon_session_game_manager* m_p_session_game_manager;
	zircon_session_editor_manager* m_p_session_editor_manager;
	KUN_KOTEK uint8_t m_current_render_graph_id;
	KUN_KOTEK static_vector_t<zircon_render_graph_simplified_bgfx_info_t,
		ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT> m_render_graphs;
	zircon_render_pass_create_seam_pfn_t m_pfn_create_render_pass{};
	zircon_render_pass_destroy_seam_pfn_t m_pfn_destroy_render_pass{};
	void* m_p_pass_seam_owner{};
	KUN_KOTEK KUN_RENDER sokol::ktkRenderDevice* m_p_sokol_device{};
	bool m_imgui_initialized{};
	bool m_grid_resource_warning{};
	bool m_model_resource_warning{};
	bool m_game_model_draw_logged{};
	zircon_render_csg_editor_pool m_csg_pool;
	zircon_csg_editor_sync_scratch_t m_csg_sync_scratch;
	KUN_KOTEK static_vector_t<KUN_KOTEK uint32_t,
		zircon_DEF_RENDER_CSG_EDITOR_POOL_MAX_INDICES * 2>
		m_csg_line_indices;
	bool m_csg_pool_initialized{};
	bool m_csg_resource_warning{};
	no_streaming::zircon_gizmo_mesh_data_t m_gizmo_mesh;
	bool m_gizmo_mesh_initialized{};
	bool m_gizmo_resource_warning{};
	no_streaming::eZirconRenderPassGizmoMode m_gizmo_mode{
		no_streaming::eZirconRenderPassGizmoMode::kTranslate};
	KUN_KOTEK static_path_t m_imgui_ini_path;
	eZirconRenderPassLibraryStatus m_reload_status{
		eZirconRenderPassLibraryStatus::kIdle};
	KUN_KOTEK static_cstring_t<128> m_reload_message;
};
