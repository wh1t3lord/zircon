#if !defined(KOTEK_USE_RENDER_SOKOL)
#include "zircon_renderer.h"

#include <cstring>

#include "../../core/zircon_config.h"
#include "../../editor/session/zircon_session_editor.h"
#include "../../editor/session/zircon_session_editor_manager.h"

// pass bases (complete types for the dynamic_casts in
// initialize_render_graph); concrete passes live in the
// zircon.render.passes.bgfx project and reach the graphs through
// zircon_game_manager + the generated pass factory
#include "zircon_render_graph_pass.h"
#include "zircon_render_graph_pass_editor.h"

#include <kotek.render.bgfx/include/kotek_render_device.h>
#include <kotek.render.bgfx/include/kotek_render_resource_manager.h>

// todo: move to config please (a compile-time constant — a #define, not
// a static-storage variable, per the 2026-08-02 rule)
#define ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID \
	(KUN_KOTEK uint8_t(-1))

zircon_renderer_bgfx::zircon_renderer_bgfx(
	KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager) :
	m_previous_render_graph_id{ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID},
	m_p_main_manager{p_main_manager}, m_p_session_game_manager{},
	m_p_session_editor_manager{},
	m_p_render_device{static_cast<KUN_KOTEK KUN_RENDER bgfx::ktkRenderDevice*>(
		p_main_manager->getRenderDevice())},
	m_p_render_resource_manager{}, m_p_current_render_graph{}
{
	this->m_render_graphs.reserve(
		ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT);
}

zircon_renderer_bgfx::~zircon_renderer_bgfx(void) {}

void zircon_renderer_bgfx::Initialize(KUN_KOTEK KUN_CORE ktkWindowConsole* p_console,
	KUN_KOTEK KUN_CORE ktkConsole* p_con,
	zircon_session_game_manager* p_manager_game_session,
	zircon_session_editor_manager* p_manager_editor_session)
{
#ifdef KOTEK_USE_SDK_IMGUI
	KOTEK_ASSERT(p_manager_editor_session,
		"expected to valid editor session manager pointer");
	this->m_p_session_editor_manager = p_manager_editor_session;
#endif

	this->m_p_session_game_manager = p_manager_game_session;

	this->initialize_extensions(p_con);

	this->m_p_render_resource_manager =
		this->m_p_main_manager->GetRenderResourceManager();
}

void zircon_renderer_bgfx::Shutdown(void)
{
	this->destroy_render_graphs();

	// every pass is destroyed by now (through the library's own destroy
	// in the dev configuration) — the pass library itself can unload
	this->m_pass_library_manager.Shutdown();
}

void zircon_renderer_bgfx::draw()
{
	// This path lives outside every pass: ESC must still recover the UI
	// after the UI pass itself was disabled through the Render Passes window.
	if (this->m_p_main_manager)
	{
		KUN_KOTEK KUN_CORE ktkIInput* p_input = this->m_p_main_manager->Get_Input();

		if (p_input)
		{
			constexpr auto key = KUN_KOTEK KUN_CORE eInputAllKeys::kCK_KEY_ESCAPE;

			if (p_input->Is_KeyPressed(
					p_input->Get_ControllerTypeByKey(key), key))
			{
				const KUN_KOTEK uint8_t restored_count =
					zircon_restore_essential_render_passes(
						this->m_render_graphs.data(),
						static_cast<KUN_KOTEK uint8_t>(
							this->m_render_graphs.size()));

				if (restored_count)
				{
					KOTEK_MESSAGE(
						"[render]: ESC restored {} essential pass(es)",
						restored_count);
				}
			}
		}
	}

	this->Begin();

#ifdef KOTEK_USE_SDK_IMGUI
	// The UI-test timeline continues through probe-only Play frames on every
	// backend, just as it does through the editor's normal ImGui frames.
	if (this->m_previous_render_graph_id !=
			ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID &&
		this->m_render_graphs[this->m_previous_render_graph_id].is_game_session &&
		this->m_p_session_editor_manager)
	{
		zircon_session_editor* p_session = this->m_p_session_editor_manager->get_session(
			this->m_p_session_editor_manager->get_current_session_id());
		zircon_ui_test_harness* p_harness = p_session ? p_session->get_ui_test_harness()
			: nullptr;
		if (p_harness && p_harness->is_active())
			p_harness->on_frame_pre_draw(this->m_p_main_manager->Get_ImguiWrapper(),
				p_session, this->m_p_main_manager);
	}
#endif

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	// the pass-library hot-reload (task Z3 P3b) runs at the very top of
	// the frame, before any pass and while the GPU is idle — never
	// mid-pass
	this->process_pending_pass_library_reload();
#endif

	// updating all stuff for uploading...
	this->m_p_render_resource_manager->Update();

	// structural pass-set edits from the Render Passes window (Z3 P2a)
	// run at the frame boundary, before any pass of this frame — the
	// window itself executes inside a pass's OnUpdate, where deleting
	// passes would pull the rug from under the running pass
	this->process_pending_render_graph_rebuilds();

	if (this->m_p_current_render_graph)
	{
		if (this->m_p_current_render_graph->Is_Initialized())
		{
			// the slot info of the current graph carries the per-pass
			// skip flags; find it by pointer identity (2 slots max)
			const zircon_render_graph_simplified_bgfx_info_t*
				p_current_info = nullptr;

			for (const auto& info : this->m_render_graphs)
			{
				if (&info.graph == this->m_p_current_render_graph)
				{
					p_current_info = &info;
					break;
				}
			}

			KOTEK_ASSERT(p_current_info,
				"the current render graph must belong to one of the "
				"renderer slots");

			// mirror ktkRenderGraphSimplified::Update_All/Render_All
			// semantics exactly — the previous-pass pointer and the
			// queue id advance for EVERY slot, disabled or not — so a
			// fully-enabled graph behaves byte-identically to
			// Update_All(); Render_All(); only the disabled passes'
			// OnUpdate/OnRender calls are skipped
			if (p_current_info)
			{
				auto& passes = this->m_p_current_render_graph->Get_Passes();

				KOTEK_ASSERT(
					p_current_info->pass_enabled.size() == passes.size(),
					"skip flags must align with the graph's passes "
					"({} vs {}) — create_render_graph/"
					"rebuild_render_graph keep them in sync",
					p_current_info->pass_enabled.size(), passes.size());

				KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
					p_previous_pass{};
				KUN_KOTEK KUN_KTK uint32_t id{};
				KUN_KOTEK KUN_KTK size_t pass_index{};

				for (KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
						 p_pass : passes)
				{
					if (p_pass && pass_index <
							p_current_info->pass_enabled.size() &&
						p_current_info->pass_enabled[pass_index])
					{
						p_pass->OnUpdate(p_previous_pass, id);
					}

					p_previous_pass = p_pass;
					++id;
					++pass_index;
				}

				p_previous_pass = nullptr;
				id = 0;
				pass_index = 0;

				for (KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
						 p_pass : passes)
				{
					if (p_pass && pass_index <
							p_current_info->pass_enabled.size() &&
						p_current_info->pass_enabled[pass_index])
					{
						p_pass->OnRender(p_previous_pass, id);
					}

					p_previous_pass = p_pass;
					++id;
					++pass_index;
				}
			}
		}
	}

	this->End();
}

