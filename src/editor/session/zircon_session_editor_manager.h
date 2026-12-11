#pragma once

#include "zircon_session_editor.h"
class zircon_config;

KOTEK_BEGIN_NAMESPACE_KOTEK
KOTEK_BEGIN_NAMESPACE_CORE

class ktkMainManager;

KOTEK_END_NAMESPACE_CORE
KOTEK_END_NAMESPACE_KOTEK

#define ZIRCON_DEF_EDITOR_SESSION_MANAGER_MAX_SESSION_COUNT 1

class zircon_session_editor_manager
	: public zircon_session_editor_manager_interface
{
public:
	zircon_session_editor_manager();
	~zircon_session_editor_manager();

	void initialize(zircon_config* p_config, KUN_KOTEK KUN_CORE ktkMainManager* p_main_manager);

	KUN_KOTEK uint8_t create_session(void) override;
	zircon_session_editor* get_session(KUN_KOTEK uint8_t id) const noexcept;
	void destroy_session(KUN_KOTEK uint8_t id) override;

	eZirconSessionType get_type() const noexcept override;

	void shutdown(void) override;
	void update(void) override;

	KUN_KOTEK uint8_t get_current_session_id(void) const noexcept;
	void set_current_session_id(KUN_KOTEK uint8_t id) noexcept;

private:
	KUN_KOTEK uint8_t m_current_session_id;
	KUN_KOTEK KUN_CORE ktkMainManager* m_p_main_manager;
	zircon_config* m_p_config;
	KUN_KOTEK static_vector_t<zircon_session_editor*,
		ZIRCON_DEF_EDITOR_SESSION_MANAGER_MAX_SESSION_COUNT>
		m_sessions;
};