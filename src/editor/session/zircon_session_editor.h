#pragma once

#include "../../core/zircon_defs.h"
#include "../../core/zircon_session_editor_interface.h"
#include "../../core/zircon_cancel_arbiter.h"
#include "../ui/zircon_editor_ui_state.h"
#include "../ui/zircon_ui_test_harness.h"
#include "../commands/zircon_command_history.h"
#include "zircon_csg_editor_rebuild_scheduler.h"

class zircon_world;
class zircon_session_editor_manager;
class zircon_config;

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE

class ktkMainManager;
class ktkConsole;

KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

// the concrete session owns the editor services; cross-module consumers use
// zircon_session_editor_interface so the DLL graph stays acyclic (task Z9)
class zircon_session_editor : public zircon_session_editor_interface
{
	friend class zircon_session_editor_manager;

public:
	using text_t =
		KUN_KOTEK KUN_CORE ktkResourceText<1024, 2048, false>;

public:
	zircon_session_editor(KUN_KOTEK uint8_t id);
	zircon_session_editor(void);
	~zircon_session_editor(void);

	void initialize(
		const KUN_KOTEK static_cstring_t<
			ZIRCON_DEF_MAX_SESSION_NAME_LENGTH>& session_name,
		KUN_KOTEK uint8_t id,
		zircon_world* p_current_scene,
		zircon_session_editor_manager* p_manager_session_editor,
		KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
		KUN_KOTEK KUN_CORE ktkConsole* p_console,
		KUN_KOTEK KUN_CORE ktkIFileSystem* p_filesystem,
		zircon_config* p_config,
		const char* p_history_streaming_folder_name = "current"
	);
	void shutdown(void) override;
	void update(void) override;

	KUN_KOTEK uint8_t get_id(void) const noexcept override;
	eZirconSessionType get_type(void) const noexcept override;
	const char* get_session_name(void) const noexcept override;

	void Serialize(const ktk_filesystem_path& full_path_to_file
	) noexcept;

	void Serialize_Settings(
		text_t& output, const KUN_KOTEK KUN_KTK cstring& scenename
	) noexcept;
	void Deserialize_Settings(text_t& input) noexcept;

	void Serialize_Entities(text_t& output) noexcept;
	void Deserialize_Entities(text_t& input) noexcept;

	void
	Deserialize(const ktk_filesystem_path& full_path_to_file
	) noexcept;
	KUN_KOTEK uint8_t get_render_graph_id(void) const noexcept;
	void set_render_graph_id(KUN_KOTEK uint8_t id) noexcept;

	zircon_editor_ui_state* get_ui_state(void) noexcept;
	zircon_editor_command_history* get_command_history(void
	) noexcept;

	const zircon_editor_ui_state* get_ui_state(void
	) const noexcept;
	const zircon_editor_command_history*
	get_command_history(void) const noexcept;

	/// the session's ESC/cancel arbiter (task Z19) — the editor imgui
	/// pass's OnUpdate adapter feeds it the semantic cancel event
	zircon_cancel_arbiter* get_cancel_arbiter(void) noexcept;
	const zircon_cancel_arbiter* get_cancel_arbiter(void
	) const noexcept;

	/// the session's CSG compound rebuild scheduler (task Z25 A2) —
	/// the editor CSG pass drains its completed results; one per
	/// session, like the command history
	zircon_csg_editor_rebuild_scheduler* get_csg_scheduler(void
	) noexcept;
	const zircon_csg_editor_rebuild_scheduler* get_csg_scheduler(
		void) const noexcept;

	/// the UI-press test harness (task Z17) — one per session like the
	/// arbiter/history; inert unless --ui_test=<name|all> activated it
	/// (the editor imgui pass drives its tick between NewFrame and the
	/// window draws)
	zircon_ui_test_harness* get_ui_test_harness(void) noexcept;
	const zircon_ui_test_harness* get_ui_test_harness(void
	) const noexcept;

	/// the session's config pointer (the game manager owns it) — the UI
	/// harness's probes read feature flags through it
	zircon_config* get_config(void) noexcept;
	const zircon_config* get_config(void) const noexcept;

	zircon_world* get_world(void) const noexcept;

	void register_imgui_ui_element(
		KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element) noexcept;
	KUN_KOTEK uint8_t get_imgui_ui_element_count(void) const noexcept override;
	KUN_KOTEK KUN_CORE ktkISDKUIElement* get_imgui_ui_element_at(
		KUN_KOTEK uint8_t index) const noexcept override;

private:
	void update_editing_status(void) noexcept;
	void update_component_input_sdk(void) noexcept;
	void update_component_camera(void) noexcept;
	void update_component_camera_sdk(void) noexcept;
	void update_csg_rebuilds(void) noexcept;
	void try_to_initialize_render_graph(void) noexcept;

	/// the arbiter's default consumers (task Z19), registered ONCE at
	/// initialize — poll-on-event, so nothing re-registers per frame
	void register_cancel_arbiter_consumers(void) noexcept;

private:
#ifdef KOTEK_DEBUG
	bool m_was_allocated_by_manager;
	bool m_was_destroyed_by_manager;
#endif
	bool m_was_render_graph_initialized;
	bool m_was_initialized;
	bool m_is_change_title_once_for_editing_status;
	KUN_KOTEK uint8_t m_id;
	KUN_KOTEK uint8_t m_render_graph_id;
	zircon_world* m_p_world;
	KUN_KOTEK KUN_CORE ktkConsole* m_p_console;
	KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager;
	/// @brief \~english non-owning (the game manager owns the config);
	/// the camera driver reads the rotation-representation feature from
	/// it every frame so the Settings checkbox applies live (task Z20)
	zircon_config* m_p_config;
	zircon_imgui_elements_t m_imgui_ui_elements;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_MAX_SESSION_NAME_LENGTH>
		m_name;
	zircon_editor_ui_state m_state;
	zircon_editor_command_history m_command_history_manager;
	/// one arbiter per session (task Z19) — like its command history;
	/// the game layer instantiates the same class for its own UI later
	zircon_cancel_arbiter m_cancel_arbiter;
	/// one CSG rebuild scheduler per session (task Z25 A2) — owns the
	/// rebuild worker thread; the editor CSG pass drains it
	zircon_csg_editor_rebuild_scheduler m_csg_scheduler;
	/// the UI-press test harness (task Z17) — one per session; inert
	/// (zero per-frame cost past one branch) unless --ui_test activated
	/// it at session creation
	zircon_ui_test_harness m_ui_test_harness;
};