void zircon_renderer_bgfx::Resize() {}

const char* zircon_renderer_bgfx::Get_Name(void) const noexcept
{
	return KUN_KOTEK kRenderer_BGFX_Name;
}

bool zircon_renderer_bgfx::is_render_graph_presented(
	KUN_KOTEK uint8_t render_graph_id) const
{
	bool result{};

	result = this->m_render_graphs.size() > render_graph_id;

	return result;
}

bool zircon_renderer_bgfx::is_render_graph_initialized(
	KUN_KOTEK uint8_t render_graph_id) const
{
	bool result{};

	result = this->is_render_graph_presented(render_graph_id);

	KOTEK_ASSERT(
		result, "render graph by id: {} wasn't presented in renderer!");

	if (result)
	{
		result = this->m_render_graphs[render_graph_id].graph.Is_Initialized();
	}

	return result;
}

bool zircon_renderer_bgfx::is_render_graph_for_session_editor(
	KUN_KOTEK uint8_t render_graph_id) const
{
	bool result{};

	result = this->is_render_graph_presented(render_graph_id);
	KOTEK_ASSERT(
		result, "render graph by id {} must be presented in renderer!");

	if (result)
	{
		result =
			this->m_render_graphs[render_graph_id].is_game_session == false;
	}

	return result;
}

