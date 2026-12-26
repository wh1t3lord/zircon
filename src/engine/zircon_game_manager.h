#pragma once

#include "../core/zircon_defs.h"
#include "../core/zircon_config.h"
#include "../core/zircon_editor_render_pass_baseline_interface.h"

// NRI renderer plus the static/shared pass-library owner and the capacity
// used by the independent editor/game pass lists below.
#ifdef KOTEK_USE_RENDER_NRI
	#include "../render/nri/zircon_renderer_nri.h"
	#include "../render/nri/zircon_nri_pass_library_manager.h"
#endif

#ifdef KOTEK_USE_SDK
namespace zircon
{
	namespace sdk
	{
		namespace ui
		{
			class zircon_RenderWindow;
			class zircon_frame;
		} // namespace ui
	} // namespace sdk
} // namespace zircon
#endif

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE
class ktkMainManager;
class ktkWindow;
class ktkWindowConsole;
KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

enum class eZirconGameFeatures : KUN_KOTEK KUN_KTK uint16_t;
enum class eZirconSDKFeatures : KUN_KOTEK KUN_KTK uint16_t;

class zircon_editor_command_history;
class zircon_resource_manager;
class zircon_config;
class zircon_localization_manager;
class zircon_factory;
class zircon_world;
class zircon_world_manager;
class zircon_interface_session;
class zircon_editor_ui_state_interface;
class zircon_editor_ui_state;
class zircon_session_game;
class zircon_session_game_manager;
class zircon_session_editor;
class zircon_session_editor_manager;
class zircon_renderer_bgfx;
class zircon_renderer_nri;

#ifdef KOTEK_USE_TESTS_RUNTIME
	#ifdef KOTEK_USE_TESTS_RUNTIME
void zircon_register_unit_tests_game();
void zircon_register_unit_tests_camera_sdk();
void zircon_register_unit_tests_play();

		#ifdef KOTEK_USE_SDK_IMGUI
void zircon_register_unit_tests_editor();
		#endif
	#endif
#endif

