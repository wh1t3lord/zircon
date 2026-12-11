#pragma once

#include "../../core/zircon_defs.h"
#include "../../core/zircon_session.h"

class zircon_world;

class zircon_session_game : public zircon_interface_session
{
	friend class zircon_session_game_manager;

public:
	zircon_session_game(KUN_KOTEK uint8_t id);
	zircon_session_game(void);
	~zircon_session_game(void);

	KUN_KOTEK uint8_t get_id(void) const noexcept override;
	const char* get_session_name(void) const noexcept override;
	eZirconSessionType get_type(void) const noexcept override;
	void shutdown(void) override;
	void update(void) override;

	void initialize(
		const KUN_KOTEK static_cstring_t<ZIRCON_DEF_MAX_SESSION_NAME_LENGTH>&
			session_name,
		KUN_KOTEK uint8_t id, KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager,
		KUN_KOTEK KUN_CORE ktkConsole* p_console, zircon_world* p_current_world,
		bool is_need_to_initialize_render_graph);

	KUN_KOTEK uint8_t get_render_graph_id(void) const noexcept;
	void set_render_graph_id(KUN_KOTEK uint8_t id) noexcept;

	zircon_world* get_world(void) const noexcept;

	void register_imgui_ui_element(
		KUN_KOTEK KUN_CORE ktkISDKUIElement* p_element) noexcept;
	KUN_KOTEK uint8_t get_imgui_ui_element_count(void) const noexcept;
	KUN_KOTEK KUN_CORE ktkISDKUIElement* get_imgui_ui_element_at(
		KUN_KOTEK uint8_t index) const noexcept;

private:
	void try_to_initialize_render_graph(void) noexcept;

private:
#ifdef KOTEK_DEBUG
	bool m_was_allocated_by_manager;
	bool m_was_destroyed_by_manager;
#endif

	bool m_was_initialized;
	bool m_was_render_graph_initialized;
	KUN_KOTEK uint8_t m_id;
	KUN_KOTEK uint8_t m_render_graph_id;
	KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager;
	KUN_KOTEK KUN_CORE ktkConsole* m_p_console;
	zircon_world* m_p_world;
	KUN_KOTEK static_cstring_t<ZIRCON_DEF_MAX_SESSION_NAME_LENGTH> m_name;
	zircon_imgui_elements_t m_imgui_ui_elements;
};