bool zircon_renderer_bgfx::is_render_graph_for_session_game(
	KUN_KOTEK uint8_t render_graph_id) const
{
	return !(this->is_render_graph_for_session_editor(render_graph_id));
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::create_render_graph(
	KUN_KOTEK uint8_t session_id, bool is_game_session,
	KUN_KOTEK static_vector_t<
		KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>& passes,
	const KUN_KOTEK static_vector_t<
		KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>&
		pass_names)
{
	if (this->m_render_graphs.size() ==
		ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT)
	{
		KOTEK_MESSAGE_WARNING("you can't add more render graph due to limit, "
							  "max amount is {} current amount is {}",
			ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT,
			this->m_render_graphs.size());

		return ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID;
	}

	KOTEK_ASSERT(passes.size() == pass_names.size(),
		"every created pass must carry its registered class name ({} "
		"passes vs {} names) — the slot stores the names for the Render "
		"Passes window (Z3 P2a)",
		passes.size(), pass_names.size());

	KUN_KOTEK uint8_t render_graph_id = this->m_render_graphs.size();
	this->m_render_graphs.push_back(
		zircon_render_graph_simplified_bgfx_info_t());

	zircon_render_graph_simplified_bgfx_info_t& info =
		this->m_render_graphs[render_graph_id];

	info.session_id = session_id;
	info.in_use = false;
	info.is_game_session = is_game_session;

	info.pass_names = pass_names;

	// every pass starts enabled (the window's checkboxes flip these
	// skip flags at runtime)
	info.pass_enabled.assign(pass_names.size(), true);
	info.pass_restore_on_escape.assign(pass_names.size(), false);

	info.graph.Add_Passes(passes);

#ifdef KOTEK_DEBUG
	KOTEK_MESSAGE("created render graph for session_{}#{}", session_id,
		is_game_session ? "game" : "editor");

	// the ordered pass set: the creation order IS the execution order
	// (the queue id) — traced so a boot log proves what a session
	// renders and in which sequence
	KUN_KOTEK uint8_t pass_index = 0;

	for (const auto& pass_name : info.pass_names)
	{
		KOTEK_MESSAGE("render graph #{} pass[{}]: {}", render_graph_id,
			pass_index, pass_name.c_str());

		++pass_index;
	}
#endif

	return render_graph_id;
}

void zircon_renderer_bgfx::initialize_render_graph(
	KUN_KOTEK uint8_t render_graph_id, KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
	KUN_KOTEK KUN_CORE ktkIRenderResourceManager* p_render_resource_manager,
	zircon_session_game_manager* p_manager_game_session,
	zircon_session_editor_manager* p_manager_editor_session)
{
	bool is_presented = this->is_render_graph_presented(render_graph_id);

	KOTEK_ASSERT(p_manager_game_session, "pass a valid game session manager!");
	KOTEK_ASSERT(
		p_manager_editor_session, "pass a valid editor session manager!");

	KOTEK_ASSERT(is_presented, "render graph is not presented!");

	if (is_presented)
	{
		KOTEK_ASSERT(!this->is_render_graph_initialized(render_graph_id),
			"you try to initialize an already initialized graph#{}",
			render_graph_id);

		auto& info = this->m_render_graphs[render_graph_id];

		const auto& passes = info.graph.Get_Passes();

		// user pre-initialization with user defined initialization where by
		// design we can't and don't want to use interfaces or something else in
		// order to call our "native" with user defined classes and structs
		for (KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* p_pass :
			passes)
		{
			KOTEK_ASSERT(p_pass, "must be valid!");

			constexpr const char* _kDebugNameZirconRenderGraphPass =
				"zircon_render_graph_pass";
			constexpr const char* _kDebugNameZirconRenderGraphPassEditor =
				"zircon_render_graph_pass_editor";

			KOTEK_ASSERT(info.is_game_session
					? !!(dynamic_cast<zircon_render_graph_pass_bgfx*>(p_pass))
					: !!(dynamic_cast<zircon_render_graph_pass_editor_bgfx*>(
						  p_pass)),
				"failed to cast! expected type is {} for {} session",
				info.is_game_session ? _kDebugNameZirconRenderGraphPass
									 : _kDebugNameZirconRenderGraphPassEditor,
				info.is_game_session ? "game" : "editor");

			if (info.is_game_session)
			{
				zircon_render_graph_pass_bgfx* p_game_pass =
					static_cast<zircon_render_graph_pass_bgfx*>(p_pass);

				p_game_pass->OnRegisterManagers(p_manager_game_session);
			}
			else
			{
				zircon_render_graph_pass_editor_bgfx* p_editor_pass =
					static_cast<zircon_render_graph_pass_editor_bgfx*>(p_pass);

				p_editor_pass->OnRegisterManagers(p_manager_editor_session);
			}
		}

		info.graph.Initialize(p_main_manager, p_render_resource_manager);
	}
}

void zircon_renderer_bgfx::set_current_render_graph(
	KUN_KOTEK uint8_t render_graph_id)
{
	KOTEK_ASSERT(render_graph_id < this->m_render_graphs.size(),
		"something is wrong and you passed invalid id");

	this->m_p_current_render_graph =
		&this->m_render_graphs[render_graph_id].graph;

	if (this->m_previous_render_graph_id != ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID)
	{
		KOTEK_ASSERT(
			this->m_render_graphs[this->m_previous_render_graph_id].in_use,
			"must be true because you replace current that was in use!");
		this->m_render_graphs[this->m_previous_render_graph_id].in_use = false;
	}

	KOTEK_ASSERT(this->m_render_graphs[render_graph_id].in_use == false,
		"something is wrong and your logic is broken!");
	this->m_render_graphs[render_graph_id].in_use = true;

#ifdef KOTEK_DEBUG
	KOTEK_MESSAGE("set current render graph for session#{}",
		this->m_render_graphs[render_graph_id].session_id);
#endif

	this->m_previous_render_graph_id = render_graph_id;
}

void zircon_renderer_bgfx::set_render_pass_create_callback(
	zircon_render_pass_create_seam_pfn_t pfn_create,
	void* p_owner) noexcept
{
	KOTEK_ASSERT(pfn_create,
		"pass a valid pass-creation callback (the pass library manager's "
		"seam wrapper)");
	KOTEK_ASSERT(p_owner,
		"pass the seam owner (the pass library manager instance — the "
		"wrapper reaches its members through this pointer)");

	if (pfn_create)
	{
		this->m_pfn_create_render_pass = pfn_create;
		this->m_p_pass_seam_owner = p_owner;
	}
}

void zircon_renderer_bgfx::set_render_pass_destroy_callback(
	zircon_render_pass_destroy_seam_pfn_t pfn_destroy,
	void* p_owner) noexcept
{
	KOTEK_ASSERT(pfn_destroy,
		"pass a valid pass-destruction callback (the pass library's own "
		"destroy entry)");
	KOTEK_ASSERT(p_owner &&
			(p_owner == this->m_p_pass_seam_owner ||
				this->m_p_pass_seam_owner == nullptr),
		"the destroy seam must bind to the same owner as the create seam "
		"(one pass library manager per renderer)");

	if (pfn_destroy)
	{
		this->m_pfn_destroy_render_pass = pfn_destroy;
		this->m_p_pass_seam_owner = p_owner;
	}
}

void zircon_renderer_bgfx::initialize_pass_library(
	bool prefer_shared_library,
	zircon_render_pass_create_pfn_t p_static_create,
	zircon_render_pass_destroy_pfn_t p_static_destroy,
	zircon_passlib_get_count_pfn_t p_static_get_count,
	zircon_passlib_get_name_pfn_t p_static_get_name) noexcept
{
	this->m_pass_library_manager.Initialize(this, prefer_shared_library,
		p_static_create, p_static_destroy, p_static_get_count,
		p_static_get_name);
}

KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
zircon_renderer_bgfx::create_render_pass(const char* p_pass_name) noexcept
{
	KOTEK_ASSERT(this->m_pfn_create_render_pass,
		"the pass library must be initialized (initialize_pass_library) "
		"before any pass creation");

	if (!this->m_pfn_create_render_pass)
	{
		return nullptr;
	}

	return this->m_pfn_create_render_pass(
		this->m_p_pass_seam_owner, p_pass_name);
}

void zircon_renderer_bgfx::request_pass_library_reload(void) noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	this->m_pass_library_manager.request_reload();
#else
	KOTEK_MESSAGE_WARNING(
		"[passlib]: reload_render_passes is available only in a "
		"ZIRCON_GRAPHICS_DEVELOPMENT build — the passes are statically "
		"linked into this one");
#endif
}