class zircon_game_manager
	: public KUN_KOTEK KUN_CORE ktkIGameManager,
	  public zircon_editor_render_pass_baseline_interface
{
	union renderers_t
	{
#ifdef KOTEK_USE_BGFX
		zircon_renderer_bgfx* p_bgfx;
#endif

#ifdef KOTEK_USE_RENDER_NRI
		zircon_renderer_nri* p_nri;
#endif
	};

public:
	zircon_game_manager(void);
	~zircon_game_manager(void);

	void Initialize(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
	) override;
	void Shutdown(KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager
	) override;

	void* GetWindowHandle(void) const noexcept override;

#ifdef KOTEK_USE_SDK
	void
	SetSDKRenderWindow(sdk::ui::zircon_RenderWindow* p_window
	) noexcept;
	void SetSDKMainWindow(sdk::ui::zircon_frame* p_window
	) noexcept;
	sdk::ui::zircon_frame* GetMainWindow(void) const noexcept;
#endif

	int GetWindowWidth(void) const noexcept override;
	int GetWindowHeight(void) const noexcept override;
	KUN_KOTEK KUN_CORE ktkProfiler* GetProfiler(void
	) const noexcept override;
	KUN_KOTEK KUN_CORE ktkIConsole* GetConsole(void
	) const noexcept override;

	KUN_KOTEK KUN_CORE ktkIRenderer* GetRenderer(void
	) const noexcept override;
	void* GetRenderResourceManager(void
	) const noexcept override;
	void* CreateSurface(
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
		void* p_instance,
		const void* p_callbacks
	) override;

	/// K23: the frame loop supplies either measured real time or --fixed_step.
	/// Elapsed time and the xorshift32 state belong to this manager, never to a
	/// global, so separate game/editor simulations remain independent.
	void Update(float delta_seconds) noexcept;
	void Update(void) noexcept;
	float get_frame_delta_time(void) const noexcept;
	double get_elapsed_time(void) const noexcept;
	void set_random_seed(KUN_KOTEK uint32_t seed) noexcept;
	KUN_KOTEK uint32_t get_random_seed(void) const noexcept;
	KUN_KOTEK uint32_t next_random_u32(void) noexcept;

	/// Play-in-editor bake: a shared editor/game world is a zero-copy
	/// success; a distinct destination is cleared and streamed entity by
	/// entity through the factory's serialization/runtime-rebinding seam
	static bool compile_world_for_simulation(
		zircon_world* p_source, zircon_world* p_destination) noexcept;

#ifdef KOTEK_USE_SDK_IMGUI
	bool start_simulation_in_editor(void) noexcept;
	bool stop_simulation_in_editor(void) noexcept;
	bool is_simulation_in_editor_active(void) const noexcept;
#endif

	void UpdateAllSystems(void) noexcept;

	zircon_world_manager* get_world_manager(void
	) const noexcept;
	zircon_session_editor_manager*
	get_session_editor_manager(void) const noexcept;
	zircon_session_game_manager* get_session_game_manager(void
	) const noexcept;

	zircon_session_editor*
	get_session_editor(KUN_KOTEK uint8_t session_id
	) const noexcept;
	zircon_session_game*
	get_session_game(KUN_KOTEK uint8_t session_id) const noexcept;

	KUN_KOTEK KUN_CORE ktkWindow* GetWindow(void) const noexcept;

	void Serialize(void) noexcept;
	void Deserialize(void) noexcept;

	KUN_KOTEK KUN_CORE ktkMainManager* GetMainManager(void
	) const noexcept;

	zircon_config* get_config() const noexcept;

	/// @brief \~english task Z22: the localization manager (both
	/// instances — editor and game). Windows receive it by injection
	/// like the config pointer; valid after Initialize
	zircon_localization_manager* get_localization_manager(void
	) const noexcept;

	/// @brief \~english task Z3 P2h: the game pass set this boot
	/// RESOLVED (the loaded scene's scene.json render_passes -> config
	/// render_passes_game -> built-in default) and created the game
	/// render graph with; empty until the game session's graph exists.
	/// The Render Passes window compares its "modified" marker against
	/// this (not the raw config default — a level override must not
	/// read as user-modified) and refreshes it on Save; mutable
	/// precisely for that refresh. Only C text crosses the module boundary;
	/// the owning static string stays private to this module (task Z9)
	const char* get_render_passes_game_resolved_baseline_text(
		void) const noexcept override;
	void set_render_passes_game_resolved_baseline_text(
		const char* p_text) noexcept override;

	void initialize_render_graph(
		KUN_KOTEK uint8_t render_graph_id,
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
		KUN_KOTEK KUN_CORE ktkIRenderResourceManager*
			p_render_resource_manager
	) noexcept;

	bool
	is_render_graph_initialized(KUN_KOTEK uint8_t render_graph_id);

	/// \~english destroys the NRI frame passes (through the passlib, the
	/// cross-CRT rule) — MUST run BEFORE the kotek render module
	/// shutdown: the passes hold geometry-seam handles into the NRI
	/// device (task Z24 B3b), and the render module shutdown destroys
	/// the device + the geometry manager. Called from
	/// ShutdownModule_Game ahead of the render shutdown invoke; the
	/// later teardown sites stay as harmless no-ops on the cleared list
	void Destroy_Nri_Frame_Passes(void) noexcept;

private:
	void Process_Nri_Pass_Library_Reload(void) noexcept;
	void Install_Nri_Frame_Passes(bool use_game_passes) noexcept;

	void initialize_factory() noexcept;
	void destroy_factory() noexcept;

	void Initialize_Renderer(void) noexcept;
	void Destroy_Renderer(void) noexcept;

	void Initialize_ResourceManager(void) noexcept;
	void Destroy_ResourceManager(void) noexcept;

	void Initialize_Console(void) noexcept;

	void initialize_input(void) noexcept;

	void RegisterConsole_Commands(void) noexcept;
	void RegisterConsole_Commands_SDK(void) noexcept;

	void Destroy_Console(void) noexcept;

	void Initialize_UI(void) noexcept;
	void Destroy_UI(void) noexcept;

	void initialize_config(void) noexcept;
	void destroy_config(void) noexcept;

	void initialize_localization(void) noexcept;
	void destroy_localization(void) noexcept;

	void UpdateInput(void) noexcept;
	void UpdateCamera(void) noexcept;

	KUN_KOTEK uint8_t get_ui_imgui_element_count(void) const noexcept;
	KUN_KOTEK KUN_CORE ktkISDKUIElement* get_ui_imgui_element_at(
		KUN_KOTEK uint8_t index) const noexcept;

	/// @brief \~english task Z3 P2h: the streaming folder of the
	/// currently loaded scene (the current editor session's command
	/// history path, data_user/sdk/scenes/<name>/); nullptr when no
	/// scene is loaded (no editor session — a non-SDK boot)
	const char* get_active_scene_streaming_folder_path(void
	) const noexcept;

	/// @brief \~english task Z3 P2h: persists the ACTIVE game pass set
	/// (the game render graph slot's live name list; the config value
	/// when no game graph exists — or when the live set is degenerate:
	/// empty, i.e. every pass removed, which can never be a meaningful
	/// level override) into the loaded scene's scene.json — called
	/// from Serialize (module save at shutdown, when the renderer and
	/// the sessions are still alive). A no-op when no scene is loaded
	void write_active_game_render_pass_set_to_scene(void) noexcept;

#ifdef KOTEK_USE_TESTS_RUNTIME
	#ifdef KOTEK_USE_TESTS_RUNTIME
	void run_unit_tests();
	#endif
#endif

private:
	bool m_is_use_sdk;
	bool m_is_use_sdk_imgui;
	/// task Z17: --ui_test=<name|all> was on the command line (the
	/// harness activates when the editor session is created; the module
	/// shutdown asserts if a requested run never finished)
	bool m_is_ui_test_requested;
	bool m_is_simulation_in_editor_active;
	float m_frame_delta_time;
	double m_elapsed_time;
	KUN_KOTEK uint32_t m_random_seed;
	KUN_KOTEK uint32_t m_random_state;
	KUN_KOTEK uint8_t m_world_id;
	KUN_KOTEK KUN_CORE ktkProfiler* m_p_profiler;
	KUN_KOTEK KUN_CORE ktkConsole* m_p_console;
	/// @brief \~english the console instance that kotek.core.console
	/// registered into the main manager (owned by that module, it is
	/// only saved and restored around our own instance so ownership
	/// and destruction stay in the constructing module)
	KUN_KOTEK KUN_CORE ktkIConsole* m_p_console_exe_owned{};
	KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager;
	KUN_KOTEK KUN_CORE ktkIRenderer* m_p_current_renderer;
	KUN_KOTEK KUN_CORE ktkWindowConsole* m_p_window_console;
	zircon_interface_session* m_p_current_session;
	renderers_t m_renderers;
#ifdef KOTEK_USE_SDK
	void* m_p_window_handle;
	sdk::ui::zircon_RenderWindow* m_p_sdk_render_window;
	sdk::ui::zircon_frame* m_p_sdk_main_window;
#endif

	// zircon_factory* m_p_factory;
	zircon_world_manager* m_p_world_manager;
	zircon_resource_manager* m_p_resource_manager;
	zircon_config* m_p_config;
	/// @brief \~english task Z22: heap-owned like the config (the
	/// tables are ~280 KB per instance at capacity — never a by-value
	/// member of anything stack-bound)
	zircon_localization_manager* m_p_localization_manager;
	zircon_session_game_manager* m_p_session_game_manager;
	zircon_factory* m_p_factory;
	/// @brief \~english the game pass set the running game session was
	/// created with (the resolved scene->config->built-in winner, task
	/// Z3 P2h) — the Render Passes window's dirty-check baseline; empty
	/// until the game render graph is created
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>
		m_render_passes_game_resolved_baseline;
	/// task Z17: the --ui_test=<name|all> value (the harness's activation
	/// argument); empty when the flag is absent
	KUN_KOTEK static_cstring_t<64> m_ui_test_arg;
#ifdef KOTEK_USE_RENDER_NRI
	zircon_nri_pass_library_manager m_nri_pass_library;
	KUN_KOTEK static_vector_t<KUN_KOTEK KUN_CORE ktkIRenderFramePass*,
		ZIRCON_DEF_RENDERER_NRI_MAX_FRAME_PASS_COUNT>
		m_frame_passes_nri_editor;
	KUN_KOTEK static_vector_t<KUN_KOTEK KUN_CORE ktkIRenderFramePass*,
		ZIRCON_DEF_RENDERER_NRI_MAX_FRAME_PASS_COUNT>
		m_frame_passes_nri_game;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>
		m_nri_editor_pass_names;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_CONFIG_RENDER_PASS_LIST_MAX_LENGTH>
		m_nri_game_pass_names;
	bool m_nri_active_game_passes{};
	bool m_nri_renderer_active{};
#endif
#ifdef KOTEK_USE_SDK_IMGUI
	zircon_session_editor_manager* m_p_session_editor_manager;
#endif
};
