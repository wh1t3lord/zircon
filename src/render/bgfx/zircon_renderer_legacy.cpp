#include "zircon_renderer_legacy.h"

#if defined(KOTEK_USE_RENDER_SOKOL)

#include "../../core/zircon_config.h"
#include "../../editor/session/zircon_session_editor.h"
#include "../../editor/session/zircon_session_editor_manager.h"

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
	(void)aspect_ratio;
	(void)homogeneous_depth;
	write_identity(p_out_view);
	write_identity(p_out_projection);
}

zircon_renderer_bgfx::zircon_renderer_bgfx(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) :
	m_p_main_manager{p_main_manager}, m_p_session_game_manager{},
	m_p_session_editor_manager{}, m_current_render_graph_id{k_invalid_graph_id},
	m_p_sokol_device{static_cast<KUN_KOTEK KUN_RENDER sokol::ktkRenderDevice*>(
		p_main_manager ? p_main_manager->getRenderDevice() : nullptr)}
{
	this->m_render_graphs.reserve(ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT);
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

	if (zircon_render_graph_simplified_bgfx_info_t* p_info =
			this->find_graph(this->m_current_render_graph_id))
		p_info->presented = true;

	this->draw_editor_ui();
}

void zircon_renderer_bgfx::Resize() {}

const char* zircon_renderer_bgfx::Get_Name(void) const noexcept
{
	return "SOKOL_D3D11";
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
		p_out_view, p_out_projection, aspect_ratio, false);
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