KUN_KOTEK uint32_t
zircon_renderer_bgfx::get_pass_library_registry_generation(
	void) const noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	return this->m_pass_library_manager.get_registry_generation();
#else
	return 0;
#endif
}

bool zircon_renderer_bgfx::get_pass_library_registry(
	const char* const*& out_p_editor_pass_names,
	KUN_KOTEK uint8_t& out_editor_pass_count,
	const char* const*& out_p_game_pass_names,
	KUN_KOTEK uint8_t& out_game_pass_count) const noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	return this->m_pass_library_manager.get_registry(
		out_p_editor_pass_names, out_editor_pass_count,
		out_p_game_pass_names, out_game_pass_count);
#else
	out_p_editor_pass_names = nullptr;
	out_editor_pass_count = 0;
	out_p_game_pass_names = nullptr;
	out_game_pass_count = 0;
	return false;
#endif
}

bool zircon_renderer_bgfx::get_pass_library_status(
	eZirconRenderPassLibraryStatus& out_status,
	const char*& out_p_message) const noexcept
{
#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
	out_status = this->m_pass_library_manager.get_status();
	out_p_message = this->m_pass_library_manager.get_status_message();

	// kIdle means the window draws nothing: the initial state, or the
	// graphics_development feature is off and the swap never runs
	return out_status != eZirconRenderPassLibraryStatus::kIdle;
#else
	out_status = eZirconRenderPassLibraryStatus::kIdle;
	out_p_message = nullptr;
	return false;
#endif
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::get_render_graph_count(
	void) const noexcept
{
	return static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size());
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::get_render_graph_id_for_session_kind(
	bool is_game_session) const noexcept
{
	for (KUN_KOTEK uint8_t i = 0;
	     i < static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size()); ++i)
	{
		if (this->m_render_graphs[i].is_game_session == is_game_session)
		{
			return i;
		}
	}

	return KUN_KOTEK uint8_t(-1);
}

KUN_KOTEK uint8_t zircon_renderer_bgfx::get_render_graph_pass_count(
	KUN_KOTEK uint8_t render_graph_id) const noexcept
{
	if (render_graph_id >= this->m_render_graphs.size())
		return 0;

	return static_cast<KUN_KOTEK uint8_t>(
		this->m_render_graphs[render_graph_id].pass_names.size());
}

const char* zircon_renderer_bgfx::get_render_graph_pass_name(
	KUN_KOTEK uint8_t render_graph_id, KUN_KOTEK uint8_t pass_index) const noexcept
{
	if (render_graph_id >= this->m_render_graphs.size())
		return nullptr;

	const auto& names = this->m_render_graphs[render_graph_id].pass_names;
	return pass_index < names.size() ? names[pass_index].c_str() : nullptr;
}

bool zircon_renderer_bgfx::is_render_graph_pass_enabled(
	KUN_KOTEK uint8_t render_graph_id, KUN_KOTEK uint8_t pass_index) const noexcept
{
	if (render_graph_id >= this->m_render_graphs.size())
		return false;

	const auto& enabled = this->m_render_graphs[render_graph_id].pass_enabled;
	return pass_index < enabled.size() && enabled[pass_index];
}

void zircon_build_default_orbit_view_projection(float* p_out_view,
	float* p_out_projection, float aspect_ratio,
	bool homogeneous_depth) noexcept
{
	KOTEK_ASSERT(p_out_view, "must be valid storage");
	KOTEK_ASSERT(p_out_projection, "must be valid storage");
	KOTEK_ASSERT(aspect_ratio > 0.0f, "must be positive");

	if (p_out_view == nullptr || p_out_projection == nullptr ||
		aspect_ratio <= 0.0f)
	{
		return;
	}

	bx::mtxLookAt(p_out_view, bx::Vec3(4.0f, 3.0f, 4.0f),
		bx::Vec3(0.0f, 0.0f, 0.0f), bx::Vec3(0.0f, 1.0f, 0.0f));
	bx::mtxProj(p_out_projection, 60.0f, aspect_ratio, 0.1f, 100.0f,
		homogeneous_depth);
}

void zircon_renderer_bgfx::build_default_orbit_view_projection(
	float* p_out_view, float* p_out_projection,
	float aspect_ratio) const noexcept
{
	zircon_build_default_orbit_view_projection(p_out_view, p_out_projection,
		aspect_ratio, bgfx::getCaps()->homogeneousDepth);
}

bool zircon_renderer_bgfx::get_editor_gpu_stats(
	zircon_editor_gpu_stats_t& out_stats) const noexcept
{
	if (this->m_p_render_resource_manager == nullptr)
	{
		out_stats = {};
		return false;
	}

	return this->m_p_render_resource_manager->Get_GpuStats(out_stats);
}

bool zircon_is_render_pass_essential(const char* p_pass_name) noexcept
{
	if (!p_pass_name)
		return false;

	return KUN_KOTEK KUN_KTK strcmp(
			   p_pass_name, kZirconConfig_RenderPassEditorPresentName) == 0 ||
		KUN_KOTEK KUN_KTK strcmp(p_pass_name, kZirconConfig_RenderPassEditorImguiName) ==
			0 ||
		KUN_KOTEK KUN_KTK strcmp(p_pass_name, kZirconConfig_RenderPassGamePresentName) == 0;
}

void zircon_set_render_pass_enabled_with_recovery(
	zircon_render_graph_simplified_bgfx_info_t& info,
	KUN_KOTEK uint8_t pass_index, bool enabled) noexcept
{
	KOTEK_ASSERT(pass_index < info.pass_enabled.size() &&
			pass_index < info.pass_restore_on_escape.size() &&
			pass_index < info.pass_names.size(),
		"pass enable/recovery/name arrays must stay aligned");

	if (pass_index >= info.pass_enabled.size() ||
		pass_index >= info.pass_restore_on_escape.size() ||
		pass_index >= info.pass_names.size())
	{
		return;
	}

	info.pass_enabled[pass_index] = enabled;
	info.pass_restore_on_escape[pass_index] =
		!enabled && zircon_is_render_pass_essential(
						info.pass_names[pass_index].c_str());
}

KUN_KOTEK uint8_t zircon_restore_essential_render_passes(
	zircon_render_graph_simplified_bgfx_info_t* p_infos,
	KUN_KOTEK uint8_t info_count) noexcept
{
	if (!p_infos)
		return 0;

	KUN_KOTEK uint8_t restored_count = 0;

	for (KUN_KOTEK uint8_t info_index = 0; info_index < info_count; ++info_index)
	{
		auto& info = p_infos[info_index];

		KOTEK_ASSERT(info.pass_enabled.size() ==
				info.pass_restore_on_escape.size(),
			"pass enable/recovery arrays must stay aligned");

		if (info.pass_enabled.size() != info.pass_restore_on_escape.size())
			continue;

		for (KUN_KOTEK KUN_KTK size_t pass_index = 0;
			 pass_index < info.pass_enabled.size(); ++pass_index)
		{
			if (!info.pass_restore_on_escape[pass_index])
				continue;

			info.pass_enabled[pass_index] = true;
			info.pass_restore_on_escape[pass_index] = false;
			++restored_count;
		}
	}

	return restored_count;
}

void zircon_renderer_bgfx::set_render_pass_enabled(
	KUN_KOTEK uint8_t render_graph_id, KUN_KOTEK uint8_t pass_index,
	bool enabled) noexcept
{
	if (render_graph_id >= this->m_render_graphs.size())
	{
		KOTEK_MESSAGE_ERROR(
			"set_render_pass_enabled: render graph#{} is not presented",
			render_graph_id);
		return;
	}

	auto& info = this->m_render_graphs[render_graph_id];

	if (pass_index >= info.pass_enabled.size())
	{
		KOTEK_MESSAGE_ERROR(
			"set_render_pass_enabled: pass index {} is out of range "
			"(graph#{}, {} passes)",
			pass_index, render_graph_id, info.pass_enabled.size());
		return;
	}

	// pass_names, pass_enabled and recovery flags stay aligned even across
	// a queued structural edit, so the flip rides into the rebuild unchanged
	zircon_set_render_pass_enabled_with_recovery(info, pass_index, enabled);
}

void zircon_renderer_bgfx::request_render_pass_add(
	KUN_KOTEK uint8_t render_graph_id, const char* p_pass_name) noexcept
{
	KOTEK_ASSERT(p_pass_name && p_pass_name[0] != '\0',
		"pass a valid registered pass class name");

	if (!p_pass_name || p_pass_name[0] == '\0')
	{
		return;
	}

	if (render_graph_id >= this->m_render_graphs.size())
	{
		KOTEK_MESSAGE_ERROR(
			"request_render_pass_add: render graph#{} is not presented",
			render_graph_id);
		return;
	}

	auto& info = this->m_render_graphs[render_graph_id];

	for (const auto& name : info.pass_names)
	{
		if (name == p_pass_name)
		{
			KOTEK_MESSAGE_WARNING(
				"render pass '{}' is already in graph#{} — duplicates "
				"are not supported",
				p_pass_name, render_graph_id);
			return;
		}
	}

	if (info.pass_names.size() >= info.pass_names.capacity())
	{
		KOTEK_MESSAGE_ERROR(
			"render graph#{} pass name list is full ({}), raise "
			"KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT",
			render_graph_id, info.pass_names.capacity());
		return;
	}

	if (KUN_KOTEK KUN_KTK strlen(p_pass_name) >
		ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH)
	{
		KOTEK_MESSAGE_ERROR(
			"render pass name '{}' is too long, raise "
			"ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH",
			p_pass_name);
		return;
	}

	KUN_KOTEK static_cstring_t<ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>
		name;
	name.assign(p_pass_name);
	info.pass_names.push_back(name);
	// all per-pass arrays keep the same size at ALL times (the graph's
	// pass array catches up at the rebuild)
	info.pass_enabled.push_back(true);
	info.pass_restore_on_escape.push_back(false);
	info.rebuild_pending = true;
}

void zircon_renderer_bgfx::request_render_pass_remove(
	KUN_KOTEK uint8_t render_graph_id, KUN_KOTEK uint8_t pass_index) noexcept
{
	if (render_graph_id >= this->m_render_graphs.size())
	{
		KOTEK_MESSAGE_ERROR(
			"request_render_pass_remove: render graph#{} is not "
			"presented",
			render_graph_id);
		return;
	}

	auto& info = this->m_render_graphs[render_graph_id];

	if (pass_index >= info.pass_names.size())
	{
		KOTEK_MESSAGE_ERROR(
			"request_render_pass_remove: pass index {} is out of range "
			"(graph#{}, {} passes)",
			pass_index, render_graph_id, info.pass_names.size());
		return;
	}

	info.pass_names.erase(info.pass_names.begin() + pass_index);
	info.pass_enabled.erase(info.pass_enabled.begin() + pass_index);
	info.pass_restore_on_escape.erase(
		info.pass_restore_on_escape.begin() + pass_index);
	info.rebuild_pending = true;
}

void zircon_renderer_bgfx::request_render_pass_move(
	KUN_KOTEK uint8_t render_graph_id, KUN_KOTEK uint8_t pass_index,
	bool move_up) noexcept
{
	if (render_graph_id >= this->m_render_graphs.size())
	{
		KOTEK_MESSAGE_ERROR(
			"request_render_pass_move: render graph#{} is not presented",
			render_graph_id);
		return;
	}

	auto& info = this->m_render_graphs[render_graph_id];

	const KUN_KOTEK uint8_t pass_count =
		static_cast<KUN_KOTEK uint8_t>(info.pass_names.size());

	if (pass_index >= pass_count)
	{
		KOTEK_MESSAGE_ERROR(
			"request_render_pass_move: pass index {} is out of range "
			"(graph#{}, {} passes)",
			pass_index, render_graph_id, pass_count);
		return;
	}

	if (move_up && pass_index == 0)
	{
		return;
	}

	if (!move_up && pass_index + 1 >= pass_count)
	{
		return;
	}

	const KUN_KOTEK uint8_t swap_index =
		move_up ? pass_index - 1 : pass_index + 1;

	// manual swaps: no dependency question (etl strings move fine, but
	// a named temp is the dumbest correct form); all per-pass arrays stay
	// aligned at all times
	auto moved_name = info.pass_names[pass_index];
	info.pass_names[pass_index] = info.pass_names[swap_index];
	info.pass_names[swap_index] = moved_name;

	bool moved_enabled = info.pass_enabled[pass_index];
	info.pass_enabled[pass_index] = info.pass_enabled[swap_index];
	info.pass_enabled[swap_index] = moved_enabled;

	bool moved_recovery = info.pass_restore_on_escape[pass_index];
	info.pass_restore_on_escape[pass_index] =
		info.pass_restore_on_escape[swap_index];
	info.pass_restore_on_escape[swap_index] = moved_recovery;

	info.rebuild_pending = true;
}

void zircon_renderer_bgfx::initialize_extensions(
	KUN_KOTEK KUN_CORE ktkConsole* p_console)
{
	KOTEK_ASSERT(::bgfx::getCaps(), "bgfx has invalid getCaps() instance! (nullptr)");

	bool gpu_feature_supported =
		!!(BGFX_CAPS_COMPUTE & ::bgfx::getCaps()->supported);
	
	if (!gpu_feature_supported)
	{
		KOTEK_MESSAGE_ERROR("compute doesn't support on this gpu :( Aborting...");

		if (p_console)
		{
			p_console->Push_Command(
				static_cast<KUN_KOTEK KUN_KTK enum_base_t>(KUN_KOTEK KUN_CORE 
						eConsoleCommandIndex::kConsoleCommand_App_Close),
				{});
			return;
		}
	}

	gpu_feature_supported =
		!!(BGFX_CAPS_DRAW_INDIRECT & ::bgfx::getCaps()->supported);

	if (!gpu_feature_supported)
	{
		KOTEK_MESSAGE_ERROR(
			"draw indirect doesn't support on this gpu :( Aborting...");

		if (p_console)
		{
			p_console->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
				KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_App_Close));
		}
	}

	gpu_feature_supported =
		!!(BGFX_CAPS_INSTANCING & ::bgfx::getCaps()->supported);

	if (!gpu_feature_supported)
	{
		KOTEK_MESSAGE_ERROR(
			"instancing doesn't support on this gpu :( Aborting...");

		if (p_console)
		{
			p_console->Push_Command(static_cast<KUN_KOTEK KUN_KTK enum_base_t>(
				KUN_KOTEK KUN_CORE eConsoleCommandIndex::kConsoleCommand_App_Close));
		}
	}
}

void zircon_renderer_bgfx::Begin() noexcept {}

void zircon_renderer_bgfx::End() noexcept
{
	KUN_KOTEK KUN_CORE ktkIRenderSwapchain* p_render_swapchain =
		this->m_p_main_manager->getRenderSwapchainManager();

	p_render_swapchain->Present(
		this->m_p_main_manager, this->m_p_render_device);
}

void zircon_renderer_bgfx::destroy_render_graphs(void) noexcept
{
	for (auto& info : this->m_render_graphs)
	{
		this->shutdown_render_graph_passes(info);
	}

	this->m_render_graphs.clear();
}

void zircon_renderer_bgfx::shutdown_render_graph_passes(
	zircon_render_graph_simplified_bgfx_info_t& info) noexcept
{
	if (this->m_pfn_destroy_render_pass)
	{
		// dev configuration (task Z3 P3a): the passes belong to the pass
		// library — detach them WITHOUT deleting (the kotek graph's
		// Shutdown would delete through the base pointer from this
		// module) and let the library destroy its own objects
		KUN_KOTEK static_vector_t<
			KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
			detached_passes;

		info.graph.Detach_Passes(detached_passes);

		for (KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				 p_pass : detached_passes)
		{
			if (p_pass)
			{
				this->m_pfn_destroy_render_pass(
					this->m_p_pass_seam_owner, p_pass);
			}
		}
	}
	else
	{
		// the default configuration: the graph deletes the passes
		// itself, exactly as before the split
		info.graph.Shutdown();
	}

}

void zircon_renderer_bgfx::process_pending_render_graph_rebuilds(
	void) noexcept
{
	for (KUN_KOTEK uint8_t i = 0;
	     i < static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size()); ++i)
	{
		if (this->m_render_graphs[i].rebuild_pending)
		{
			this->m_render_graphs[i].rebuild_pending = false;
			this->rebuild_render_graph(i);
		}
	}
}

void zircon_renderer_bgfx::rebuild_render_graph(
	KUN_KOTEK uint8_t render_graph_id) noexcept
{
	KOTEK_ASSERT(render_graph_id < this->m_render_graphs.size(),
		"render graph by id {} is not presented in renderer!",
		render_graph_id);

	auto& info = this->m_render_graphs[render_graph_id];

	if (!this->m_pfn_create_render_pass)
	{
		KOTEK_MESSAGE_ERROR(
			"can't rebuild render graph#{}: no pass-creation callback "
			"was injected (zircon_game_manager must call "
			"set_render_pass_create_callback)",
			render_graph_id);
		return;
	}

	// names + skip/recovery flags move together (kept aligned by the
	// request_* edits), so both survive the rebuild
	const KUN_KOTEK static_vector_t<
		KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
		names_to_create = info.pass_names;

	const KUN_KOTEK static_vector_t<bool,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
		enabled_to_restore = info.pass_enabled;
	const KUN_KOTEK static_vector_t<bool,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
		recovery_to_restore = info.pass_restore_on_escape;

	// destroys every pass of this graph (the passes hold POD/handles
	// only, all GPU resources stay on the executor side) — the same
	// destroy-before-recreate order P3's hot-reload of the pass library
	// requires; in the dev configuration this detaches and routes the
	// destruction through the pass library's own destroy (cross-CRT +
	// unload-safety)
	this->shutdown_render_graph_passes(info);

	info.pass_names.clear();
	info.pass_enabled.clear();
	info.pass_restore_on_escape.clear();

	KUN_KOTEK static_vector_t<
		KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*,
		KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
		passes;

	for (KUN_KOTEK KUN_KTK size_t i = 0; i < names_to_create.size(); ++i)
	{
		KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass* p_pass =
			this->create_render_pass(names_to_create[i].c_str());

		if (!p_pass)
		{
			// a name the current pass library can't create (removed
			// pass, stale config) — drop it from the slot loudly
			// instead of resurrecting it on every rebuild
			KOTEK_MESSAGE_ERROR(
				"render pass '{}' is not registered in the pass "
				"library anymore — dropping it from render graph#{}",
				names_to_create[i].c_str(), render_graph_id);
			continue;
		}

		passes.push_back(p_pass);
		info.pass_names.push_back(names_to_create[i]);
		info.pass_enabled.push_back(enabled_to_restore[i]);
		info.pass_restore_on_escape.push_back(recovery_to_restore[i]);
	}

	info.graph.Add_Passes(passes);

	// the regular initialize path (mirrors the boot flow): pass-base
	// OnRegisterManagers dynamic_casts + graph.Initialize, which runs
	// every pass's OnCreateResources
	this->initialize_render_graph(render_graph_id, this->m_p_main_manager,
		this->m_p_render_resource_manager, this->m_p_session_game_manager,
		this->m_p_session_editor_manager);

	KOTEK_MESSAGE("rebuilt render graph#{} with {} pass(es)",
		render_graph_id, passes.size());
}

#ifdef ZIRCON_USE_GRAPHICS_DEVELOPMENT
void zircon_renderer_bgfx::process_pending_pass_library_reload(
	void) noexcept
{
	if (!this->m_pass_library_manager.is_reload_requested())
	{
		return;
	}

	// the observable contract of the feature: the phase lines below, in
	// this order (reload detected -> passes destroyed -> library swapped
	// -> passes recreated)
	KOTEK_MESSAGE(
		"[passlib]: reload detected — swapping the pass library at the "
		"frame boundary");

	// the user-visible status line (task Z3 P3b UX): the renderer drives
	// every transition through the manager's set_status — the Render
	// Passes window reads the state from the imgui pass of this same
	// thread
	this->m_pass_library_manager.set_status(
		eZirconRenderPassLibraryStatus::kChangeDetected,
		"change detected — swapping the pass library");

	// phase 1: shadow-copy + load + resolve of the candidate, the
	// running library untouched; on failure the flag is cleared and the
	// old library keeps running (never pass-less)
	this->m_pass_library_manager.set_status(
		eZirconRenderPassLibraryStatus::kReloading,
		"reloading the pass library...");

	if (!this->m_pass_library_manager.prepare_reload_candidate())
	{
		// prepare already wrote kReloadFailed with the precise reason
		// (copy/load/resolve) — the old library keeps running
		return;
	}

	// the currently-presented slot (pointer identity — the slots live in
	// a reserved static_vector and never move) and every slot's
	// initialization state BEFORE the detach below resets it
	KUN_KOTEK uint8_t current_render_graph_id = ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID;

	KUN_KOTEK static_vector_t<bool,
		ZIRCON_DEF_RENDERER_BGFX_MAX_RENDER_GRAPH_COUNT>
		was_initialized;

	for (KUN_KOTEK uint8_t i = 0;
	     i < static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size());
	     ++i)
	{
		const auto& info = this->m_render_graphs[i];

		if (&info.graph == this->m_p_current_render_graph)
		{
			current_render_graph_id = i;
		}

		was_initialized.push_back(info.graph.Is_Initialized());
	}

	// destroy phase: every pass dies through the library that created it
	// — the destroy callback still routes to the OLD library (the commit
	// below switches it); the graphs detach WITHOUT deleting
	KUN_KOTEK uint8_t destroyed_editor_count = 0;
	KUN_KOTEK uint8_t destroyed_game_count = 0;

	for (auto& info : this->m_render_graphs)
	{
		const KUN_KOTEK uint8_t pass_count = static_cast<KUN_KOTEK uint8_t>(
			info.graph.Get_Passes().size());

		if (info.is_game_session)
		{
			destroyed_game_count += pass_count;
		}
		else
		{
			destroyed_editor_count += pass_count;
		}

		this->shutdown_render_graph_passes(info);
	}

	KOTEK_MESSAGE("[passlib]: passes destroyed ({} editor, {} game)",
		destroyed_editor_count, destroyed_game_count);

	// phase 2: the candidate becomes the active library (the replaced
	// one is staged for finish_reload; the create/destroy wrappers now
	// resolve into the NEW library)
	this->m_pass_library_manager.commit_reload_candidate();

	KOTEK_MESSAGE(
		"[passlib]: pass library swapped — recreating the session pass "
		"sets from the new library");

	// recreate phase: every slot's stored name set (task Z3 P2a) is
	// re-resolved through the NEW library; a name the new library can't
	// create drops loudly (same rule as rebuild_render_graph) and the
	// per-pass skip flags ride over aligned with the surviving names
	KUN_KOTEK uint8_t created_editor_count = 0;
	KUN_KOTEK uint8_t created_game_count = 0;

	// a session graph that ends up with zero passes renders nothing
	// until the next reload — that is a recreation failure for the
	// user-visible status line (task Z3 P3b UX)
	bool recreation_failed = false;

	for (KUN_KOTEK uint8_t i = 0;
	     i < static_cast<KUN_KOTEK uint8_t>(this->m_render_graphs.size());
	     ++i)
	{
		auto& info = this->m_render_graphs[i];

		if (info.pass_names.empty())
		{
			continue;
		}

		const KUN_KOTEK static_vector_t<
			KUN_KOTEK static_cstring_t<
				ZIRCON_DEF_RENDERER_BGFX_PASS_NAME_MAX_LENGTH>,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
			names_to_create = info.pass_names;

		const KUN_KOTEK static_vector_t<bool,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
			enabled_to_restore = info.pass_enabled;
		const KUN_KOTEK static_vector_t<bool,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
			recovery_to_restore = info.pass_restore_on_escape;

		info.pass_names.clear();
		info.pass_enabled.clear();
		info.pass_restore_on_escape.clear();

		KUN_KOTEK static_vector_t<
			KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*,
			KOTEK_DEF_RENDER_GL_RENDER_GRAPH_SIMPLIFIED_MAX_PASS_COUNT>
			passes;

		for (KUN_KOTEK KUN_KTK size_t pass_index = 0;
		     pass_index < names_to_create.size(); ++pass_index)
		{
			KUN_KOTEK KUN_RENDER bgfx::ktkRenderGraphSimplifiedRenderPass*
				p_pass = this->create_render_pass(
					names_to_create[pass_index].c_str());

			if (!p_pass)
			{
				KOTEK_MESSAGE_ERROR(
					"[passlib]: render pass '{}' is not registered in "
					"the new pass library — dropping it from render "
					"graph#{}",
					names_to_create[pass_index].c_str(), i);
				continue;
			}

			passes.push_back(p_pass);
			info.pass_names.push_back(names_to_create[pass_index]);
			info.pass_enabled.push_back(enabled_to_restore[pass_index]);
			info.pass_restore_on_escape.push_back(
				recovery_to_restore[pass_index]);

			if (info.is_game_session)
			{
				++created_game_count;
			}
			else
			{
				++created_editor_count;
			}
		}

		if (passes.empty())
		{
			// the new library can't create a single pass of this session
			// — the graph stays detached (uninitialized) and the session
			// renders nothing until the next reload; Add_Passes asserts
			// on an empty set, so it must not be called here
			KOTEK_MESSAGE_ERROR(
				"[passlib]: render graph#{} got zero passes from the new "
				"pass library — the session renders nothing until the "
				"next reload",
				i);
			recreation_failed = true;
			continue;
		}

		info.graph.Add_Passes(passes);

		// only a graph that was initialized before the swap is
		// re-initialized here — a slot still waiting for its lazy boot
		// initialization keeps waiting (its console command runs the
		// regular path on the new passes)
		if (was_initialized[i])
		{
			// the regular initialize path (mirrors the boot flow):
			// pass-base OnRegisterManagers dynamic_casts +
			// graph.Initialize, which runs every pass's OnCreateResources
			this->initialize_render_graph(i, this->m_p_main_manager,
				this->m_p_render_resource_manager,
				this->m_p_session_game_manager,
				this->m_p_session_editor_manager);
		}
	}

	// re-seat the presentation: the slot objects never moved across the
	// swap, so the pointer stayed valid — this is a plain re-seat, the
	// in_use flags never changed (NOT set_current_render_graph, whose
	// flag assertions would rightfully fire)
	if (current_render_graph_id != ZIRCON_DEF_RENDERER_BGFX_INVALID_RENDER_GRAPH_ID)
	{
		this->m_p_current_render_graph =
			&this->m_render_graphs[current_render_graph_id].graph;
	}

	KOTEK_MESSAGE("[passlib]: passes recreated ({} editor, {} game)",
		created_editor_count, created_game_count);

	// phase 3: the replaced library unloads (all its objects are dead),
	// its shadow is deleted, the registry re-enumerates for the Render
	// Passes window, the flag clears
	this->m_pass_library_manager.finish_reload();

	KOTEK_MESSAGE("[passlib]: reload complete");

	// the terminal status (task Z3 P3b UX): persists until the next
	// change — no timers, no return to kIdle
	if (recreation_failed)
	{
		this->m_pass_library_manager.set_status(
			eZirconRenderPassLibraryStatus::kReloadFailed,
			"recreation failed — a session renders nothing (see the log)");
	}
	else
	{
		KUN_KOTEK array_t<char,
			ZIRCON_DEF_RENDER_PASS_LIBRARY_STATUS_MESSAGE_MAX_LENGTH>
			status_message{};

		KUN_KOTEK KUN_KTK sprintf(status_message.data(), status_message.size(),
			"reload succeeded — %u passes recreated (%u editor, %u game)",
			static_cast<unsigned>(created_editor_count + created_game_count),
			static_cast<unsigned>(created_editor_count),
			static_cast<unsigned>(created_game_count));

		this->m_pass_library_manager.set_status(
			eZirconRenderPassLibraryStatus::kReloadSucceeded,
			status_message.data());
	}
}
#endif
#endif // !KOTEK_USE_RENDER_SOKOL
